#include "AudioDevice.h"

#include "Callbacks.h"
#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx
{

namespace
{

using PostmixRegistration = detail::CallbackRegistration<void(SDL_AudioSpec const *, float *, int)>;

// Keeps SDL's message while the hold is released, since releasing it may quit audio and clear the error.
void releaseKeepingError(detail::SubsystemHold &hold)
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

// The message for binding streams to a physical device ID, as SDL words it.
char const *const physicalMessage =
    "Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices";

} // namespace

//! @details The audio subsystem is held first (and initialized if needed). On failure the AudioDevice is empty; call
//! SDL_GetError for the reason.
//! @param	device	A physical device ID, SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, SDL_AUDIO_DEVICE_DEFAULT_RECORDING or a
//!                 logical device ID
//! @param	spec	The requested format, or nullptr for the device format
//! @return The opened device, unpaused; empty on failure.
//!
//! @par Example
//! @code{.cpp}
//! SDL_AudioSpec want = {};
//! want.format = SDL_AUDIO_F32;
//! want.channels = 2;
//! want.freq = 48000;
//!
//! AudioDevice device = AudioDevice::open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &want);
//! if (!device)
//! {
//!     SDL_Log("Failed to open audio: %s", SDL_GetError());
//!     return;
//! }
//! device.resume(); // Start playing.
//! std::this_thread::sleep_for(std::chrono::seconds(5)); // Let the device play for 5 seconds.
//! // The device is closed when `device` goes out of scope.
//! @endcode
AudioDevice AudioDevice::open(SDL_AudioDeviceID device, SDL_AudioSpec const *spec) noexcept
{
    detail::SubsystemHold hold(SDL_INIT_AUDIO);
    if (!hold)
    {
        return AudioDevice();
    }
    SDL_AudioDeviceID id = SDL_OpenAudioDevice(device, spec);
    if (id == 0)
    {
        releaseKeepingError(hold);
        return AudioDevice();
    }
    AudioDevice result;
    result.adopt(id, std::move(hold));
    return result;
}

//! @details The audio subsystem is held while the device is owned. If it can not be held, the device is closed and
//! the AudioDevice is empty.
//! @param	device	The logical device ID to own. It may be 0.
//! @warning   Ownership is transferred. Do not call SDL_CloseAudioDevice.
AudioDevice::AudioDevice(SDL_AudioDeviceID device) noexcept
{
    if (device == 0)
    {
        return;
    }
    adopt(device, detail::SubsystemHold(SDL_INIT_AUDIO));
}

void AudioDevice::adopt(SDL_AudioDeviceID device, detail::SubsystemHold hold) noexcept
{
    if (!hold)
    {
        SDL_CloseAudioDevice(device); // Ownership was transferred
        return;
    }
    id_ = device;
    owns_ = true;
    hold_ = std::move(hold);
}

//! @details The ID is 0 if there is no device or, for an owner, if SDL has quit since it was opened.
//! @return The ID.
//! @warning   The ID is borrowed. Do not call SDL_CloseAudioDevice on it.
SDL_AudioDeviceID AudioDevice::get() const noexcept
{
    return owns_ ? (detail::heldFlags(hold_) != 0 ? id_ : 0) : id_;
}

//! @details The handle never closes the device and holds no audio subsystem.
//! @param	device	The logical device ID to borrow. It may be 0.
//! @return The handle.
//! @warning   The handle is not told when the device is closed.
AudioDevice AudioDevice::borrow(SDL_AudioDeviceID device) noexcept
{
    AudioDevice result;
    result.id_ = device;
    return result;
}

//! @details Wraps SDL_CloseAudioDevice. A postmix callback is cleared first. A borrowed handle makes no SDL call.
AudioDevice::~AudioDevice()
{
    destroy();
}

//! @param	other	The device to move from.
AudioDevice::AudioDevice(AudioDevice &&other) noexcept
    : id_(std::exchange(other.id_, 0)), owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)),
      postmix_(std::move(other.postmix_))
{
}

//! @details Closes this device first if it owns one (wraps SDL_CloseAudioDevice). The other AudioDevice is left empty.
//! @param	other	The device to move from.
//! @return This AudioDevice.
AudioDevice &AudioDevice::operator=(AudioDevice &&other) noexcept
{
    if (this != &other)
    {
        destroy();
        id_ = std::exchange(other.id_, 0);
        owns_ = std::exchange(other.owns_, false);
        hold_ = std::move(other.hold_);
        postmix_ = std::move(other.postmix_);
    }
    return *this;
}

