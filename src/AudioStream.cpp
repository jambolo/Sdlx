#include "AudioStream.h"

#include "Callbacks.h"
#include "Lifetime.h"
#include "Take.h"

#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace Sdlx
{

namespace
{

// SDL checks these only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
bool checkSpec(SDL_AudioSpec const *spec, bool source)
{
    switch (spec->format)
    {
    case SDL_AUDIO_U8:
    case SDL_AUDIO_S8:
    case SDL_AUDIO_S16LE:
    case SDL_AUDIO_S16BE:
    case SDL_AUDIO_S32LE:
    case SDL_AUDIO_S32BE:
    case SDL_AUDIO_F32LE:
    case SDL_AUDIO_F32BE:
        break;
    default:
        return SDL_InvalidParamError(source ? "src_spec->format" : "dst_spec->format");
    }
    if (spec->channels < 1 || spec->channels > 8)
    {
        return SDL_InvalidParamError(source ? "src_spec->channels" : "dst_spec->channels");
    }
    if (spec->freq <= 0)
    {
        return SDL_InvalidParamError(source ? "src_spec->freq" : "dst_spec->freq");
    }
    return true;
}

// The addresses of the two elements are the attach keys of the get and put callbacks.
char const g_callbackKeys[2] = {0, 0};

using Registration = detail::CallbackRegistration<void(SDL_AudioStream *, int, int)>;

} // namespace

bool AudioStream::setCallback(bool put, Callback callback) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    void const *key = put ? &g_callbackKeys[1] : &g_callbackKeys[0];
    if (!callback)
    {
        bool cleared = put ? SDL_SetAudioStreamPutCallback(s, nullptr, nullptr)
                           : SDL_SetAudioStreamGetCallback(s, nullptr, nullptr);
        if (!cleared)
        {
            return false;
        }
        std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetAudioStreamProperties(s));
        if (state)
        {
            (void)state->detach(key);
        }
        return true;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetAudioStreamProperties(s));
    if (!state)
    {
        return false;
    }
    std::shared_ptr<Registration> registration;
    try
    {
        registration = std::make_shared<Registration>(
            [fn = std::move(callback)](SDL_AudioStream *stream, int additional, int total) {
                AudioStream borrowed;
                borrowed.stream_ = stream;
                fn(borrowed, additional, total);
            });
    }
    catch (std::bad_alloc const &)
    {
        return SDL_OutOfMemory();
    }
    if (!*registration)
    {
        return false;
    }
    std::shared_ptr<void> previous = state->attach(key, registration);
    if (state->attached(key) != registration)
    {
        return SDL_OutOfMemory();
    }
    bool set = put ? SDL_SetAudioStreamPutCallback(s, Registration::trampoline, registration->userdata())
                   : SDL_SetAudioStreamGetCallback(s, Registration::trampoline, registration->userdata());
    if (!set)
    {
        if (previous)
        {
            (void)state->attach(key, previous);
        }
        else
        {
            (void)state->detach(key);
        }
        return false;
    }
    return true;
}

//! @details If the AudioStream is empty, allocation fails or the lock is refused, the Lock is invalid.
//! @param	stream	The stream to lock; only an lvalue is accepted.
//! @see SDL_LockAudioStream
AudioStream::Lock::Lock(AudioStream const &stream) noexcept
{
    SDL_AudioStream *s = stream.get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return;
    }
    std::shared_ptr<LockState> state = stream.locks_;
    if (!state)
    {
        try
        {
            state = std::make_shared<LockState>();
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return;
        }
    }
    state->stream = s;
    state->state = stream.state_;
    if (!SDL_LockAudioStream(s))
    {
        return;
    }
    stream.locks_ = state;
    ++state->count;
    state_ = std::move(state);
}

