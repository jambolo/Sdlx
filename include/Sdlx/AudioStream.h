// An audio stream that converts audio between formats and queues it, with WAV loading, mixing and conversion.

#pragma once

#include "IOStream.h"
#include "Memory.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
struct SubsystemHoldState;
} // namespace detail

//! A move-only owner of an audio stream, which converts audio between formats and queues it.
//!
//! The stream converts the sample format, channels and frequency. It needs no audio initialization. An owner destroys
//! its stream, also after SDL_Quit (which does not destroy a stream created without audio). Failures return false, -1,
//! -1.0f or 0.0f, an empty vector or an empty handle, with the reason in SDL_GetError.
//!
//! @note An AudioStream taken while the audio subsystem is initialized (created, adopted, borrowed or reset to) reads
//! as empty once the stream is destroyed, at audio quit (also in SDL_Quit) or by another owner. An AudioStream created
//! without audio, or whose stream has SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN false, survives SDL_Quit.
//! @see SDL_AudioStream
class AudioStream
{
  private:
    struct LockState;

  public:
    //! A scoped, recursive lock on the stream.
    //!
    //! The locking thread may lock again and use the stream; other threads' calls on the stream wait. A Lock keeps the
    //! callbacks from running. Destroying the owning AudioStream (or the one it moved into) ends the Lock first. A Lock
    //! made through a borrowed handle ends only by its own destructor.
    //!
    //! @warning End a Lock on the thread that made it, and destroy an owner that has Locks on that thread. Do not call
    //! audio functions that take a device lock while holding a Lock.
    //! @see SDL_LockAudioStream, SDL_UnlockAudioStream
    class Lock
    {
      public:
        //! Locks the stream.
        explicit Lock(AudioStream const &stream) noexcept;

        //! Not allowed: a Lock must not be made from a temporary.
        //!
        //! @param	stream	The temporary.
        Lock(AudioStream &&stream) = delete;

        //! Not allowed: a Lock is not copied.
        Lock(Lock const &) = delete;

        //! Not allowed: a Lock is not copied.
        Lock &operator=(Lock const &) = delete;

        //! Not allowed: a Lock is not moved.
        Lock(Lock &&) = delete;

        //! Not allowed: a Lock is not moved.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the stream if the Lock is still in effect.
        ~Lock();

        //! Tells whether the Lock is in effect.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; // Shared with the AudioStream; nullptr if the lock failed.
    };

    //! The signature of a get or put callback. The AudioStream argument is a borrowed handle (owns() is false).
    using Callback = std::function<void(AudioStream &stream, int additionalAmount, int totalAmount)>;

    //! The signature of the completion of putDataNoCopy: the bytes and their length, as put.
    using CompletionCallback = std::function<void(void const *buf, int len)>;

    //! Adopts a stream: this object destroys it.
    //!
    //! @see SDL_AudioStream
    explicit AudioStream(SDL_AudioStream *stream = nullptr) noexcept;

    //! Creates a stream that converts from one format to another.
    //!
    //! @see SDL_CreateAudioStream
    AudioStream(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept;

    //! Returns a handle that borrows a stream without owning it.
    [[nodiscard]] static AudioStream borrow(SDL_AudioStream *stream) noexcept;

    //! Opens an audio device and creates a stream bound to it, paused.
    //!
    //! @see SDL_OpenAudioDeviceStream
    [[nodiscard]] static AudioStream openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec = nullptr,
                                                Callback callback = {}) noexcept;

    //! Destroys the stream if this object owns it.
    ~AudioStream();

    //! Not allowed: the stream has one owner.
    AudioStream(AudioStream const &) = delete;

    //! Not allowed: the stream has one owner.
    AudioStream &operator=(AudioStream const &) = delete;

    //! Takes the stream of another AudioStream, which is left empty.
    AudioStream(AudioStream &&other) noexcept;

    //! Destroys the owned stream, then takes the stream of another AudioStream, which is left empty.
    AudioStream &operator=(AudioStream &&other) noexcept;

    //! Gets the stream.
    SDL_AudioStream *get() const noexcept;

    //! Tells whether this object destroys its stream.
    //!
    //! @return true for an owner of a stream.
    bool owns() const noexcept { return owns_ && stream_ != nullptr; }

    //! Gives up the stream without destroying it.
    SDL_AudioStream *release() noexcept;

    //! Destroys the owned stream and adopts another.
    void reset(SDL_AudioStream *stream = nullptr) noexcept;

    //! Exchanges the streams and ownership with another AudioStream.
    void swap(AudioStream &other) noexcept;

    //! Exchanges two AudioStreams.
    //!
    //! @param	a	The first AudioStream.
    //! @param	b	The second AudioStream.
    friend void swap(AudioStream &a, AudioStream &b) noexcept { a.swap(b); }

    //! Tells whether there is a stream.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Gets the property set of the stream.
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

    //! Gets the frequency ratio, 1.0f by default.
    //!
    //! @see SDL_GetAudioStreamFrequencyRatio
    float getFrequencyRatio() const noexcept;

