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

//! A move-only owner (or borrower) of a logical SDL_AudioDeviceID, opened with SDL_OpenAudioDevice. An empty
//! AudioDevice (default-constructed, moved-from, released or failed to open) has no device. An owner closes its device
//! when destroyed or given another; closing unbinds, but does not destroy, the streams bound to it. A borrowed handle
//! (from borrow) never closes the device and holds no audio subsystem.
//!
//! An owner holds the SDL audio subsystem; open initializes audio if needed. After SDL_Quit an owner reads as empty
//! (get() is 0) and makes no SDL call. Failures return false, -1.0f, an empty string or vector, or leave the object
//! empty, with the reason in SDL_GetError.
//!
//! @warning    get() and release() hand out a raw ID; closing it with SDL_CloseAudioDevice bypasses Sdlx.
//! @warning    Destruction that bypasses Sdlx (a raw SDL_CloseAudioDevice, a raw SDL_QuitSubSystem) is not detected.
//! @warning    An AudioDevice is not thread safe; use one object from one thread at a time.
class AudioDevice
{
  public:
    //! The postmix callback type.
    using PostmixCallback = std::function<void(SDL_AudioSpec const &spec, float *buffer, int buflen)>;

    //! Opens a device. Takes a hold on the audio subsystem first (initializing it if needed). On failure the
    //! AudioDevice is empty; call SDL_GetError for the reason.
    //!
    //! @param	device	A physical device ID, SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, SDL_AUDIO_DEVICE_DEFAULT_RECORDING or a
    //!                 logical device ID
    //! @param	spec	The requested format, or nullptr for the device format
    //! @return The opened device, unpaused; empty on failure.
    [[nodiscard]] static AudioDevice open(SDL_AudioDeviceID device = SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                          SDL_AudioSpec const *spec = nullptr) noexcept;

    //! Takes ownership of a logical device, and holds the audio subsystem while owning it. If the audio subsystem
    //! can not be held, the device is closed and the AudioDevice is empty.
    //!
    //! @param	device	The logical device ID to own. It may be 0.
    //! @warning   Ownership is transferred. Do not call SDL_CloseAudioDevice.
    explicit AudioDevice(SDL_AudioDeviceID device = 0) noexcept;

    //! Returns a handle that borrows a logical device. It never closes the device and holds no audio subsystem.
    //!
    //! @param	device	The logical device ID to borrow. It may be 0.
    //! @return The handle.
    //! @warning   The handle is not told when the device is closed.
    [[nodiscard]] static AudioDevice borrow(SDL_AudioDeviceID device) noexcept;

    //! Destructor. Closes the device if this AudioDevice owns it.
    ~AudioDevice();

    AudioDevice(AudioDevice const &) = delete;
    AudioDevice &operator=(AudioDevice const &) = delete;

    //! Move constructor. The other AudioDevice is left empty.
    //!
    //! @param	other	The device to move from.
    AudioDevice(AudioDevice &&other) noexcept;

    //! Move-assignment operator. Closes this device first if it owns one.
    //!
    //! @param	other	The device to move from.
    //! @return This.
    AudioDevice &operator=(AudioDevice &&other) noexcept;

    //! Returns the device ID, or 0 if there is none or (for an owner) SDL has quit since it was opened.
    //!
    //! @return The ID.
    //! @warning   The ID is borrowed. Do not call SDL_CloseAudioDevice on it.
    SDL_AudioDeviceID get() const noexcept;

    //! Returns true if there is a device, owned or borrowed.
    explicit operator bool() const noexcept
    {
        return get() != 0;
    }

    //! Returns true if this AudioDevice owns its device, and so closes it.
    bool owns() const noexcept
    {
        return owns_;
    }

    //! Gives up the device and returns its ID; the AudioDevice is left empty. A postmix callback is cleared first.
    //!
    //! @return The ID; 0 if there was none.
    //! @warning   Ownership is transferred. The caller must call SDL_CloseAudioDevice on the returned ID.
    //! @warning   The ID from a borrowed handle carries no ownership; do not close it.
    SDL_AudioDeviceID release() noexcept;

    //! Gains ownership of another device, closing the old one if this AudioDevice owned it.
    //!
    //! @param	device	The logical device ID to own. It may be 0.
    //! @warning   Ownership is transferred. Do not call SDL_CloseAudioDevice.
    void reset(SDL_AudioDeviceID device = 0) noexcept;

    //! Exchanges the devices of two AudioDevices.
    //!
    //! @param	other	The AudioDevice to exchange with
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
    //! @return false on failure; call SDL_GetError for the reason.
    bool pause() noexcept;

    //! Resumes audio processing on the device.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool resume() noexcept;

    //! Returns true if the device is paused.
    bool isPaused() const noexcept;

    //! Returns the gain of the device.
    //!
    //! @return The gain; -1.0f on failure.
    float getGain() const noexcept;

