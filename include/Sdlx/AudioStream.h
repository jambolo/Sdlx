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

//! A move-only owner of an SDL_AudioStream, which converts audio between formats (sample format, channels, frequency)
//! and queues it. It needs no audio initialization. An owner destroys its stream, also after SDL_Quit (SDL does not
//! destroy a stream created without audio).
//!
//! Sdlx makes the checks SDL makes only with CHECK_PARAM itself, with SDL's messages. Failures return false, -1,
//! -1.0f or 0.0f, an empty vector or an empty handle, with the reason in SDL_GetError.
//!
//! @note An AudioStream taken while the audio subsystem is initialized (created, adopted, borrowed or reset to) reads as
//! empty once SDL destroys the stream, at audio quit (also in SDL_Quit) or by another owner. An AudioStream created
//! without audio, or whose stream has SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN false, survives SDL_Quit.
class AudioStream
{
  private:
    struct LockState;

  public:
    //! A scoped, recursive lock on the stream. The locking thread may lock again and use the stream; other threads'
    //! calls on the stream wait. SDL holds the stream lock while it runs the callbacks, so a Lock keeps them from
    //! running. Destroying the owning AudioStream (or the one it moved into) ends the Lock first, since SDL requires
    //! unlocking before a destroy. A Lock made through a borrowed handle ends only by its own destructor.
    //!
    //! @warning End a Lock on the thread that made it, and destroy an owner that has Locks on that thread. Do not call
    //! SDL audio functions that take a device lock while holding a Lock.
    class Lock
    {
      public:
        //! Locks the stream. If the AudioStream is empty (SDL_InvalidParamError), allocation fails (SDL_OutOfMemory) or
        //! SDL refuses, the Lock is invalid.
        //!
        //! @param	stream	The stream to lock; only an lvalue is accepted.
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
        //!
        //! @return true if the stream is locked and the Lock was not ended.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; //!< Shared with the AudioStream; nullptr if the lock failed.
    };

    //! The signature of a get or put callback. The AudioStream argument is a borrowed handle (owns() is false).
    using Callback = std::function<void(AudioStream &stream, int additionalAmount, int totalAmount)>;

    //! The signature of the completion of putDataNoCopy: the bytes and their length, as put.
    using CompletionCallback = std::function<void(void const *buf, int len)>;

    //! Adopts a stream: this object destroys it. It makes no SDL call.
    //!
    //! @param	stream	The stream, or nullptr for an empty AudioStream.
    explicit AudioStream(SDL_AudioStream *stream = nullptr) noexcept;

    //! Creates a stream that converts from one format to another. Either spec may be nullptr (that side is unset until
    //! setFormat). If a spec is invalid or SDL fails, the AudioStream is empty and the reason is in SDL_GetError.
    //!
    //! @param	srcSpec	The format of the data put in, or nullptr.
    //! @param	dstSpec	The format of the data taken out, or nullptr.
    AudioStream(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept;

    //! Wraps a stream without owning it. If audio is initialized, the handle observes the stream and reads as empty once
    //! SDL destroys it (at audio quit or through another owner); if the observation cannot be set up, it is empty.
    //!
    //! @warning Without audio initialized the stream must outlive the handle; it is never destroyed through it.
    //!
    //! @param	stream	The stream, or nullptr for an empty handle.
    //! @return A borrowed handle.
    [[nodiscard]] static AudioStream borrow(SDL_AudioStream *stream) noexcept;

    //! Opens an audio device and creates a stream bound to it, paused. A playback device gets a stream that converts
    //! from spec to the device format; a recording device, from the device format to spec. A null spec means the device
    //! format. The stream holds the audio subsystem (initializing it if needed) until it is destroyed, reset, released
    //! or moved over. Destroying the stream closes its device. If audio cannot be initialized, SDL fails or the callback
    //! cannot be set, the result is empty and the reason is in SDL_GetError.
    //!
    //! @warning Closing the device directly (raw SDL_CloseAudioDevice, or an AudioDevice adopting getDevice()) orphans
    //! the stream: it stays alive but is unbound.
    //!
    //! @param	device		The device ID, or SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK or SDL_AUDIO_DEVICE_DEFAULT_RECORDING.
    //! @param	spec		The format of the application side of the stream, or nullptr for the device format.
    //! @param	callback	Set as the get callback for a playback device or the put callback for a recording device,
    //!                     or empty for none.
    //! @return The stream, or an empty AudioStream on failure.
    [[nodiscard]] static AudioStream openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec = nullptr,
                                                Callback callback = {}) noexcept;

    //! Destroys the stream if this object owns it.
    ~AudioStream();

    //! Not allowed: the stream has one owner.
    AudioStream(AudioStream const &) = delete;