    //! Sets the frequency ratio, which speeds up or slows down the audio.
    //!
    //! @see SDL_SetAudioStreamFrequencyRatio
    bool setFrequencyRatio(float ratio) noexcept;

    //! Gets the gain, 1.0f by default.
    //!
    //! @see SDL_GetAudioStreamGain
    float getGain() const noexcept;

    //! Sets the gain, a multiplier of the output samples.
    //!
    //! @see SDL_SetAudioStreamGain
    bool setGain(float gain) noexcept;

    //! Gets the input channel map.
    //!
    //! @see SDL_GetAudioStreamInputChannelMap
    std::vector<int> getInputChannelMap() const noexcept;

    //! Gets the output channel map.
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

    //! Queues interleaved audio in the input format.
    //!
    //! @see SDL_PutAudioStreamData
    bool putData(void const *buf, int len) noexcept;

    //! Queues planar audio (one array per channel) in the input format.
    //!
    //! @see SDL_PutAudioStreamPlanarData
    bool putPlanarData(void const *const *channelBuffers, int numChannels, int numSamples) noexcept;

    //! Queues interleaved audio in the input format without copying it.
    //!
    //! @see SDL_PutAudioStreamDataNoCopy
    bool putDataNoCopy(void const *buf, int len, CompletionCallback onComplete = {}) noexcept;

    //! Queues interleaved audio in the input format without copying it, keeping the bytes alive while they are needed.
    bool putDataNoCopy(std::vector<Uint8> data) noexcept;

    //! Takes converted audio from the stream, in the output format.
    //!
    //! @see SDL_GetAudioStreamData
    int getData(void *buf, int len) noexcept;

    //! Gets the amount of converted data that getData can return now.
    //!
    //! @see SDL_GetAudioStreamAvailable
    int getAvailable() const noexcept;

    //! Gets the amount of data queued as input.
    //!
    //! @see SDL_GetAudioStreamQueued
    int getQueued() const noexcept;

    //! Marks the end of the input.
    //!
    //! @see SDL_FlushAudioStream
    bool flush() noexcept;

    //! Drops all queued data.
    //!
    //! @see SDL_ClearAudioStream
    bool clear() noexcept;

    //! Sets the callback that is called before data is converted for getData.
    //!
    //! @see SDL_SetAudioStreamGetCallback
    bool setGetCallback(Callback callback) noexcept;

    //! Sets the callback that is called after putData queued data.
    //!
    //! @see SDL_SetAudioStreamPutCallback
    bool setPutCallback(Callback callback) noexcept;

    //! Gets the device the stream is bound to.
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

    //! Tells whether the device the stream is bound to is paused.
    //!
    //! @see SDL_AudioStreamDevicePaused
    bool isDevicePaused() const noexcept;

    //! Locks the stream until the returned Lock ends.
    //!
    //! @return The Lock; invalid on failure.
    //! @see SDL_LockAudioStream
    [[nodiscard]] Lock lock() const & noexcept { return Lock(*this); }

    //! Not allowed on a temporary.
    Lock lock() const && = delete;

    //! Loads a WAV file.
    //!
    //! @see SDL_LoadWAV
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(char const *path, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Loads WAV data from a stream, which is left open.
    //!
    //! @see SDL_LoadWAV_IO
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(IOStream &src, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Loads WAV data from a stream and closes it.
    //!
    //! @see SDL_LoadWAV_IO
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(IOStream &&src, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Mixes audio into a buffer, clamping the sum.
    //!
    //! @see SDL_MixAudio
    static bool mix(Uint8 *dst, Uint8 const *src, SDL_AudioFormat format, Uint32 len, float volume) noexcept;

    //! Converts audio in one call.
    //!
    //! @see SDL_ConvertAudioSamples
    [[nodiscard]] static SdlPtr<Uint8[]> convertSamples(SDL_AudioSpec const &srcSpec, Uint8 const *srcData, int srcLen,
                                                        SDL_AudioSpec const &dstSpec, int &dstLen) noexcept;

    //! Gets the name of a format.
    //!
    //! @param	format	The format.
    //! @return A static string, which the caller must not free.
    //! @see SDL_GetAudioFormatName
    static char const *getFormatName(SDL_AudioFormat format) noexcept { return SDL_GetAudioFormatName(format); }

    //! Gets the value that is silence in a format.
    //!
    //! @param	format	The format.
    //! @return 0x80 for SDL_AUDIO_U8, otherwise 0.
    //! @see SDL_GetSilenceValueForFormat
    static int getSilenceValue(SDL_AudioFormat format) noexcept { return SDL_GetSilenceValueForFormat(format); }

  private:
    // The state shared between an AudioStream and its Locks.
    struct LockState
    {
        SDL_AudioStream *stream = nullptr; // The locked stream; nullptr once the owner ended the locks.
        int count = 0;                     // Live Locks on the stream made through this handle.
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
