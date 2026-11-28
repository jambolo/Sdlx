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

char const *const physicalMessage =
    "Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices";

} // namespace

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

SDL_AudioDeviceID AudioDevice::get() const noexcept
{
    return owns_ ? (detail::heldFlags(hold_) != 0 ? id_ : 0) : id_;
}

AudioDevice AudioDevice::borrow(SDL_AudioDeviceID device) noexcept
{
    AudioDevice result;
    result.id_ = device;
    return result;
}

AudioDevice::~AudioDevice()
{
    destroy();
}

AudioDevice::AudioDevice(AudioDevice &&other) noexcept
    : id_(std::exchange(other.id_, 0)), owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)),
      postmix_(std::move(other.postmix_))
{
}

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

void AudioDevice::swap(AudioDevice &other) noexcept
{
    std::swap(id_, other.id_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
    std::swap(postmix_, other.postmix_);
}

bool AudioDevice::pause() noexcept
{
    return SDL_PauseAudioDevice(get());
}

bool AudioDevice::resume() noexcept
{
    return SDL_ResumeAudioDevice(get());
}

bool AudioDevice::isPaused() const noexcept
{
    return SDL_AudioDevicePaused(get());
}

float AudioDevice::getGain() const noexcept
{
    return SDL_GetAudioDeviceGain(get());
}

bool AudioDevice::setGain(float gain) noexcept
{
    if (gain < 0.0f)
    {
        return SDL_InvalidParamError("gain");
    }
    return SDL_SetAudioDeviceGain(get(), gain);
}

bool AudioDevice::getFormat(SDL_AudioSpec &spec, int *sampleFrames) const noexcept
{
    return getFormat(get(), spec, sampleFrames);
}

std::vector<int> AudioDevice::getChannelMap() const noexcept
{
    return getChannelMap(get());
}

std::string AudioDevice::getName() const noexcept
{
    return getName(get());
}

bool AudioDevice::isPlayback() const noexcept
{
    return isPlayback(get());
}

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

bool AudioDevice::bind(AudioStream &stream) noexcept
{
    SDL_AudioDeviceID id = get();
    if (SDL_IsAudioDevicePhysical(id))
    {
        return SDL_SetError("%s", physicalMessage);
    }
    return SDL_BindAudioStream(id, stream.get());
}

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

void AudioDevice::unbind(AudioStream &stream) noexcept
{
    SDL_UnbindAudioStream(stream.get());
}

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

std::vector<SDL_AudioDeviceID> AudioDevice::getPlaybackDevices() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioPlaybackDevices(&count), count);
}

std::vector<SDL_AudioDeviceID> AudioDevice::getRecordingDevices() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioRecordingDevices(&count), count);
}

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

bool AudioDevice::getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames) noexcept
{
    return SDL_GetAudioDeviceFormat(device, &spec, sampleFrames);
}

std::vector<int> AudioDevice::getChannelMap(SDL_AudioDeviceID device) noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioDeviceChannelMap(device, &count), count);
}

bool AudioDevice::isPhysical(SDL_AudioDeviceID device) noexcept
{
    return SDL_IsAudioDevicePhysical(device);
}

bool AudioDevice::isPlayback(SDL_AudioDeviceID device) noexcept
{
    return SDL_IsAudioDevicePlayback(device);
}

int AudioDevice::getNumDrivers() noexcept
{
    return SDL_GetNumAudioDrivers();
}

char const *AudioDevice::getDriverName(int index) noexcept
{
    return SDL_GetAudioDriver(index);
}

char const *AudioDevice::getCurrentDriver() noexcept
{
    return SDL_GetCurrentAudioDriver();
}

} // namespace Sdlx
