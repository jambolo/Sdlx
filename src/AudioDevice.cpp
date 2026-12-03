#include "AudioDevice.h"

#include "Callbacks.h"
#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx {

namespace {

using PostmixRegistration = detail::CallbackRegistration<void(SDL_AudioSpec const *, float *, int)>;

// Keeps SDL's message while the hold is released, since releasing it may quit audio and clear the error.
void releaseKeepingError(detail::SubsystemHold &hold) {
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

// The message for binding streams to a physical device ID, as SDL words it.
char const *const physicalMessage =
    "Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices";

} // namespace

//! @details Each call opens a new logical device, with no streams bound and not paused; bind streams to it to play or
//! record. With a default device ID, the device follows the system's default device, even when it changes while the
//! device is open. Opening a logical device ID makes another logical device on the same physical device.
//!
//! The format is a request: the device may use another, and the streams bound to it convert as needed. getFormat tells
//! the format in use.
//!
//! The audio subsystem is initialized if it isn't already, and stays initialized while the AudioDevice owns the device.
//! On failure, the AudioDevice is empty; call SDL_GetError for the reason.
//!
//! @param device A physical device ID, SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, SDL_AUDIO_DEVICE_DEFAULT_RECORDING or a
//!                 logical device ID
//! @param spec The requested format, or nullptr for the device's own format
//! @return The open device, or an empty AudioDevice on failure.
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
//! // The device starts playing at once.
//! std::this_thread::sleep_for(std::chrono::seconds(5)); // Let the device play for 5 seconds.
//! // The device is closed when `device` goes out of scope.
//! @endcode
AudioDevice AudioDevice::open(SDL_AudioDeviceID device, SDL_AudioSpec const *spec) noexcept {
    detail::SubsystemHold hold(SDL_INIT_AUDIO);
    if (!hold) {
        return AudioDevice();
    }
    SDL_AudioDeviceID id = SDL_OpenAudioDevice(device, spec);
    if (id == 0) {
        releaseKeepingError(hold);
        return AudioDevice();
    }
    AudioDevice result;
    result.adopt(id, std::move(hold));
    return result;
}

//! @details The AudioDevice closes the device when it is destroyed, and keeps the audio subsystem initialized until
//! then. With 0, which is the default, the AudioDevice is empty.
//!
//! If the audio subsystem cannot be kept initialized, the device is closed and the AudioDevice is empty; call
//! SDL_GetError for the reason.
//!
//! @param device The logical device ID to own, from SDL_OpenAudioDevice, or 0
//! @warning   Do not call SDL_CloseAudioDevice on the device afterward, and do not give it to a second AudioDevice.
AudioDevice::AudioDevice(SDL_AudioDeviceID device) noexcept {
    if (device == 0) {
        return;
    }
    adopt(device, detail::SubsystemHold(SDL_INIT_AUDIO));
}

void AudioDevice::adopt(SDL_AudioDeviceID device, detail::SubsystemHold hold) noexcept {
    if (!hold) {
        SDL_CloseAudioDevice(device); // Ownership was transferred
        return;
    }
    id_ = device;
    owns_ = true;
    hold_ = std::move(hold);
}

//! @details Use the ID for SDL functions that AudioDevice doesn't provide. It stays owned by the AudioDevice.
//!
//! @return The logical device ID, or 0 if the AudioDevice is empty.
//! @warning   Do not call SDL_CloseAudioDevice on the ID.
SDL_AudioDeviceID AudioDevice::get() const noexcept { return owns_ ? (detail::heldFlags(hold_) != 0 ? id_ : 0) : id_; }

//! @details Use it to call AudioDevice functions on a device that something else owns and will close. The result never
//! closes the device and does not keep the audio subsystem initialized.
//!
//! @param device The device ID, or 0 for an empty AudioDevice
//! @return The AudioDevice that uses the device.
//! @warning   The result does not become empty when the device is closed; its functions fail from then on.
AudioDevice AudioDevice::borrow(SDL_AudioDeviceID device) noexcept {
    AudioDevice result;
    result.id_ = device;
    return result;
}

//! @details If the AudioDevice owns its device, it removes the postmix callback and closes the device, which unbinds
//! the streams bound to it without destroying them. It then stops keeping the audio subsystem initialized. An empty
//! AudioDevice, or one from borrow, does nothing.
AudioDevice::~AudioDevice() { destroy(); }

//! @details The new AudioDevice takes over the device of other, with its postmix callback, and other is left empty.
//!
//! @param other The AudioDevice to move from
AudioDevice::AudioDevice(AudioDevice &&other) noexcept
    : id_(std::exchange(other.id_, 0)), owns_(std::exchange(other.owns_, false)), hold_(std::move(other.hold_)),
      postmix_(std::move(other.postmix_)) {}

//! @details The device this AudioDevice had is closed first if it owned it, as the destructor does. Then this
//! AudioDevice takes over the device of other, with its postmix callback, and other is left empty.
//!
//! @param other The AudioDevice to move from
//! @return This AudioDevice.
AudioDevice &AudioDevice::operator=(AudioDevice &&other) noexcept {
    if (this != &other) {
        destroy();
        id_ = std::exchange(other.id_, 0);
        owns_ = std::exchange(other.owns_, false);
        hold_ = std::move(other.hold_);
        postmix_ = std::move(other.postmix_);
    }
    return *this;
}

void AudioDevice::destroy() noexcept {
    SDL_AudioDeviceID id = get();
    if (owns_ && id != 0) {
        if (postmix_) {
            SDL_SetAudioPostmixCallback(id, nullptr, nullptr);
        }
        SDL_CloseAudioDevice(id);
    }
    postmix_.reset(); // Unregisters the callable
    id_ = 0;
    owns_ = false;
    hold_.reset(); // Last: it may quit audio
}

//! @details The postmix callback is removed, and the AudioDevice is left empty. If it owned the device, the caller
//! becomes responsible for closing it with SDL_CloseAudioDevice, and the AudioDevice stops keeping the audio subsystem
//! initialized: if nothing else keeps it initialized, it quits at once, which closes the device.
//!
//! @return The device ID, or 0 if the AudioDevice was empty.
//! @warning   The ID from an AudioDevice made by borrow is still owned by something else; do not close it.
SDL_AudioDeviceID AudioDevice::release() noexcept {
    SDL_AudioDeviceID id = get();
    if (postmix_ && id != 0) {
        SDL_SetAudioPostmixCallback(id, nullptr, nullptr);
    }
    postmix_.reset(); // Unregisters the callable
    id_ = 0;
    owns_ = false;
    hold_.reset(); // Last: it may quit audio
    return id;
}

//! @details The AudioDevice takes ownership of the new device, as the constructor that takes a device ID does, then
//! closes the device it had if it owned it, as the destructor does. An AudioDevice from borrow becomes an owner.
//! Resetting an AudioDevice to the device it already owns does nothing.
//!
//! If the audio subsystem cannot be kept initialized, the new device is closed and the AudioDevice is empty; call
//! SDL_GetError for the reason.
//!
//! @param device The logical device ID to own, or 0 to make the AudioDevice empty
//! @warning   Do not call SDL_CloseAudioDevice on the new device afterward, and do not give it to a second
//!            AudioDevice.
void AudioDevice::reset(SDL_AudioDeviceID device) noexcept {
    if (owns_ && device != 0 && device == id_) {
        return;
    }
    // The new device is adopted before the old one is closed
    AudioDevice adopted(device);
    swap(adopted);
}

//! @details The two AudioDevices exchange their devices, with their ownership and their postmix callbacks.
//!
//! @param other The AudioDevice to exchange with
void AudioDevice::swap(AudioDevice &other) noexcept {
    std::swap(id_, other.id_);
    std::swap(owns_, other.owns_);
    hold_.swap(other.hold_);
    std::swap(postmix_, other.postmix_);
}

//! @details While the device is paused, none of its streams plays or records, and the audio in them stays there. Other
//! logical devices on the same physical device go on. Pausing a paused device does nothing.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::pause() noexcept { return SDL_PauseAudioDevice(get()); }

//! @details The streams bound to the device play or record again. A device from open is not paused; resuming a device
//! that is not paused does nothing.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::resume() noexcept { return SDL_ResumeAudioDevice(get()); }

//! @details A device from open is not paused until pause is called.
//!
//! @return true if the device is paused; false if it is not, or on failure.
bool AudioDevice::isPaused() const noexcept { return SDL_AudioDevicePaused(get()); }

//! @details The gain is the device's volume: 1.0f, the default, leaves the audio unchanged. See setGain.
//!
//! @return The gain, or -1.0f on failure; call SDL_GetError for the reason.
float AudioDevice::getGain() const noexcept { return SDL_GetAudioDeviceGain(get()); }

//! @details The mix of the device's streams is multiplied by the gain, on top of each stream's own gain: 1.0f leaves it
//! unchanged, 0.0f makes silence and larger values make it louder. For a recording device, the gain applies to the
//! recorded audio.
//!
//! @param gain The gain, 0.0f or more
//! @return true on success, false on failure (a negative gain, for example); call SDL_GetError for the reason.
bool AudioDevice::setGain(float gain) noexcept {
    if (gain < 0.0f) {
        return SDL_InvalidParamError("gain");
    }
    return SDL_SetAudioDeviceGain(get(), gain);
}

//! @details It is the format the hardware uses, which can differ from the one requested at open. The streams bound to
//! the device convert to and from it.
//!
//! @param spec Receives the format
//! @param sampleFrames Receives the size of the device's buffer, in sample frames, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::getFormat(SDL_AudioSpec &spec, int *sampleFrames) const noexcept {
    return getFormat(get(), spec, sampleFrames);
}