    //! Sets the gain of the device.
    //!
    //! @param	gain	The gain, 0.0f or more
    //! @return false on failure (a negative gain among them); call SDL_GetError for the reason.
    bool setGain(float gain) noexcept;

    //! Gets the format of the device.
    //!
    //! @param	spec			Receives the format
    //! @param	sampleFrames	Receives the buffer size in sample frames, or nullptr
    //! @return false on failure; call SDL_GetError for the reason.
    bool getFormat(SDL_AudioSpec &spec, int *sampleFrames = nullptr) const noexcept;

    //! Gets the channel map of the device.
    //!
    //! @return The map; empty if the device uses the default order, or on failure.
    std::vector<int> getChannelMap() const noexcept;

    //! Gets the name of the device.
    //!
    //! @return The name; empty on failure.
    std::string getName() const noexcept;

    //! Returns true if the device is a playback device.
    bool isPlayback() const noexcept;

    //! Sets or clears the postmix callback, which sees the audio just before it goes to the hardware. It runs on the
    //! audio thread of the device with the device lock held. The buffer is interleaved F32 (spec.format is always
    //! SDL_AUDIO_F32) and may be changed. A callable that throws terminates the program.
    //!
    //! @param	callback	The callback; an empty one clears the current callback
    //! @return false on failure (an empty or borrowed device among them), the old callback staying; call SDL_GetError
    //!         for the reason.
    bool setPostmixCallback(PostmixCallback callback) noexcept;

    //! Binds a stream to the device.
    //!
    //! @param	stream	The stream. An empty one makes the call fail.
    //! @return false on failure; call SDL_GetError for the reason.
    bool bind(AudioStream &stream) noexcept;

    //! Binds streams to the device, all or none.
    //!
    //! @param	streams		The streams. An empty vector succeeds.
    //! @return false on failure; call SDL_GetError for the reason.
    bool bind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! Unbinds a stream from its device.
    //!
    //! @param	stream	The stream
    static void unbind(AudioStream &stream) noexcept;

    //! Unbinds streams from their devices.
    //!
    //! @param	streams		The streams
    static void unbind(std::vector<std::reference_wrapper<AudioStream>> const &streams) noexcept;

    //! @name Queries on any device ID
    //! These accept physical, default or logical device IDs. They require the audio subsystem to be initialized and
    //! take no hold on it.
    //! @{

    //! Lists the physical playback devices.
    //!
    //! @return The IDs; empty if there are none or on failure.
    static std::vector<SDL_AudioDeviceID> getPlaybackDevices() noexcept;

    //! Lists the physical recording devices.
    //!
    //! @return The IDs; empty if there are none or on failure.
    static std::vector<SDL_AudioDeviceID> getRecordingDevices() noexcept;

    //! Gets the name of a device.
    //!
    //! @param	device	The device ID
    //! @return The name; empty on failure.
    static std::string getName(SDL_AudioDeviceID device) noexcept;

    //! Gets the format of a device.
    //!
    //! @param	device			The device ID
    //! @param	spec			Receives the format
    //! @param	sampleFrames	Receives the buffer size in sample frames, or nullptr
    //! @return false on failure; call SDL_GetError for the reason.
    static bool getFormat(SDL_AudioDeviceID device, SDL_AudioSpec &spec, int *sampleFrames = nullptr) noexcept;

    //! Gets the channel map of a device.
    //!
    //! @param	device	The device ID
    //! @return The map; empty if the device uses the default order, or on failure.
    static std::vector<int> getChannelMap(SDL_AudioDeviceID device) noexcept;

    //! Returns true if the ID is of a physical device.
    //!
    //! @param	device	The device ID
    static bool isPhysical(SDL_AudioDeviceID device) noexcept;

    //! Returns true if the ID is of a playback device.
    //!
    //! @param	device	The device ID
    static bool isPlayback(SDL_AudioDeviceID device) noexcept;

    //! Returns the number of built-in audio drivers.
    static int getNumDrivers() noexcept;

    //! Returns the name of a built-in audio driver.
    //!
    //! @param	index	The index, from 0 to getNumDrivers() - 1
    //! @return The name, owned by SDL; nullptr if out of range.
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the current audio driver.
    //!
    //! @return The name, owned by SDL; nullptr if audio is not initialized.
    static char const *getCurrentDriver() noexcept;

    //! @}

  private:
    //! Closes the device if owned, drops the postmix registration and the hold, and becomes empty.
    void destroy() noexcept;

    //! Becomes the owner of a device, or closes it if the audio hold failed. Assumes this is empty.
    //!
    //! @param	device	The device ID
    //! @param	hold	The audio hold
    void adopt(SDL_AudioDeviceID device, detail::SubsystemHold hold) noexcept;

    SDL_AudioDeviceID id_ = 0;                         //!< The logical device ID; 0 if empty.
    bool owns_ = false;                                //!< Whether this closes the device.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< Owner only: the audio hold.
    std::shared_ptr<void> postmix_; //!< The postmix registration's token: get() is its userdata; reset() unregisters.
};

} // namespace Sdlx