//! @details It makes no SDL call once the stream has been destroyed.
//! @see SDL_UnlockAudioStream
AudioStream::Lock::~Lock()
{
    if (state_ && state_->stream != nullptr)
    {
        --state_->count;
        if (!(state_->state && state_->state->wasDestroyed()))
        {
            SDL_UnlockAudioStream(state_->stream);
        }
    }
}

//! @return true if the stream is locked and the Lock was not ended.
AudioStream::Lock::operator bool() const noexcept
{
    return state_ && state_->stream != nullptr;
}

//! @details If audio is initialized, the AudioStream observes the stream and reads as empty once the stream is
//! destroyed; if the observation cannot be set up, the stream is destroyed at once and the AudioStream is empty.
//! @param	stream	The stream, or nullptr for an empty AudioStream.
//! @see SDL_DestroyAudioStream
AudioStream::AudioStream(SDL_AudioStream *stream) noexcept
{
    take(stream, true);
}

//! @details Either spec may be nullptr (that side is unset until setFormat). If a spec is invalid or the stream cannot
//! be created, the AudioStream is empty and the reason is in SDL_GetError.
//! @param	srcSpec	The format of the data put in, or nullptr.
//! @param	dstSpec	The format of the data taken out, or nullptr.
AudioStream::AudioStream(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept
{
    if (srcSpec != nullptr && !checkSpec(srcSpec, true))
    {
        return;
    }
    if (dstSpec != nullptr && !checkSpec(dstSpec, false))
    {
        return;
    }
    take(SDL_CreateAudioStream(srcSpec, dstSpec), true);
}

void AudioStream::take(SDL_AudioStream *stream, bool owns) noexcept
{
    stream_ = stream;
    owns_ = false;
    state_.reset();
    if (stream == nullptr)
    {
        return;
    }
    if (SDL_WasInit(SDL_INIT_AUDIO) != 0)
    {
        state_ = detail::getObjectState(SDL_GetAudioStreamProperties(stream));
        if (!state_)
        {
            if (owns)
            {
                SDL_DestroyAudioStream(stream);
            }
            stream_ = nullptr;
            return;
        }
    }
    owns_ = owns;
}

//! @return The stream, or nullptr if empty or if it was destroyed (see the class note).
SDL_AudioStream *AudioStream::get() const noexcept
{
    return state_ && state_->wasDestroyed() ? nullptr : stream_;
}

//! @details If audio is initialized, the handle observes the stream and reads as empty once it is destroyed (at audio
//! quit or through another owner); if the observation cannot be set up, it is empty.
//! @param	stream	The stream, or nullptr for an empty handle.
//! @return A borrowed handle.
//! @warning Without audio initialized the stream must outlive the handle; it is never destroyed through it.
AudioStream AudioStream::borrow(SDL_AudioStream *stream) noexcept
{
    AudioStream result;
    result.take(stream, false);
    return result;
}

//! @details The Locks made through this AudioStream end first, and the get and put callbacks are cleared, waiting for a
//! call in progress. An empty or borrowed AudioStream makes no SDL call.
//! @see SDL_DestroyAudioStream
AudioStream::~AudioStream()
{
    destroy();
}

//! @param	other	The AudioStream to take from.
AudioStream::AudioStream(AudioStream &&other) noexcept
    : stream_(std::exchange(other.stream_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_)), locks_(std::move(other.locks_))
{
    other.state_.reset();
    other.hold_.reset();
    other.locks_.reset();
}

//! @details Destroys the stream this AudioStream owned, as the destructor does.
//! @param	other	The AudioStream to take from.
//! @return This AudioStream.
//! @see SDL_DestroyAudioStream
AudioStream &AudioStream::operator=(AudioStream &&other) noexcept
{
    if (this != &other)
    {
        destroy();
        stream_ = std::exchange(other.stream_, nullptr);
        owns_ = std::exchange(other.owns_, false);
        state_ = std::move(other.state_);
        other.state_.reset();
        hold_ = std::move(other.hold_);
        other.hold_.reset();
        locks_ = std::move(other.locks_);
        other.locks_.reset();
    }
    return *this;
}

//! @details An AudioStream made by openDevice also drops its hold on audio: releasing the last audio hold quits audio,
//! which destroys the released stream (as Window::release documents).
//! @return The stream, or nullptr if empty.
SDL_AudioStream *AudioStream::release() noexcept
{
    SDL_AudioStream *s = get();
    owns_ = false;
    locks_.reset();
    state_.reset();
    stream_ = nullptr;
    hold_.reset();
    return s;
}

//! @details Destroys the stream this AudioStream owned, as the destructor does, then adopts the new one as the adopting
//! constructor does. Resetting an owner to its own stream does nothing.
//! @param	stream	The new stream, or nullptr to become empty.
//! @see SDL_DestroyAudioStream
void AudioStream::reset(SDL_AudioStream *stream) noexcept
{
    // Destroying the stream first would leave this AudioStream adopting a freed pointer.
    if (stream != nullptr && owns_ && stream == get())
    {
        return;
    }
    destroy();
    take(stream, true);
}

//! @param	other	The AudioStream to exchange with.
void AudioStream::swap(AudioStream &other) noexcept
{
    std::swap(stream_, other.stream_);
    std::swap(owns_, other.owns_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
    locks_.swap(other.locks_);
}

void AudioStream::destroy() noexcept
{
    SDL_AudioStream *s = get();
    if (locks_)
    {
        if (owns_)
        {
            if (s != nullptr)
            {
                for (int i = 0; i < locks_->count; ++i)
                {
                    SDL_UnlockAudioStream(s);
                }
            }
            locks_->count = 0;
            locks_->stream = nullptr;
        }
        locks_.reset();
    }
    if (owns_ && s != nullptr)
    {
        // SDL takes the stream lock, so no callback is in flight afterwards.
        SDL_SetAudioStreamGetCallback(s, nullptr, nullptr);
        SDL_SetAudioStreamPutCallback(s, nullptr, nullptr);
        SDL_DestroyAudioStream(s);
        // Releases the callables now.
        detail::runDeferredReleases();
    }
    stream_ = nullptr;
    owns_ = false;
    state_.reset();
    hold_.reset();
}

//! @details A playback device gets a stream that converts from spec to the device format; a recording device, from the
//! device format to spec. A null spec means the device format. The stream holds the audio subsystem (initializing it if
//! needed) until it is destroyed, reset, released or moved over. Destroying the stream closes its device. If audio
//! cannot be initialized, the device cannot be opened or the callback cannot be set, the result is empty and the reason
//! is in SDL_GetError.
//! @param	device		The device ID, or SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK or SDL_AUDIO_DEVICE_DEFAULT_RECORDING.
//! @param	spec		The format of the application side of the stream, or nullptr for the device format.
//! @param	callback	Set as the get callback for a playback device or the put callback for a recording device, or
//!                     empty for none.
//! @return The stream, or an empty AudioStream on failure.
//! @warning Closing the device directly (raw SDL_CloseAudioDevice, or an AudioDevice adopting getDevice()) orphans the
//! stream: it stays alive but is unbound.
AudioStream AudioStream::openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec, Callback callback) noexcept
{
    AudioStream result;
    detail::SubsystemHold hold(SDL_INIT_AUDIO);
    if (!hold)
    {
        return result;
    }
    result.take(SDL_OpenAudioDeviceStream(device, spec, nullptr, nullptr), true);
    if (result.stream_ == nullptr)
    {
        return result;
    }
    result.hold_ = std::move(hold);
    if (callback)
    {
        bool const playback = SDL_IsAudioDevicePlayback(result.getDevice());
        if (!result.setCallback(!playback, std::move(callback)))
        {
            result.reset();
        }
    }
    return result;
}

//! @return The device ID, or 0 if the stream is unbound or empty (call SDL_GetError for the reason).
SDL_AudioDeviceID AudioStream::getDevice() const noexcept
{
    SDL_AudioStream *s = get();
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return 0;
    }
    return SDL_GetAudioStreamDevice(s);
}