//! @details Most devices have no channel map: their channels are in the usual order.
//!
//! @return The map; empty if the device uses the usual order, or on failure.
std::vector<int> AudioDevice::getChannelMap() const noexcept { return getChannelMap(get()); }

//! @details It is the name of the physical device, suitable to show to the user.
//!
//! @return The name; empty on failure, with the reason in SDL_GetError.
std::string AudioDevice::getName() const noexcept { return getName(get()); }

//! @details It tells a playback device from a recording device.
//!
//! @return true if the device is a playback device; false if it is a recording device, or if the AudioDevice is empty.
bool AudioDevice::isPlayback() const noexcept { return isPlayback(get()); }

//! @details For a playback device, the callback sees the final mix of the device's streams just before it is played,
//! and can change it, to apply an effect or draw a visualizer, for example. For a recording device, it sees the
//! recorded audio before it goes to the streams. On a playback device that is not paused, it is called regularly, with
//! silence if there is nothing to play.
//!
//! The callback runs on the device's audio thread, with the device locked, so it must return quickly and must share
//! data with the rest of the program safely:
//!
//! @code{.cpp}
//! // g_peak is a std::atomic<float> that the main thread reads to draw a level meter.
//! device.setPostmixCallback([](SDL_AudioSpec const &, float *buffer, int buflen) {
//!     float loudest = 0.0f;
//!     for (int i = 0; i < buflen / static_cast<int>(sizeof(float)); ++i)
//!         loudest = std::max(loudest, std::abs(buffer[i]));
//!     g_peak = loudest;
//! });
//! @endcode
//!
//! Setting a callback replaces the previous one, and an empty callback removes it. Only an AudioDevice that owns its
//! device can set one. The callback is removed when the AudioDevice closes the device or is released.
//!
//! @param callback The callback, or an empty PostmixCallback to remove it
//! @return true on success, false on failure (the AudioDevice is empty or from borrow, for example), the previous
//!         callback staying set; call SDL_GetError for the reason.
//! @note A callback that throws an exception terminates the program.
bool AudioDevice::setPostmixCallback(PostmixCallback callback) noexcept {
    SDL_AudioDeviceID id = get();
    if (id == 0 || !owns_) {
        return SDL_SetError("The postmix callback needs an owned, open audio device");
    }
    if (!callback) {
        if (!SDL_SetAudioPostmixCallback(id, nullptr, nullptr)) {
            return false;
        }
        postmix_.reset(); // Unregisters the callable
        return true;
    }
    PostmixRegistration::Function function([fn = std::move(callback)](SDL_AudioSpec const *spec, float *buffer,
                                                                      int buflen) { fn(*spec, buffer, buflen); });
    PostmixRegistration registration(std::move(function));
    if (!registration) {
        return false;
    }
    if (!SDL_SetAudioPostmixCallback(id, PostmixRegistration::trampoline, registration.userdata())) {
        return false; // The new registration is unregistered by its destructor; the old one stays
    }
    postmix_ = std::move(registration); // Unregisters the old one
    return true;
}