void AudioDevice::destroy() noexcept
{
    SDL_AudioDeviceID id = get();
    if (owns_ && id != 0)
    {
        if (postmix_)
        {
            SDL_SetAudioPostmixCallback(id, nullptr, nullptr);
        }
        SDL_CloseAudioDevice(id);
    }
    postmix_.reset(); // Unregisters the callable
    id_ = 0;
    owns_ = false;
    hold_.reset(); // Last: it may quit audio
}

//! @details A postmix callback is cleared first.
//! @return The ID; 0 if there was none.
//! @warning   Ownership is transferred. The caller must call SDL_CloseAudioDevice on the returned ID.
//! @warning   The ID from a borrowed handle carries no ownership; do not close it.
SDL_AudioDeviceID AudioDevice::release() noexcept
{
    SDL_AudioDeviceID id = get();
    if (postmix_ && id != 0)
    {
        SDL_SetAudioPostmixCallback(id, nullptr, nullptr);
    }
    postmix_.reset(); // Unregisters the callable
    id_ = 0;
    owns_ = false;
    hold_.reset(); // Last: it may quit audio
    return id;
}

//! @details Wraps SDL_CloseAudioDevice for the old device if this AudioDevice owned it. Resetting an owner to its own
//! device does nothing. If the audio subsystem can not be held, the new device is closed and the AudioDevice is empty.
//! @param	device	The logical device ID to own. It may be 0.
//! @warning   Ownership is transferred. Do not call SDL_CloseAudioDevice.
void AudioDevice::reset(SDL_AudioDeviceID device) noexcept
{
    if (owns_ && device != 0 && device == id_)
    {
        return;
    }
    // The new device is adopted before the old one is closed
    AudioDevice adopted(device);
    swap(adopted);
}

//! @param	other	The AudioDevice to exchange with
void AudioDevice::swap(AudioDevice &other) noexcept
{
    std::swap(id_, other.id_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
    std::swap(postmix_, other.postmix_);
}

//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::pause() noexcept
{
    return SDL_PauseAudioDevice(get());
}

//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::resume() noexcept
{
    return SDL_ResumeAudioDevice(get());
}

//! @return true if the device is paused.
bool AudioDevice::isPaused() const noexcept
{
    return SDL_AudioDevicePaused(get());
}

//! @return The gain; -1.0f on failure.
float AudioDevice::getGain() const noexcept
{
    return SDL_GetAudioDeviceGain(get());
}

//! @param	gain	The gain, 0.0f or more
//! @return false on failure (a negative gain among them); call SDL_GetError for the reason.
bool AudioDevice::setGain(float gain) noexcept
{
    if (gain < 0.0f)
    {
        return SDL_InvalidParamError("gain");
    }
    return SDL_SetAudioDeviceGain(get(), gain);
}

//! @param	spec		Receives the format
//! @param	sampleFrames	Receives the buffer size in sample frames, or nullptr
//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::getFormat(SDL_AudioSpec &spec, int *sampleFrames) const noexcept
{
    return getFormat(get(), spec, sampleFrames);
}

//! @return The map; empty if the device uses the default order, or on failure.
std::vector<int> AudioDevice::getChannelMap() const noexcept
{
    return getChannelMap(get());
}

//! @return The name; empty on failure.
std::string AudioDevice::getName() const noexcept
{
    return getName(get());
}

//! @return true if the device is a playback device.
bool AudioDevice::isPlayback() const noexcept
{
    return isPlayback(get());
}

//! @details The callback sees the audio just before it goes to the hardware. It runs on the audio thread of the
//! device with the device lock held. The buffer is interleaved F32 (spec.format is always SDL_AUDIO_F32) and may be
//! changed. A callable that throws terminates the program. Only an owner can set a callback.
//! @param	callback	The callback; an empty one clears the current callback
//! @return false on failure (an empty or borrowed device among them), the old callback staying; call SDL_GetError
//!         for the reason.
bool AudioDevice::setPostmixCallback(PostmixCallback callback) noexcept
{
    SDL_AudioDeviceID id = get();
    if (id == 0 || !owns_)
    {
        return SDL_SetError("The postmix callback needs an owned, open audio device");
    }
    if (!callback)
    {
        if (!SDL_SetAudioPostmixCallback(id, nullptr, nullptr))
        {
            return false;
        }
        postmix_.reset(); // Unregisters the callable
        return true;
    }
    PostmixRegistration::Function function(
        [fn = std::move(callback)](SDL_AudioSpec const *spec, float *buffer, int buflen)
        { fn(*spec, buffer, buflen); });
    PostmixRegistration registration(std::move(function));
    if (!registration)
    {
        return false;
    }
    if (!SDL_SetAudioPostmixCallback(id, PostmixRegistration::trampoline, registration.userdata()))
    {
        return false; // The new registration is unregistered by its destructor; the old one stays
    }
    postmix_ = std::move(registration); // Unregisters the old one
    return true;
}

//! @param	stream	The stream. An empty one makes the call fail.
//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::bind(AudioStream &stream) noexcept
{
    SDL_AudioDeviceID id = get();
    if (SDL_IsAudioDevicePhysical(id))
    {
        return SDL_SetError("%s", physicalMessage);
    }
    return SDL_BindAudioStream(id, stream.get());
}

//! @param	streams	The streams. An empty vector succeeds.
//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept
{
    if (streams.empty())
    {
        return true;
    }
    SDL_AudioDeviceID id = get();
    if (SDL_IsAudioDevicePhysical(id))
    {
        return SDL_SetError("%s", physicalMessage);
    }
    std::vector<SDL_AudioStream *> raw;
    try
    {
        raw.reserve(streams.size());
        for (AudioStream const &stream : streams)
        {
            raw.push_back(stream.get());
        }
    }
    catch (std::bad_alloc const &)
    {
        return SDL_OutOfMemory();
    }
    return SDL_BindAudioStreams(id, raw.data(), static_cast<int>(raw.size()));
}

//! @param	stream	The stream
void AudioDevice::unbind(AudioStream &stream) noexcept
{
    SDL_UnbindAudioStream(stream.get());
}

//! @param	streams	The streams
void AudioDevice::unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept
{
    if (streams.empty())
    {
        return;
    }
    std::vector<SDL_AudioStream *> raw;
    try
    {
        raw.reserve(streams.size());
        for (AudioStream const &stream : streams)
        {
            raw.push_back(stream.get());
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return;
    }
    SDL_UnbindAudioStreams(raw.data(), static_cast<int>(raw.size()));
}

//! @return The IDs; empty if there are none or on failure.
std::vector<SDL_AudioDeviceID> AudioDevice::getPlaybackDevices() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioPlaybackDevices(&count), count);
}