//! @return true on success; false if the stream is empty or unbound.
bool AudioStream::pauseDevice() noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_PauseAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

//! @return true on success; false if the stream is empty or unbound.
bool AudioStream::resumeDevice() noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_ResumeAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

//! @return true if paused; false if not, or if the stream is empty or unbound.
bool AudioStream::isDevicePaused() const noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_AudioStreamDevicePaused(s) : SDL_InvalidParamError("stream");
}

//! @details The set is created on the first call, and the caller must not destroy it.
//! @return A borrowed Properties; empty if this AudioStream is empty.
Properties AudioStream::getProperties() const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return Properties();
    }
    return Properties::borrow(SDL_GetAudioStreamProperties(s));
}

//! @note It fails if a requested side has no format set. An empty AudioStream zeroes the outputs.
//! @param	srcSpec	Receives the input format, or nullptr.
//! @param	dstSpec	Receives the output format, or nullptr.
//! @return true on success.
bool AudioStream::getFormat(SDL_AudioSpec *srcSpec, SDL_AudioSpec *dstSpec) const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        if (srcSpec != nullptr)
        {
            *srcSpec = SDL_AudioSpec{};
        }
        if (dstSpec != nullptr)
        {
            *dstSpec = SDL_AudioSpec{};
        }
        return SDL_InvalidParamError("stream");
    }
    return SDL_GetAudioStreamFormat(s, srcSpec, dstSpec);
}

