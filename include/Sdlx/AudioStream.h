// An audio stream that converts audio between formats and queues it, with WAV loading, mixing and conversion.

#pragma once

#include "Memory.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <iosfwd>
#include <memory>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
class ObjectState;
struct SubsystemHoldState;
} // namespace detail

//! A queue of audio that converts between formats.
//!
//! Audio is put into a stream in one format and taken out in another. The stream converts the sample format, channel
//! layout and sample rate as needed, and can change the gain and playback speed. To play sound, bind a stream to an
//! AudioDevice (or create both with openDevice) and put audio into it; the device takes what it needs. To record,
//! bind a stream to a recording device and take audio from it. A stream that is bound to no device converts audio in
//! memory, and needs no audio subsystem.
//!
//! Audio can also be supplied or consumed on demand, through callbacks (setGetCallback, setPutCallback).
//!
//! An AudioStream is move-only, and destroys its stream when it is destroyed. An AudioStream made by borrow uses a
//! stream that something else owns, and never destroys it.
//!
//! When the audio subsystem quits, it destroys the streams created while it was running, and their AudioStreams become
//! empty: get returns nullptr and their functions fail. Two kinds of stream are not destroyed then, and their
//! AudioStreams can still be used, even after SDL_Quit: a stream created while the audio subsystem was not
//! initialized, and one whose SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN property was set to false (except a stream from
//! openDevice). A default-constructed or moved-from AudioStream is empty too.
//!
//! Functions report failure with false, -1, 0 or an empty result; call SDL_GetError for the reason.
//!
//! get returns the SDL_AudioStream, for SDL functions that AudioStream doesn't provide.
//!
//! @warning Do not call SDL_DestroyAudioStream on the pointer that get returns.
//! @see SDL_AudioStream
class AudioStream {
  public:
    //! A format of audio samples.
    //!
    //! @see SDL_AudioFormat
    enum class Format : std::underlying_type_t<SDL_AudioFormat> {
        //! An unspecified format.
        UNKNOWN = SDL_AUDIO_UNKNOWN,
        //! Unsigned 8-bit samples.
        U8 = SDL_AUDIO_U8,
        //! Signed 8-bit samples.
        S8 = SDL_AUDIO_S8,
        //! Signed 16-bit little-endian samples.
        S16LE = SDL_AUDIO_S16LE,
        //! Signed 16-bit big-endian samples.
        S16BE = SDL_AUDIO_S16BE,
        //! Signed 32-bit little-endian samples.
        S32LE = SDL_AUDIO_S32LE,
        //! Signed 32-bit big-endian samples.
        S32BE = SDL_AUDIO_S32BE,
        //! 32-bit floating-point little-endian samples.
        F32LE = SDL_AUDIO_F32LE,
        //! 32-bit floating-point big-endian samples.
        F32BE = SDL_AUDIO_F32BE,
        //! Signed 16-bit samples in native byte order.
        S16 = SDL_AUDIO_S16,
        //! Signed 32-bit samples in native byte order.
        S32 = SDL_AUDIO_S32,
        //! 32-bit floating-point samples in native byte order.
        F32 = SDL_AUDIO_F32,
    };

  private:
    struct LockState;

  public:
    //! A scoped lock on a stream.
    //!
    //! While a Lock exists, other threads' calls on the stream wait, and the stream's callbacks do not run on other
    //! threads. Use it to protect data that a callback shares with the rest of the program:
    //!
    //! @code{.cpp}
    //! {
    //!     AudioStream::Lock lock(stream);
    //!     playhead = 0; // the get callback also uses playhead, and cannot run now
    //! } // unlocked here
    //! @endcode
    //!
    //! The lock is recursive: the thread that holds a Lock may make more Locks on the stream and call the stream's
    //! functions. If locking fails, the Lock tests false and locks nothing; call SDL_GetError for the reason.
    //! A Lock can't be copied or moved.
    //!
    //! When the AudioStream that owns the stream is destroyed, its Locks end before the stream is destroyed: they
    //! test false from then on. The Locks follow the stream when the AudioStream is moved. A Lock made through an
    //! AudioStream from borrow ends only when the Lock itself is destroyed.
    //!
    //! @warning End a Lock on the thread that made it, and destroy an AudioStream that has Locks on that thread.
    //! @warning While holding a Lock, do not call functions that work on an audio device, such as AudioDevice::bind,
    //! AudioDevice::unbind, pauseDevice or resumeDevice: such a call can deadlock with the device's audio thread.
    //! @note Keep the Lock in a named variable. A temporary Lock ends at the end of its statement.
    //! @see SDL_LockAudioStream, SDL_UnlockAudioStream
    class Lock {
      public:
        //! Locks a stream.
        //!
        //! @see SDL_LockAudioStream
        explicit Lock(AudioStream const &stream) noexcept;