//! @return The IDs; empty if there are none or on failure.
std::vector<SDL_AudioDeviceID> AudioDevice::getRecordingDevices() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioRecordingDevices(&count), count);
}

//! @param	device	The device ID
//! @return The name; empty on failure.
std::string AudioDevice::getName(SDL_AudioDeviceID device) noexcept
{
    char const *name = SDL_GetAudioDeviceName(device);
    if (name == nullptr)
    {
        return std::string();
    }
    try
    {
        return std::string(name);
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @param	device		The device ID
//! @param	spec		Receives the format
//! @param	sampleFrames	Receives the buffer size in sample frames, or nullptr
//! @return false on failure; call SDL_GetError for the reason.
bool AudioDevice::getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames) noexcept
{
    return SDL_GetAudioDeviceFormat(device, &spec, sampleFrames);
}

//! @param	device	The device ID
//! @return The map; empty if the device uses the default order, or on failure.
std::vector<int> AudioDevice::getChannelMap(SDL_AudioDeviceID device) noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioDeviceChannelMap(device, &count), count);
}

//! @param	device	The device ID
//! @return true if the ID is of a physical device.
bool AudioDevice::isPhysical(SDL_AudioDeviceID device) noexcept
{
    return SDL_IsAudioDevicePhysical(device);
}

//! @param	device	The device ID
//! @return true if the ID is of a playback device.
bool AudioDevice::isPlayback(SDL_AudioDeviceID device) noexcept
{
    return SDL_IsAudioDevicePlayback(device);
}

//! @return The number of drivers.
int AudioDevice::getNumDrivers() noexcept
{
    return SDL_GetNumAudioDrivers();
}

//! @param	index	The index, from 0 to getNumDrivers() - 1
//! @return The name, owned by SDL; nullptr if out of range.
char const *AudioDevice::getDriverName(int index) noexcept
{
    return SDL_GetAudioDriver(index);
}

//! @return The name, owned by SDL; nullptr if audio is not initialized.
char const *AudioDevice::getCurrentDriver() noexcept
{
    return SDL_GetCurrentAudioDriver();
}

} // namespace Sdlx