//! @details A nullptr spec leaves that side unchanged.
//! @param	srcSpec	The new input format, or nullptr.
//! @param	dstSpec	The new output format, or nullptr.
//! @return true on success.
bool AudioStream::setFormat(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream and specs only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    if (srcSpec != nullptr && !checkSpec(srcSpec, true))
    {
        return false;
    }
    if (dstSpec != nullptr && !checkSpec(dstSpec, false))
    {
        return false;
    }
    return SDL_SetAudioStreamFormat(s, srcSpec, dstSpec);
}

//! @return The ratio, or 0.0f if this AudioStream is empty.
float AudioStream::getFrequencyRatio() const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return 0.0f;
    }
    return SDL_GetAudioStreamFrequencyRatio(s);
}

//! @note Ratios from 0.01f to 100.0f are accepted.
//! @param	ratio	The ratio.
//! @return true on success.
bool AudioStream::setFrequencyRatio(float ratio) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamFrequencyRatio(s, ratio);
}

//! @return The gain, or -1.0f if this AudioStream is empty.
float AudioStream::getGain() const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return -1.0f;
    }
    return SDL_GetAudioStreamGain(s);
}

//! @param	gain	The gain, not negative.
//! @return true on success.
bool AudioStream::setGain(float gain) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream and gain only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    if (gain < 0.0f)
    {
        return SDL_InvalidParamError("gain");
    }
    return SDL_SetAudioStreamGain(s, gain);
}

//! @return A copy of the map; empty when no map is set (an identity map reads as none).
std::vector<int> AudioStream::getInputChannelMap() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamInputChannelMap(get(), &count), count);
}

//! @return A copy of the map; empty when no map is set (an identity map reads as none).
std::vector<int> AudioStream::getOutputChannelMap() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamOutputChannelMap(get(), &count), count);
}

//! @details An empty AudioStream is refused.
//! @param	chmap	One source channel index per channel (-1 for silence), or nullptr to reset the map.
//! @param	count	The number of entries, which must equal the channel count of the input format.
//! @return true on success.
bool AudioStream::setInputChannelMap(int const *chmap, int count) noexcept
{
    SDL_AudioStream *s = get();
    // SDL 3.4.20 forms the stream's spec address before checking it, which is undefined for nullptr.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamInputChannelMap(s, chmap, count);
}