        Lock(AudioStream &&stream) = delete;

        Lock(Lock const &) = delete;

        //! Not allowed: a Lock is not copied.
        Lock &operator=(Lock const &) = delete;

        Lock(Lock &&) = delete;

        //! Not allowed: a Lock is not moved.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the stream.
        //!
        //! @see SDL_UnlockAudioStream
        ~Lock();

        //! Tests whether the Lock is in effect.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; // Shared with the AudioStream; nullptr if the lock failed.
    };

    //! The type of a get or put callback.
    //!
    //! stream is the stream the callback was set on, as an AudioStream that does not own it. additionalAmount and
    //! totalAmount are byte counts; setGetCallback and setPutCallback say what they measure.
    using Callback = std::function<void(AudioStream &stream, int additionalAmount, int totalAmount)>;

    //! The type of a putDataNoCopy completion callback.
    //!
    //! It is called when the stream no longer needs the data. buf and len are the pointer and the length that were
    //! given to putDataNoCopy.
    using CompletionCallback = std::function<void(void const *buf, int len)>;

    //! Takes ownership of a stream.
    //!
    //! @see SDL_AudioStream, SDL_DestroyAudioStream
    explicit AudioStream(SDL_AudioStream *stream = nullptr) noexcept;

    //! Creates a stream that converts from one format to another.
    //!
    //! @see SDL_CreateAudioStream
    AudioStream(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept;

    //! Makes an AudioStream that uses a stream without owning it.
    [[nodiscard]] static AudioStream borrow(SDL_AudioStream *stream) noexcept;

    //! Opens an audio device and creates a stream bound to it.
    //!
    //! @see SDL_OpenAudioDeviceStream
    [[nodiscard]] static AudioStream openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec = nullptr,
                                                Callback callback = {}) noexcept;

    //! Destroys the AudioStream.
    //!
    //! @see SDL_DestroyAudioStream
    ~AudioStream();

    AudioStream(AudioStream const &) = delete;

    //! Not allowed: the stream has one owner.
    AudioStream &operator=(AudioStream const &) = delete;

    //! Moves a stream from another AudioStream.
    AudioStream(AudioStream &&other) noexcept;

    //! Replaces the stream with one moved from another AudioStream.
    //!
    //! @see SDL_DestroyAudioStream
    AudioStream &operator=(AudioStream &&other) noexcept;

    //! Returns the stream.
    SDL_AudioStream *get() const noexcept;

    //! Tells whether the AudioStream owns its stream.
    //!
    //! An AudioStream owns the stream it created or was given, and destroys it; one from borrow, and the one passed to
    //! a callback, do not. owns stays true after the audio subsystem destroys the stream; test the AudioStream itself
    //! (operator bool) to learn whether the stream still exists.
    //!
    //! @return true if the AudioStream owns its stream.
    bool owns() const noexcept { return owns_ && stream_ != nullptr; }

    //! Gives up the stream without destroying it.
    SDL_AudioStream *release() noexcept;

    //! Replaces the stream with another.
    //!
    //! @see SDL_DestroyAudioStream
    void reset(SDL_AudioStream *stream = nullptr) noexcept;

    //! Exchanges streams with another AudioStream.
    void swap(AudioStream &other) noexcept;

    //! Exchanges two AudioStreams.
    //!
    //! It does what a.swap(b) does. It is found by argument-dependent lookup, so call it unqualified.
    //!
    //! @param a,b The AudioStreams to exchange
    friend void swap(AudioStream &a, AudioStream &b) noexcept { a.swap(b); }