    //! Not allowed: the stream has one owner.
    AudioStream &operator=(AudioStream const &) = delete;

    //! Takes the stream of another AudioStream, which is left empty.
    //!
    //! @param	other	The AudioStream to take from.
    AudioStream(AudioStream &&other) noexcept;

    //! Destroys the owned stream, then takes the stream of another AudioStream, which is left empty.
    //!
    //! @param	other	The AudioStream to take from.
    //! @return This object.
    AudioStream &operator=(AudioStream &&other) noexcept;

    //! Gets the stream.
    //!
    //! @return The stream, or nullptr if empty or if SDL destroyed it (see the class note).
    SDL_AudioStream *get() const noexcept;

    //! Tells whether this object destroys its stream.
    //!
    //! @return true for an owner of a stream.
    bool owns() const noexcept { return owns_ && stream_ != nullptr; }

    //! Gives up the stream without destroying it. An AudioStream made by openDevice also drops its hold on audio:
    //! releasing the last audio hold quits audio, which destroys the released stream (as Window::release documents).
    //!
    //! @return The stream, or nullptr if empty.
    SDL_AudioStream *release() noexcept;

    //! Destroys the owned stream and adopts another.
    //!
    //! @param	stream	The new stream, or nullptr to become empty.
    void reset(SDL_AudioStream *stream = nullptr) noexcept;

    //! Exchanges the streams and ownership with another AudioStream.
    //!
    //! @param	other	The AudioStream to exchange with.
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

    //! Gets the property set of the stream. SDL creates it on the first call and owns it.
    //!
    //! @return A borrowed Properties; empty if this AudioStream is empty.
    Properties getProperties() const noexcept;

    //! Gets the input and output formats.
    //!
    //! @note SDL fails if a requested side has no format set. An empty AudioStream zeroes the outputs.
    //!
    //! @param	srcSpec	Receives the input format, or nullptr.
    //! @param	dstSpec	Receives the output format, or nullptr.
    //! @return true on success.
    bool getFormat(SDL_AudioSpec *srcSpec, SDL_AudioSpec *dstSpec) const noexcept;