//! @details An empty AudioStream is refused.
//! @param	chmap	One source channel index per channel (-1 for silence), or nullptr to reset the map.
//! @param	count	The number of entries, which must equal the channel count of the output format.
//! @return true on success.
bool AudioStream::setOutputChannelMap(int const *chmap, int count) noexcept
{
    SDL_AudioStream *s = get();
    // SDL 3.4.20 forms the stream's spec address before checking it, which is undefined for nullptr.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamOutputChannelMap(s, chmap, count);
}

//! @note A length that is not a whole number of sample frames is refused, and so is a stream without both formats.
//! @param	buf	The audio data.
//! @param	len	The length in bytes; 0 does nothing.
//! @return true on success.
bool AudioStream::putData(void const *buf, int len) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    if (buf == nullptr)
    {
        return SDL_InvalidParamError("buf");
    }
    if (len < 0)
    {
        return SDL_InvalidParamError("len");
    }
    return SDL_PutAudioStreamData(s, buf, len);
}

//! @details The completion runs exactly once, with the stream lock held, on the thread that consumes (after a flush),
//! clears or destroys the data - or at once for zero bytes - and never when the put fails (the completion is then
//! destroyed uncalled).
//! @param	buf	The audio data.
//! @param	len	The length in bytes; 0 completes at once.
//! @param	onComplete	Called when the bytes are no longer needed, or empty for none.
//! @return true on success.
//! @warning The bytes must stay valid and unchanged until the completion runs (or, with no completion, until the
//! stream is cleared or destroyed).
bool AudioStream::putDataNoCopy(void const *buf, int len, CompletionCallback onComplete) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    if (buf == nullptr)
    {
        return SDL_InvalidParamError("buf");
    }
    if (len < 0)
    {
        return SDL_InvalidParamError("len");
    }
    if (!onComplete)
    {
        return SDL_PutAudioStreamDataNoCopy(s, buf, len, nullptr, nullptr);
    }
    detail::OneShotCallback<void(void const *, int)> record(std::move(onComplete));
    if (!record)
    {
        return false;
    }
    if (!SDL_PutAudioStreamDataNoCopy(s, buf, len, decltype(record)::trampoline, record.userdata()))
    {
        return false;
    }
    (void)record.release();
    return true;
}

//! @details The bytes are kept alive while they are needed.
//! @param	data	The audio data; empty does nothing.
//! @return true on success.
//! @see SDL_PutAudioStreamDataNoCopy
bool AudioStream::putDataNoCopy(std::vector<Uint8> data) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    // SDL takes an int length.
    if (data.size() > static_cast<std::size_t>(SDL_MAX_SINT32))
    {
        return SDL_InvalidParamError("len");
    }
    if (data.empty())
    {
        return true;
    }
    try
    {
        auto owned = std::make_shared<std::vector<Uint8>>(std::move(data));
        void const *bytes = owned->data();
        int const length = static_cast<int>(owned->size());
        return putDataNoCopy(bytes, length, [owned](void const *, int) {});
    }
    catch (std::bad_alloc const &)
    {
        return SDL_OutOfMemory();
    }
}

//! @details An array may be nullptr (silence), and fewer arrays than channels leave the rest silent. A mono stream
//! refuses a missing channel (numChannels 0 or a nullptr first array) with `Parameter 'channel_buffers' is invalid`.
//! @param	channelBuffers	The arrays, one per channel.
//! @param	numChannels	The number of arrays, or -1 for the channel count of the stream.
//! @param	numSamples	The number of sample frames in each array; 0 does nothing.
//! @return true on success.
bool AudioStream::putPlanarData(void const *const *channelBuffers, int numChannels, int numSamples) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    if (channelBuffers == nullptr)
    {
        return SDL_InvalidParamError("channel_buffers");
    }
    if (numSamples < 0)
    {
        return SDL_InvalidParamError("num_samples");
    }
    if (numSamples > 0)
    {
        // SDL 3.4.20 defect: a mono stream ignores numChannels and reads channelBuffers[0] without checking it.
        SDL_AudioSpec spec{};
        if (SDL_GetAudioStreamFormat(s, &spec, nullptr) && spec.channels == 1 &&
            (numChannels == 0 || channelBuffers[0] == nullptr))
        {
            return SDL_InvalidParamError("channel_buffers");
        }
    }
    return SDL_PutAudioStreamPlanarData(s, channelBuffers, numChannels, numSamples);
}