    //! Tests whether the AudioStream holds a stream.
    //!
    //! An AudioStream is empty if it was default-constructed, moved from, released or reset to nullptr, if creating
    //! its stream failed, or if its stream has been destroyed (when the audio subsystem quit, for example).
    //!
    //! @return true if the AudioStream holds a stream.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns the stream's properties.
    //!
    //! @see SDL_GetAudioStreamProperties
    Properties getProperties() const noexcept;

    //! Gets the input and output formats.
    //!
    //! @see SDL_GetAudioStreamFormat
    bool getFormat(SDL_AudioSpec *srcSpec, SDL_AudioSpec *dstSpec) const noexcept;

    //! Changes the input and output formats.
    //!
    //! @see SDL_SetAudioStreamFormat
    bool setFormat(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept;

    //! Returns the frequency ratio.
    //!
    //! @see SDL_GetAudioStreamFrequencyRatio
    float getFrequencyRatio() const noexcept;

    //! Sets the frequency ratio.
    //!
    //! @see SDL_SetAudioStreamFrequencyRatio
    bool setFrequencyRatio(float ratio) noexcept;

    //! Returns the gain.
    //!
    //! @see SDL_GetAudioStreamGain
    float getGain() const noexcept;

    //! Sets the gain.
    //!
    //! @see SDL_SetAudioStreamGain
    bool setGain(float gain) noexcept;

    //! Returns the input channel map.
    //!
    //! @see SDL_GetAudioStreamInputChannelMap
    std::vector<int> getInputChannelMap() const noexcept;

    //! Returns the output channel map.
    //!
    //! @see SDL_GetAudioStreamOutputChannelMap
    std::vector<int> getOutputChannelMap() const noexcept;

    //! Sets the input channel map.
    //!
    //! @see SDL_SetAudioStreamInputChannelMap
    bool setInputChannelMap(int const *chmap, int count) noexcept;

    //! Sets the output channel map.
    //!
    //! @see SDL_SetAudioStreamOutputChannelMap
    bool setOutputChannelMap(int const *chmap, int count) noexcept;

    //! Adds audio to the stream.
    //!
    //! @see SDL_PutAudioStreamData
    bool putData(void const *buf, int len) noexcept;

    //! Adds audio that has a separate array for each channel.
    //!
    //! @see SDL_PutAudioStreamPlanarData
    bool putPlanarData(void const *const *channelBuffers, int numChannels, int numSamples) noexcept;

    //! Adds audio to the stream without copying it.
    //!
    //! @see SDL_PutAudioStreamDataNoCopy
    bool putDataNoCopy(void const *buf, int len, CompletionCallback onComplete = {}) noexcept;

    //! Adds a vector of audio to the stream without copying it.
    //!
    //! @see SDL_PutAudioStreamDataNoCopy
    bool putDataNoCopy(std::vector<std::uint8_t> data) noexcept;

    //! Takes converted audio from the stream.
    //!
    //! @see SDL_GetAudioStreamData
    int getData(void *buf, int len) noexcept;

    //! Returns the amount of converted audio that can be taken now.
    //!
    //! @see SDL_GetAudioStreamAvailable
    int getAvailable() const noexcept;

    //! Returns the amount of audio queued as input.
    //!
    //! @see SDL_GetAudioStreamQueued
    int getQueued() const noexcept;

    //! Makes all the audio put in so far available to be taken out.
    //!
    //! @see SDL_FlushAudioStream
    bool flush() noexcept;

    //! Discards all the audio in the stream.
    //!
    //! @see SDL_ClearAudioStream
    bool clear() noexcept;

    //! Sets the callback that is called when audio is requested from the stream.
    //!
    //! @see SDL_SetAudioStreamGetCallback
    bool setGetCallback(Callback callback) noexcept;

    //! Sets the callback that is called when audio is added to the stream.
    //!
    //! @see SDL_SetAudioStreamPutCallback
    bool setPutCallback(Callback callback) noexcept;

    //! Returns the device the stream is bound to.
    //!
    //! @see SDL_GetAudioStreamDevice
    SDL_AudioDeviceID getDevice() const noexcept;

    //! Pauses the device the stream is bound to.
    //!
    //! @see SDL_PauseAudioStreamDevice
    bool pauseDevice() noexcept;

    //! Resumes the device the stream is bound to.
    //!
    //! @see SDL_ResumeAudioStreamDevice
    bool resumeDevice() noexcept;

    //! Tests whether the device the stream is bound to is paused.
    //!
    //! @see SDL_AudioStreamDevicePaused
    bool isDevicePaused() const noexcept;

    //! Locks the stream.
    //!
    //! It does what constructing a Lock does; see Lock. Keep the result in a named variable, because the stream is
    //! unlocked when the Lock is destroyed:
    //!
    //! @code{.cpp}
    //! auto lock = stream.lock();
    //! @endcode
    //!
    //! @return The Lock, which tests false if locking failed.
    //! @see SDL_LockAudioStream
    [[nodiscard]] Lock lock() const & noexcept { return Lock(*this); }

    //! Not allowed: a temporary AudioStream cannot be locked.
    Lock lock() const && = delete;

    //! Loads a WAV file.
    //!
    //! @see SDL_LoadWAV
    [[nodiscard]] static SdlPtr<std::uint8_t[]> loadWAV(char const *path, SDL_AudioSpec &spec,
                                                        std::uint32_t &length) noexcept;

    //! Loads WAV data from a standard input stream.
    //!
    //! @see SDL_LoadWAV_IO
    [[nodiscard]] static SdlPtr<std::uint8_t[]> loadWAV(std::istream &src, SDL_AudioSpec &spec,
                                                        std::uint32_t &length) noexcept;

    //! Mixes audio into a buffer.
    //!
    //! @see SDL_MixAudio
    static bool mix(std::uint8_t *dst, std::uint8_t const *src, Format format, std::uint32_t len,
                    float volume) noexcept;

    //! Converts a buffer of audio to another format.
    //!
    //! @see SDL_ConvertAudioSamples
    [[nodiscard]] static SdlPtr<std::uint8_t[]> convertSamples(SDL_AudioSpec const &srcSpec,
                                                               std::uint8_t const *srcData, int srcLen,
                                                               SDL_AudioSpec const &dstSpec, int &dstLen) noexcept;

    //! Returns the name of a sample format.
    //!
    //! The name is the format's SDL identifier as text, such as "SDL_AUDIO_S16LE", for logs and messages.
    //!
    //! @param format The format
    //! @return The name, or "SDL_AUDIO_UNKNOWN" if the format isn't recognized. The string is static; the caller must
    //!         not free it.
    //! @see SDL_GetAudioFormatName
    static char const *getFormatName(Format format) noexcept {
        return SDL_GetAudioFormatName(static_cast<SDL_AudioFormat>(format));
    }

    //! Returns the byte value that is silence in a sample format.
    //!
    //! Fill a buffer with this value (with memset, for example) to make it silent.
    //!
    //! @param format The format
    //! @return 0x80 for AudioStream::Format::U8, otherwise 0.
    //! @see SDL_GetSilenceValueForFormat
    static int getSilenceValue(Format format) noexcept {
        return SDL_GetSilenceValueForFormat(static_cast<SDL_AudioFormat>(format));
    }

  private:
    // The state shared between an AudioStream and its Locks.
    struct LockState {
        SDL_AudioStream *stream = nullptr;          // The locked stream; nullptr once the owner ended the locks.
        int count = 0;                              // Live Locks on the stream made through this handle.
        std::shared_ptr<detail::ObjectState> state; // Observes the stream; nullptr if audio was not initialized.
    };

    // Destroys the stream if owned, then becomes empty.
    void destroy() noexcept;

    // Takes a stream, observing it if audio is initialized; becomes empty if the observation fails (an owner then
    // destroys the stream).
    void take(SDL_AudioStream *stream, bool owns) noexcept;

    // Sets or clears the get callback (put false) or the put callback (put true).
    bool setCallback(bool put, Callback callback) noexcept;

    SDL_AudioStream *stream_ = nullptr;                // The stream, or nullptr.
    bool owns_ = false;                                // Whether this object destroys the stream.
    std::shared_ptr<detail::ObjectState> state_;       // Observes the stream; nullptr if audio was not initialized.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps audio up for a stream made by openDevice.
    mutable std::shared_ptr<LockState> locks_;         // Created by the first Lock; shared with every Lock.
};

} // namespace Sdlx