//! @details While the stream is bound, a playback device takes audio from it and plays it, mixed with its other
//! streams, and a recording device puts what it records into it. The device sets the stream's format on the side that
//! faces it, and gives the other side the device's format if that side is unset. A device from open is not paused, so
//! the stream plays or records as soon as it is bound:
//!
//! @code{.cpp}
//! SDL_AudioSpec spec{SDL_AUDIO_F32, 2, 48000};
//! AudioDevice device = AudioDevice::open();
//! AudioStream music(&spec, nullptr); // the device sets the output format
//! device.bind(music);
//! music.putData(samples, length); // plays now; device.pause() would stop it
//! @endcode
//!
//! The stream stays bound until it is unbound, the device is closed or the stream is destroyed. It fails if the stream
//! is already bound to a device, if it came from AudioStream::openDevice, if the AudioStream or this AudioDevice is
//! empty, or if the device ID is that of a physical device.
//!
//! @param stream The stream to bind
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::bind(AudioStream &stream) noexcept {
    SDL_AudioDeviceID id = get();
    if (SDL_IsAudioDevicePhysical(id)) {
        return SDL_SetError("%s", physicalMessage);
    }
    return SDL_BindAudioStream(id, stream.get());
}

//! @details It binds every stream as bind does for one, or, if any of them cannot be bound, none of them:
//!
//! @code{.cpp}
//! device.bind({music, effects}); // the device mixes both streams
//! @endcode
//!
//! @param streams The streams to bind; an empty vector does nothing
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept {
    if (streams.empty()) {
        return true;
    }
    SDL_AudioDeviceID id = get();
    if (SDL_IsAudioDevicePhysical(id)) {
        return SDL_SetError("%s", physicalMessage);
    }
    std::vector<SDL_AudioStream *> raw;
    try {
        raw.reserve(streams.size());
        for (AudioStream const &stream : streams) {
            raw.push_back(stream.get());
        }
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    return SDL_BindAudioStreams(id, raw.data(), static_cast<int>(raw.size()));
}

//! @details The device stops taking audio from the stream, or putting audio into it; the audio already in the stream
//! stays there. It does nothing if the stream is not bound or the AudioStream is empty, and leaves a stream from
//! AudioStream::openDevice bound to its device.
//!
//! @param stream The stream to unbind
void AudioDevice::unbind(AudioStream &stream) noexcept { SDL_UnbindAudioStream(stream.get()); }

//! @details It unbinds each stream as unbind does for one; the streams may be bound to different devices.
//!
//! @param streams The streams to unbind
void AudioDevice::unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept {
    if (streams.empty()) {
        return;
    }
    std::vector<SDL_AudioStream *> raw;
    try {
        raw.reserve(streams.size());
        for (AudioStream const &stream : streams) {
            raw.push_back(stream.get());
        }
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return;
    }
    SDL_UnbindAudioStreams(raw.data(), static_cast<int>(raw.size()));
}

//! @details Pass an ID to open to play through that device, or use SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK to follow the
//! system's default. It needs the audio subsystem to be initialized.
//!
//! @return The IDs; empty if there are none, or on failure.
std::vector<SDL_AudioDeviceID> AudioDevice::getPlaybackDevices() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetAudioPlaybackDevices(&count), count);
}