//! @note A partial output frame is chopped off.
//! @param	buf	Receives the data.
//! @param	len	The size of the buffer in bytes.
//! @return The number of bytes written, or -1 on failure.
int AudioStream::getData(void *buf, int len) noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return -1;
    }
    if (buf == nullptr)
    {
        SDL_InvalidParamError("buf");
        return -1;
    }
    if (len < 0)
    {
        SDL_InvalidParamError("len");
        return -1;
    }
    return SDL_GetAudioStreamData(s, buf, len);
}

//! @return The size in bytes in the output format, or -1 on failure.
int AudioStream::getAvailable() const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return -1;
    }
    return SDL_GetAudioStreamAvailable(s);
}

//! @return The size in bytes in the input format, or -1 on failure.
int AudioStream::getQueued() const noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        SDL_InvalidParamError("stream");
        return -1;
    }
    return SDL_GetAudioStreamQueued(s);
}

//! @details With resampling, it releases the data held back for the resampler.
//! @return true on success.
bool AudioStream::flush() noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    return SDL_FlushAudioStream(s);
}

//! @return true on success.
bool AudioStream::clear() noexcept
{
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr)
    {
        return SDL_InvalidParamError("stream");
    }
    return SDL_ClearAudioStream(s);
}

//! @details The arguments are the amount of data the call needs (additionalAmount) and the total amount asked for
//! (totalAmount), in bytes of the input format; the callback may put data that the same getData returns. An empty
//! Callback clears the callback.
//!
//! The callback runs with the stream lock held, on the thread that calls getData (or the device's audio thread for a
//! stream bound to a device). It receives a borrowed AudioStream, must not destroy the stream, and may put or get data.
//! It is attached to the stream itself, so moving or releasing the owner keeps it. The owner clears it (waiting for a
//! call in progress) before destroying the stream.
//! @note A callback set before SDL_Quit does nothing afterwards, and a stream whose properties existed before SDL_Quit
//! can't get new callbacks. A callable that throws terminates the program.
//! @param	callback	The callback, or an empty Callback to clear.
//! @return true on success.
bool AudioStream::setGetCallback(Callback callback) noexcept
{
    return setCallback(false, std::move(callback));
}

//! @details The arguments are the increase of the data available in the output format (both the same value), in
//! bytes. An empty Callback clears the callback.
//!
//! The callback runs with the stream lock held, on the thread that calls putData (or the device's audio thread for a
//! stream bound to a device). It receives a borrowed AudioStream, must not destroy the stream, and may put or get data.
//! It is attached to the stream itself, so moving or releasing the owner keeps it. The owner clears it (waiting for a
//! call in progress) before destroying the stream.
//! @note A callback set before SDL_Quit does nothing afterwards, and a stream whose properties existed before SDL_Quit
//! can't get new callbacks. A callable that throws terminates the program.
//! @param	callback	The callback, or an empty Callback to clear.
//! @return true on success.
bool AudioStream::setPutCallback(Callback callback) noexcept
{
    return setCallback(true, std::move(callback));
}

