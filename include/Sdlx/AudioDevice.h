// A logical audio device (playback or recording) that streams are bound to, with postmix callback, gain and queries.

#pragma once

#include "AudioStream.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx {

namespace detail {
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! An open audio device that plays or records the AudioStreams bound to it.
//!
//! Open a device with open, then bind AudioStreams to it with bind. A playback device mixes the audio of its streams
//! and plays it; a recording device puts a copy of what it records into each of its streams. Pause and resume the
//! device, set its gain, and see or change its audio with a postmix callback. Each open makes a new logical device, so
//! several AudioDevices can use one physical device, each with its own streams, pause state and gain. The static
//! functions list the physical devices and drivers, and query any device by its ID.
//!
//! For a single stream on a device of its own, AudioStream::openDevice is simpler.
//!
//! An AudioDevice is move-only, and closes its device when it is destroyed. Closing a device unbinds its streams but
//! does not destroy them. An AudioDevice that owns a device keeps the audio subsystem initialized (initializing it if
//! needed) while it exists; when nothing keeps the subsystem initialized any more, it quits, and that destroys the
//! streams created while it was running (see AudioStream). An AudioDevice made by borrow uses a device that something
//! else owns: it never closes the device and does not keep the audio subsystem initialized.
//!
//! After SDL_Quit, which closes every device, an AudioDevice that owned a device is empty: get returns 0 and its
//! functions fail. A default-constructed, moved-from or released AudioDevice, or one whose device failed to open, is
//! empty too. An AudioDevice from borrow does not become empty when its device is closed, but its functions then fail,
//! because device IDs are never reused.
//!
//! Functions report failure with false, -1.0f, an empty string or vector, or an empty AudioDevice; call SDL_GetError
//! for the reason.
//!
//! get returns the SDL_AudioDeviceID, for SDL functions that AudioDevice doesn't provide.
//!
//! @warning    Do not close the device that get returns with SDL_CloseAudioDevice, and do not call
//!             SDL_QuitSubSystem(SDL_INIT_AUDIO) without a matching SDL_InitSubSystem: the AudioDevice would not know
//!             that its device is closed.
//! @warning    Use an AudioDevice from one thread at a time.
//! @see SDL_AudioDeviceID, SDL_OpenAudioDevice
class AudioDevice {
  public:
    //! The ID that opens the system's default playback device and follows it when the default changes.
    //!
    //! @see SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK
    static constexpr SDL_AudioDeviceID DEFAULT_PLAYBACK = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK;

    //! The ID that opens the system's default recording device and follows it when the default changes.
    //!
    //! @see SDL_AUDIO_DEVICE_DEFAULT_RECORDING
    static constexpr SDL_AudioDeviceID DEFAULT_RECORDING = SDL_AUDIO_DEVICE_DEFAULT_RECORDING;

    //! The type of a postmix callback.
    //!
    //! spec is the format of the audio in buffer: its sample format is always SDL_AUDIO_F32, but its channel count and
    //! sample rate can change between calls. buffer holds the samples, with the channels interleaved, and the callback
    //! may change them. buflen is the size of buffer in bytes.
    using PostmixCallback = std::function<void(SDL_AudioSpec const &spec, float *buffer, int buflen)>;

    //! Opens an audio device.
    //!
    //! @see SDL_OpenAudioDevice
    [[nodiscard]] static AudioDevice open(SDL_AudioDeviceID device = DEFAULT_PLAYBACK,
                                          SDL_AudioSpec const *spec = nullptr) noexcept;

    //! Takes ownership of an open logical device.
    //!
    //! @see SDL_CloseAudioDevice
    explicit AudioDevice(SDL_AudioDeviceID device = 0) noexcept;

    //! Makes an AudioDevice that uses a device without owning it.
    [[nodiscard]] static AudioDevice borrow(SDL_AudioDeviceID device) noexcept;

    //! Destroys the AudioDevice.
    //!
    //! @see SDL_CloseAudioDevice
    ~AudioDevice();

    AudioDevice(AudioDevice const &) = delete;

    //! Not allowed: an AudioDevice is move-only.
    AudioDevice &operator=(AudioDevice const &) = delete;

    //! Moves a device from another AudioDevice.
    AudioDevice(AudioDevice &&other) noexcept;

    //! Replaces the device with one moved from another AudioDevice.
    //!
    //! @see SDL_CloseAudioDevice
    AudioDevice &operator=(AudioDevice &&other) noexcept;

    //! Returns the device ID.
    SDL_AudioDeviceID get() const noexcept;

    //! Tests whether the AudioDevice holds a device.
    //!
    //! An AudioDevice is empty if it was default-constructed, moved from, released or reset to 0, if its device failed
    //! to open, or, for one that owned its device, after SDL_Quit.
    //!
    //! @return true if the AudioDevice holds a device.
    explicit operator bool() const noexcept { return get() != 0; }

    //! Tells whether the AudioDevice owns its device.
    //!
    //! An AudioDevice owns the device it opened or was given, and closes it; one from borrow does not. owns stays true
    //! after SDL_Quit; test the AudioDevice itself (operator bool) to learn whether the device is still open.
    //!
    //! @return true if the AudioDevice owns its device.
    bool owns() const noexcept { return owns_; }

