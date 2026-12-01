// A logical audio device (playback or recording) that streams are bound to, with postmix callback, gain and queries.

#pragma once

#include "AudioStream.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

namespace detail
{
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A move-only owner (or borrower) of a logical audio device.
//!
//! An empty AudioDevice (default-constructed, moved-from, released or failed to open) has no device. An owner closes
//! its device when destroyed or given another; closing unbinds, but does not destroy, the streams bound to it. A
//! borrowed handle (from borrow) never closes the device and holds no audio subsystem.
//!
//! An owner holds the audio subsystem; open initializes audio if needed. After SDL_Quit an owner reads as empty (get()
//! is 0) and makes no SDL call. Failures return false, -1.0f, an empty string or vector, or leave the object empty,
//! with the reason in SDL_GetError.
//!
//! @warning    get() and release() hand out a raw ID; closing it with SDL_CloseAudioDevice bypasses Sdlx.
//! @warning    Destruction that bypasses Sdlx (a raw SDL_CloseAudioDevice, a raw SDL_QuitSubSystem) is not detected.
//! @warning    An AudioDevice is not thread safe; use one object from one thread at a time.
//! @see SDL_AudioDeviceID, SDL_OpenAudioDevice
class AudioDevice
{
  public:
    //! The postmix callback type.
    using PostmixCallback = std::function<void(SDL_AudioSpec const &spec, float *buffer, int buflen)>;

    //! Opens a device.
    //!
    //! @see SDL_OpenAudioDevice
    [[nodiscard]] static AudioDevice open(SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                          SDL_AudioSpec const *spec = nullptr) noexcept;

    //! Takes ownership of a logical device.
    explicit AudioDevice(SDL_AudioDeviceID device = 0) noexcept;

    //! Returns a handle that borrows a logical device.
    [[nodiscard]] static AudioDevice borrow(SDL_AudioDeviceID device) noexcept;

    //! Closes the device if this AudioDevice owns it.
    ~AudioDevice();

    //! Not allowed: an AudioDevice is move-only.
    AudioDevice(AudioDevice const &) = delete;

    //! Not allowed: an AudioDevice is move-only.
    AudioDevice &operator=(AudioDevice const &) = delete;

    //! Moves an AudioDevice, leaving the other one empty.
    AudioDevice(AudioDevice &&other) noexcept;

    //! Move-assignment operator.
    AudioDevice &operator=(AudioDevice &&other) noexcept;

    //! Returns the device ID.
    SDL_AudioDeviceID get() const noexcept;

    //! Tells whether there is a device, owned or borrowed.
    //!
    //! @return true if there is a device.
    explicit operator bool() const noexcept
    {
        return get() != 0;
    }

    //! Tells whether this AudioDevice owns its device, and so closes it.
    //!
    //! @return true for an owner.
    bool owns() const noexcept
    {
        return owns_;
    }

    //! Gives up the device and returns its ID; the AudioDevice is left empty.
    SDL_AudioDeviceID release() noexcept;

    //! Gains ownership of another device, closing the old one if this AudioDevice owned it.
    void reset(SDL_AudioDeviceID device = 0) noexcept;

    //! Exchanges the devices of two AudioDevices.
    void swap(AudioDevice &other) noexcept;

    //! Exchanges the devices of two AudioDevices. Found by argument-dependent lookup.
    //!
    //! @param	a,b		The AudioDevices to exchange
    friend void swap(AudioDevice &a, AudioDevice &b) noexcept
    {
        a.swap(b);
    }

    //! Pauses audio processing on the device.
    //!
    //! @see SDL_PauseAudioDevice
    bool pause() noexcept;

    //! Resumes audio processing on the device.
    //!
    //! @see SDL_ResumeAudioDevice
    bool resume() noexcept;

    //! Returns true if the device is paused.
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

    //! Gets the channel map of the device.
    //!
    //! @see SDL_GetAudioDeviceChannelMap
    std::vector<int> getChannelMap() const noexcept;

    //! Gets the name of the device.
    //!
    //! @see SDL_GetAudioDeviceName
    std::string getName() const noexcept;

    //! Returns true if the device is a playback device.
    //!
    //! @see SDL_IsAudioDevicePlayback
    bool isPlayback() const noexcept;

    //! Sets or clears the postmix callback.
    //!
    //! @see SDL_SetAudioPostmixCallback
    bool setPostmixCallback(PostmixCallback callback) noexcept;

    //! Binds a stream to the device.
    //!
    //! @see SDL_BindAudioStream
    bool bind(AudioStream &stream) noexcept;

    //! Binds streams to the device, all or none.
    //!
    //! @see SDL_BindAudioStreams
    bool bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! Unbinds a stream from its device.
    //!
    //! @see SDL_UnbindAudioStream
    static void unbind(AudioStream &stream) noexcept;

    //! Unbinds streams from their devices.
    //!
    //! @see SDL_UnbindAudioStreams
    static void unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! @name Queries on any device ID
    //! These accept physical, default or logical device IDs. They require the audio subsystem to be initialized and
    //! take no hold on it.
    //! @{

    //! Lists the physical playback devices.
    //!
    //! @see SDL_GetAudioPlaybackDevices
    static std::vector<SDL_AudioDeviceID> getPlaybackDevices() noexcept;

    //! Lists the physical recording devices.
    //!
    //! @see SDL_GetAudioRecordingDevices
    static std::vector<SDL_AudioDeviceID> getRecordingDevices() noexcept;

    //! Gets the name of a device.
    //!
    //! @see SDL_GetAudioDeviceName
    static std::string getName(SDL_AudioDeviceID device) noexcept;

    //! Gets the format of a device.
    //!
    //! @see SDL_GetAudioDeviceFormat
    static bool getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames = nullptr) noexcept;

    //! Gets the channel map of a device.
    //!
    //! @see SDL_GetAudioDeviceChannelMap
    static std::vector<int> getChannelMap(SDL_AudioDeviceID device) noexcept;

    //! Returns true if the ID is of a physical device.
    //!
    //! @see SDL_IsAudioDevicePhysical
    static bool isPhysical(SDL_AudioDeviceID device) noexcept;

    //! Returns true if the ID is of a playback device.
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

    //! Returns the name of the current audio driver.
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