//! @details The outputs are zero on failure.
//! @param	path	The file path.
//! @param	spec	Receives the format of the audio.
//! @param	length	Receives the length in bytes.
//! @return The samples, or an empty handle on failure.
SdlPtr<Uint8[]> AudioStream::loadWAV(char const *path, SDL_AudioSpec &spec, Uint32 &length) noexcept
{
    spec = SDL_AudioSpec{};
    length = 0;
    // SDL checks the path only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (path == nullptr || *path == '\0')
    {
        SDL_InvalidParamError("file");
        return nullptr;
    }
    Uint8 *buffer = nullptr;
    SDL_LoadWAV(path, &spec, &buffer, &length);
    return SdlPtr<Uint8[]>(buffer);
}

//! @details The stream is left open. The outputs are zero on failure.
//! @param	src	The stream.
//! @param	spec	Receives the format of the audio.
//! @param	length	Receives the length in bytes.
//! @return The samples, or an empty handle on failure.
SdlPtr<Uint8[]> AudioStream::loadWAV(IOStream &src, SDL_AudioSpec &spec, Uint32 &length) noexcept
{
    spec = SDL_AudioSpec{};
    length = 0;
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (src.get() == nullptr)
    {
        SDL_InvalidParamError("src");
        return nullptr;
    }
    Uint8 *buffer = nullptr;
    SDL_LoadWAV_IO(src.get(), false, &spec, &buffer, &length);
    return SdlPtr<Uint8[]>(buffer);
}

//! @details The stream is closed, also on failure (a borrowed stream is left open). The outputs are zero on failure.
//! @param	src	The stream.
//! @param	spec	Receives the format of the audio.
//! @param	length	Receives the length in bytes.
//! @return The samples, or an empty handle on failure.
SdlPtr<Uint8[]> AudioStream::loadWAV(IOStream &&src, SDL_AudioSpec &spec, Uint32 &length) noexcept
{
    IOStream stream(std::move(src));
    SdlPtr<Uint8[]> data = loadWAV(stream, spec, length);
    (void)stream.close();
    return data;
}

//! @details It refuses null pointers when len is above 0.
//! @param	dst	The buffer mixed into.
//! @param	src	The audio to add.
//! @param	format	The sample format of both.
//! @param	len	The length in bytes.
//! @param	volume	The multiplier of src; 0 changes nothing.
//! @return true on success.
bool AudioStream::mix(Uint8 *dst, Uint8 const *src, SDL_AudioFormat format, Uint32 len, float volume) noexcept
{
    // SDL 3.4.20's SDL_MixAudio checks no pointer.
    if (dst == nullptr && len > 0)
    {
        return SDL_InvalidParamError("dst");
    }
    if (src == nullptr && len > 0)
    {
        return SDL_InvalidParamError("src");
    }
    return SDL_MixAudio(dst, src, format, len, volume);
}

//! @param	srcSpec	The format of the input.
//! @param	srcData	The input.
//! @param	srcLen	The input length in bytes.
//! @param	dstSpec	The format of the output.
//! @param	dstLen	Receives the output length in bytes; 0 on failure.
//! @return The converted audio, or an empty handle on failure.
SdlPtr<Uint8[]> AudioStream::convertSamples(SDL_AudioSpec const &srcSpec, Uint8 const *srcData, int srcLen,
                                            SDL_AudioSpec const &dstSpec, int &dstLen) noexcept
{
    dstLen = 0;
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (srcData == nullptr)
    {
        SDL_InvalidParamError("src_data");
        return nullptr;
    }
    if (srcLen < 0)
    {
        SDL_InvalidParamError("src_len");
        return nullptr;
    }
    if (!checkSpec(&srcSpec, true) || !checkSpec(&dstSpec, false))
    {
        return nullptr;
    }
    Uint8 *dst = nullptr;
    int len = 0;
    if (!SDL_ConvertAudioSamples(&srcSpec, srcData, srcLen, &dstSpec, &dst, &len))
    {
        return nullptr;
    }
    dstLen = len;
    return SdlPtr<Uint8[]>(dst);
}

} // namespace Sdlx