    //! Gives up the device without closing it.
    SDL_AudioDeviceID release() noexcept;

    //! Replaces the device with another.
    //!
    //! @see SDL_CloseAudioDevice
    void reset(SDL_AudioDeviceID device = 0) noexcept;

    //! Exchanges devices with another AudioDevice.
    void swap(AudioDevice &other) noexcept;

    //! Exchanges two AudioDevices.
    //!
    //! It does what a.swap(b) does. It is found by argument-dependent lookup, so call it unqualified.
    //!
    //! @param a,b The AudioDevices to exchange
    friend void swap(AudioDevice &a, AudioDevice &b) noexcept { a.swap(b); }

    //! Pauses the device.
    //!
    //! @see SDL_PauseAudioDevice
    bool pause() noexcept;

    //! Resumes the device.
    //!
    //! @see SDL_ResumeAudioDevice
    bool resume() noexcept;

    //! Tests whether the device is paused.
    //!
    //! @see SDL_AudioDevicePaused
    bool isPaused() const noexcept;

    //! Returns the gain of the device.
    //!
    //! @see SDL_GetAudioDeviceGain
    float getGain() const noexcept;

    //! Sets the gain of the device.
    //!
    //! @see SDL_SetAudioDeviceGain
    bool setGain(float gain) noexcept;

    //! Gets the format of the device.
    //!
    //! @see SDL_GetAudioDeviceFormat
    bool getFormat(SDL_AudioSpec &spec, int *sampleFrames = nullptr) const noexcept;

    //! Returns the channel map of the device.
    //!
    //! @see SDL_GetAudioDeviceChannelMap
    std::vector<int> getChannelMap() const noexcept;

    //! Returns the name of the device.
    //!
    //! @see SDL_GetAudioDeviceName
    std::string getName() const noexcept;

    //! Tests whether the device is a playback device.
    //!
    //! @see SDL_IsAudioDevicePlayback
    bool isPlayback() const noexcept;

    //! Sets the callback that can see and change the device's audio.
    //!
    //! @see SDL_SetAudioPostmixCallback
    bool setPostmixCallback(PostmixCallback callback) noexcept;

    //! Binds a stream to the device.
    //!
    //! @see SDL_BindAudioStream
    bool bind(AudioStream &stream) noexcept;

    //! Binds several streams to the device.
    //!
    //! @see SDL_BindAudioStreams
    bool bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! Unbinds a stream from its device.
    //!
    //! @see SDL_UnbindAudioStream
    static void unbind(AudioStream &stream) noexcept;

    //! Unbinds several streams from their devices.
    //!
    //! @see SDL_UnbindAudioStreams
    static void unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! @name Queries on any device ID
    //! These accept physical, default or logical device IDs. They need the audio subsystem to be initialized, except
    //! isPhysical, isPlayback, getNumDrivers and getDriverName, and none of them initializes it.
    //! @{

    //! Returns the IDs of the physical playback devices.
    //!
    //! @see SDL_GetAudioPlaybackDevices
    static std::vector<SDL_AudioDeviceID> getPlaybackDevices() noexcept;

    //! Returns the IDs of the physical recording devices.
    //!
    //! @see SDL_GetAudioRecordingDevices
    static std::vector<SDL_AudioDeviceID> getRecordingDevices() noexcept;

    //! Returns the name of a device.
    //!
    //! @see SDL_GetAudioDeviceName
    static std::string getName(SDL_AudioDeviceID device) noexcept;

    //! Gets the format of a device.
    //!
    //! @see SDL_GetAudioDeviceFormat
    static bool getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames = nullptr) noexcept;

    //! Returns the channel map of a device.
    //!
    //! @see SDL_GetAudioDeviceChannelMap
    static std::vector<int> getChannelMap(SDL_AudioDeviceID device) noexcept;

    //! Tests whether a device ID is that of a physical device.
    //!
    //! @see SDL_IsAudioDevicePhysical
    static bool isPhysical(SDL_AudioDeviceID device) noexcept;

    //! Tests whether a device ID is that of a playback device.
    //!
    //! @see SDL_IsAudioDevicePlayback
    static bool isPlayback(SDL_AudioDeviceID device) noexcept;

    //! Returns the number of built-in audio drivers.
    //!
    //! @see SDL_GetNumAudioDrivers
    static int getNumDrivers() noexcept;

    //! Returns the name of a built-in audio driver.
    //!
    //! @see SDL_GetAudioDriver
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the audio driver in use.
    //!
    //! @see SDL_GetCurrentAudioDriver
    static char const *getCurrentDriver() noexcept;

    //! @}

  private:
    // Closes the device if owned, drops the postmix registration and the hold, and becomes empty.
    void destroy() noexcept;

    // Becomes the owner of a device, or closes it if the audio hold failed. Assumes this is empty.
    void adopt(SDL_AudioDeviceID device, detail::SubsystemHold hold) noexcept;

    SDL_AudioDeviceID id_ = 0;                         // The logical device ID; 0 if empty.
    bool owns_ = false;                                // Whether this closes the device.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner only: the audio hold.
    std::shared_ptr<void> postmix_;                    // The postmix registration's token.
};

} // namespace Sdlx