//! @details Pass an ID to open to record from that device, or use SDL_AUDIO_DEVICE_DEFAULT_RECORDING to follow the
//! system's default. It needs the audio subsystem to be initialized.
//!
//! @return The IDs; empty if there are none, or on failure.
std::vector<SDL_AudioDeviceID> AudioDevice::getRecordingDevices() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetAudioRecordingDevices(&count), count);
}

//! @details For a logical device, it is the name of its physical device; for a default device ID, the name of the
//! current default device. It needs the audio subsystem to be initialized.
//!
//! @param device The device ID
//! @return The name; empty on failure, with the reason in SDL_GetError.
std::string AudioDevice::getName(SDL_AudioDeviceID device) noexcept {
    char const *name = SDL_GetAudioDeviceName(device);
    if (name == nullptr) {
        return std::string();
    }
    try {
        return std::string(name);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details For a physical device that is not open, it is the device's preferred format; for an open device, the format
//! it uses. A logical device has the format of its physical device. It needs the audio subsystem to be initialized.
//!
//! @param device The device ID
//! @param spec Receives the format
//! @param sampleFrames Receives the size of the device's buffer, in sample frames, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioDevice::getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames) noexcept {
    return SDL_GetAudioDeviceFormat(device, &spec, sampleFrames);
}

//! @details Most devices have no channel map: their channels are in the usual order. It needs the audio subsystem to be
//! initialized.
//!
//! @param device The device ID
//! @return The map; empty if the device uses the usual order, or on failure.
std::vector<int> AudioDevice::getChannelMap(SDL_AudioDeviceID device) noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetAudioDeviceChannelMap(device, &count), count);
}