    //! Changes the input and output formats. A nullptr spec leaves that side unchanged.
    //!
    //! @param	srcSpec	The new input format, or nullptr.
    //! @param	dstSpec	The new output format, or nullptr.
    //! @return true on success.
    bool setFormat(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept;

    //! Gets the frequency ratio, 1.0f by default.
    //!
    //! @return The ratio, or 0.0f if this AudioStream is empty.
    float getFrequencyRatio() const noexcept;

    //! Sets the frequency ratio, which speeds up or slows down the audio.
    //!
    //! @note SDL accepts ratios from 0.01f to 100.0f.
    //!
    //! @param	ratio	The ratio.
    //! @return true on success.
    bool setFrequencyRatio(float ratio) noexcept;

    //! Gets the gain, 1.0f by default.
    //!
    //! @return The gain, or -1.0f if this AudioStream is empty.
    float getGain() const noexcept;

    //! Sets the gain, a multiplier of the output samples.
    //!
    //! @param	gain	The gain, not negative.
    //! @return true on success.
    bool setGain(float gain) noexcept;

    //! Gets the input channel map.
    //!
    //! @return A copy of the map; empty when no map is set (an identity map reads as none).
    std::vector<int> getInputChannelMap() const noexcept;

    //! Gets the output channel map.
    //!
    //! @return A copy of the map; empty when no map is set (an identity map reads as none).
    std::vector<int> getOutputChannelMap() const noexcept;

    //! Sets the input channel map. An empty AudioStream is refused here, because SDL 3.4.20 forms the stream's spec
    //! address before checking it.
    //!
    //! @param	chmap	One source channel index per channel (-1 for silence), or nullptr to reset the map.
    //! @param	count	The number of entries, which must equal the channel count of the input format.
    //! @return true on success.
    bool setInputChannelMap(int const *chmap, int count) noexcept;

    //! Sets the output channel map. An empty AudioStream is refused here, because SDL 3.4.20 forms the stream's spec
    //! address before checking it.
    //!
    //! @param	chmap	One source channel index per channel (-1 for silence), or nullptr to reset the map.
    //! @param	count	The number of entries, which must equal the channel count of the output format.
    //! @return true on success.
    bool setOutputChannelMap(int const *chmap, int count) noexcept;

    //! Queues interleaved audio in the input format.
    //!
    //! @note SDL refuses a length that is not a whole number of sample frames, and a stream without both formats.
    //!
    //! @param	buf	The audio data.
    //! @param	len	The length in bytes; 0 does nothing.
    //! @return true on success.
    bool putData(void const *buf, int len) noexcept;

    //! Queues planar audio (one array per channel) in the input format. An array may be nullptr (silence), and fewer
    //! arrays than channels leave the rest silent. For a mono stream SDL 3.4.20 reads past the array or fails instead
    //! of writing silence, so a mono stream refuses a missing channel (numChannels 0 or a nullptr first array) with
    //! `Parameter 'channel_buffers' is invalid`.
    //!
    //! @param	channelBuffers	The arrays, one per channel.
    //! @param	numChannels	The number of arrays, or -1 for the channel count of the stream.
    //! @param	numSamples	The number of sample frames in each array; 0 does nothing.
    //! @return true on success.
    bool putPlanarData(void const *const *channelBuffers, int numChannels, int numSamples) noexcept;

    //! Queues interleaved audio in the input format without copying it. The completion runs exactly once, with the
    //! stream lock held, on the thread that consumes (after a flush), clears or destroys the data - or at once for
    //! zero bytes - and never when the put fails (the completion is then destroyed uncalled).
    //!
    //! @warning The bytes must stay valid and unchanged until the completion runs (or, with no completion, until the
    //! stream is cleared or destroyed).
    //!
    //! @param	buf	The audio data.
    //! @param	len	The length in bytes; 0 completes at once.
    //! @param	onComplete	Called when SDL is done with the bytes, or empty for none.
    //! @return true on success.
    bool putDataNoCopy(void const *buf, int len, CompletionCallback onComplete = {}) noexcept;

    //! Queues interleaved audio in the input format without copying it. This object owns the bytes until SDL is done
    //! with them.
    //!
    //! @param	data	The audio data; empty does nothing.
    //! @return true on success.
    bool putDataNoCopy(std::vector<Uint8> data) noexcept;

    //! Takes converted audio from the stream, in the output format.
    //!
    //! @note A partial output frame is chopped off.
    //!
    //! @param	buf	Receives the data.
    //! @param	len	The size of the buffer in bytes.
    //! @return The number of bytes written, or -1 on failure.
    int getData(void *buf, int len) noexcept;

    //! Gets the amount of converted data that getData can return now.
    //!
    //! @return The size in bytes in the output format, or -1 on failure.
    int getAvailable() const noexcept;

    //! Gets the amount of data queued as input.
    //!
    //! @return The size in bytes in the input format, or -1 on failure.
    int getQueued() const noexcept;

    //! Marks the end of the input. With resampling, it releases the data held back for the resampler.
    //!
    //! @return true on success.
    bool flush() noexcept;

    //! Drops all queued data.
    //!
    //! @return true on success.
    bool clear() noexcept;

    //! Sets the callback that SDL calls before it converts data for getData. The arguments are the amount of data the
    //! call needs (additionalAmount) and the total amount asked for (totalAmount), in bytes of the input format; the
    //! callback may put data that the same getData returns. An empty Callback clears the callback.
    //!
    //! The callback runs with the stream lock held, on the thread that calls getData (or SDL's audio thread for a
    //! stream bound to a device). It receives a borrowed AudioStream, must not destroy the stream, and may put or get
    //! data. It is attached to the SDL stream, so moving or releasing the owner keeps it. The owner clears it (waiting
    //! for a call in progress) before destroying the stream.
    //!
    //! @note SDL_Quit destroys the stream's properties and with them the callable, so a callback set before it does
    //! nothing afterwards, and a stream whose properties existed before SDL_Quit can't get new callbacks. A callable
    //! that throws terminates the program.
    //!
    //! @param	callback	The callback, or an empty Callback to clear.
    //! @return true on success.
    bool setGetCallback(Callback callback) noexcept;

    //! Sets the callback that SDL calls after putData queued data. The arguments are the increase of the data
    //! available in the output format (both the same value), in bytes. An empty Callback clears the callback.
    //!
    //! The callback runs with the stream lock held, on the thread that calls putData (or SDL's audio thread for a
    //! stream bound to a device). It receives a borrowed AudioStream, must not destroy the stream, and may put or get
    //! data. It is attached to the SDL stream, so moving or releasing the owner keeps it. The owner clears it (waiting
    //! for a call in progress) before destroying the stream.
    //!
    //! @note SDL_Quit destroys the stream's properties and with them the callable, so a callback set before it does
    //! nothing afterwards, and a stream whose properties existed before SDL_Quit can't get new callbacks. A callable
    //! that throws terminates the program.
    //!
    //! @param	callback	The callback, or an empty Callback to clear.
    //! @return true on success.
    bool setPutCallback(Callback callback) noexcept;

    //! Gets the device the stream is bound to.
    //!
    //! @return The device ID, or 0 if the stream is unbound or empty (call SDL_GetError for the reason).
    SDL_AudioDeviceID getDevice() const noexcept;

    //! Pauses the device the stream is bound to.
    //!
    //! @return true on success; false if the stream is empty or unbound.
    bool pauseDevice() noexcept;

    //! Resumes the device the stream is bound to.
    //!
    //! @return true on success; false if the stream is empty or unbound.
    bool resumeDevice() noexcept;

    //! Tells whether the device the stream is bound to is paused.
    //!
    //! @return true if paused; false if not, or if the stream is empty or unbound.
    bool isDevicePaused() const noexcept;

    //! Locks the stream until the returned Lock ends.
    //!
    //! @return The Lock; invalid on failure.
    [[nodiscard]] Lock lock() const & noexcept { return Lock(*this); }

    //! Not allowed on a temporary.
    Lock lock() const && = delete;

    //! Loads a WAV file. The outputs are zero on failure.
    //!
    //! @param	path	The file path.
    //! @param	spec	Receives the format of the audio.
    //! @param	length	Receives the length in bytes.
    //! @return The samples, or an empty handle on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(char const *path, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Loads WAV data from a stream, which is left open. The outputs are zero on failure.
    //!
    //! @param	src	The stream.
    //! @param	spec	Receives the format of the audio.
    //! @param	length	Receives the length in bytes.
    //! @return The samples, or an empty handle on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(IOStream &src, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Loads WAV data from a stream and closes it, also on failure (a borrowed stream is left open). The outputs are
    //! zero on failure.
    //!
    //! @param	src	The stream.
    //! @param	spec	Receives the format of the audio.
    //! @param	length	Receives the length in bytes.
    //! @return The samples, or an empty handle on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadWAV(IOStream &&src, SDL_AudioSpec &spec, Uint32 &length) noexcept;

    //! Mixes audio into a buffer, clamping the sum. It refuses null pointers when len is above 0, because SDL checks
    //! none.
    //!
    //! @param	dst	The buffer mixed into.
    //! @param	src	The audio to add.
    //! @param	format	The sample format of both.
    //! @param	len	The length in bytes.
    //! @param	volume	The multiplier of src; 0 changes nothing.
    //! @return true on success.
    static bool mix(Uint8 *dst, Uint8 const *src, SDL_AudioFormat format, Uint32 len, float volume) noexcept;

    //! Converts audio in one call.
    //!
    //! @param	srcSpec	The format of the input.
    //! @param	srcData	The input.
    //! @param	srcLen	The input length in bytes.
    //! @param	dstSpec	The format of the output.
    //! @param	dstLen	Receives the output length in bytes; 0 on failure.
    //! @return The converted audio, or an empty handle on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> convertSamples(SDL_AudioSpec const &srcSpec, Uint8 const *srcData, int srcLen, SDL_AudioSpec const &dstSpec, int &dstLen) noexcept;

    //! Gets the name of a format.
    //!
    //! @param	format	The format.
    //! @return SDL's static string, never freed.
    static char const *getFormatName(SDL_AudioFormat format) noexcept { return SDL_GetAudioFormatName(format); }

    //! Gets the value that is silence in a format.
    //!
    //! @param	format	The format.
    //! @return 0x80 for SDL_AUDIO_U8, otherwise 0.
    static int getSilenceValue(SDL_AudioFormat format) noexcept { return SDL_GetSilenceValueForFormat(format); }

  private:
    //! The state shared between an AudioStream and its Locks.
    struct LockState
    {
        SDL_AudioStream *stream = nullptr; //!< The locked stream; nullptr once the owner ended the locks.
        int count = 0;                     //!< Live Locks on the stream made through this handle.
        std::shared_ptr<detail::ObjectState> state; //!< Observes the stream; nullptr if audio was not initialized.
    };

    //! Destroys the stream if owned, then becomes empty.
    void destroy() noexcept;

    //! Takes a stream, observing it if audio is initialized; becomes empty if the observation fails (an owner then
    //! destroys the stream).
    //!
    //! @param	stream	The stream, or nullptr.
    //! @param	owns	Whether this object destroys the stream.
    void take(SDL_AudioStream *stream, bool owns) noexcept;

    //! Sets or clears the get or put callback.
    //!
    //! @param	put			true for the put callback, false for the get callback.
    //! @param	callback	The callable, or empty to clear.
    //! @return true on success.
    bool setCallback(bool put, Callback callback) noexcept;

    SDL_AudioStream *stream_ = nullptr;        //!< The stream, or nullptr.
    bool owns_ = false;                        //!< Whether this object destroys the stream.
    std::shared_ptr<detail::ObjectState> state_; //!< Observes the stream; nullptr if audio was not initialized.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< Keeps audio up for a stream made by openDevice.
    mutable std::shared_ptr<LockState> locks_; //!< Created by the first Lock; shared with every Lock.
};

} // namespace Sdlx