//! @details Physical devices are the ones that getPlaybackDevices and getRecordingDevices list; logical devices are the
//! ones open makes. Streams can be bound only to logical devices. It reads the answer from the ID, so it needs no audio
//! subsystem, and the device need not exist.
//!
//! @param device The device ID
//! @return true if the ID is that of a physical device; also true for SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK and
//!         SDL_AUDIO_DEVICE_DEFAULT_RECORDING.
bool AudioDevice::isPhysical(SDL_AudioDeviceID device) noexcept { return SDL_IsAudioDevicePhysical(device); }

//! @details It reads the answer from the ID, so it needs no audio subsystem, and the device need not exist.
//!
//! @param device The device ID
//! @return true if the ID is that of a playback device, false if it is that of a recording device.
bool AudioDevice::isPlayback(SDL_AudioDeviceID device) noexcept { return SDL_IsAudioDevicePlayback(device); }

//! @details The drivers are the ones this build of SDL can use, whether or not they work on this system. It needs no
//! audio subsystem.
//!
//! @return The number of drivers.
int AudioDevice::getNumDrivers() noexcept { return SDL_GetNumAudioDrivers(); }

//! @details The names identify the drivers, for example in SDL_HINT_AUDIO_DRIVER. It needs no audio subsystem.
//!
//! @param index The index of the driver, from 0 to getNumDrivers() - 1
//! @return The name, which the caller must not free, or nullptr if the index is out of range.
char const *AudioDevice::getDriverName(int index) noexcept { return SDL_GetAudioDriver(index); }

//! @details The driver is chosen when the audio subsystem is initialized.
//!
//! @return The name, which the caller must not free, or nullptr if the audio subsystem is not initialized.
char const *AudioDevice::getCurrentDriver() noexcept { return SDL_GetCurrentAudioDriver(); }

} // namespace Sdlx
