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

AudioStream::Lock::operator bool() const noexcept
{
    return state_ && state_->stream != nullptr;
}

AudioStream::AudioStream(SDL_AudioStream *stream) noexcept
{
    take(stream, true);
}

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

SDL_AudioStream *AudioStream::get() const noexcept
{
    return state_ && state_->wasDestroyed() ? nullptr : stream_;
}

AudioStream AudioStream::borrow(SDL_AudioStream *stream) noexcept
{
    AudioStream result;
    result.take(stream, false);
    return result;
}

AudioStream::~AudioStream()
{
    destroy();
}

AudioStream::AudioStream(AudioStream &&other) noexcept
    : stream_(std::exchange(other.stream_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_)), locks_(std::move(other.locks_))
{
    other.state_.reset();
    other.hold_.reset();
    other.locks_.reset();
}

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

void AudioStream::reset(SDL_AudioStream *stream) noexcept
{
    destroy();
    take(stream, true);
}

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

bool AudioStream::pauseDevice() noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_PauseAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

bool AudioStream::resumeDevice() noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_ResumeAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

bool AudioStream::isDevicePaused() const noexcept
{
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_AudioStreamDevicePaused(s) : SDL_InvalidParamError("stream");
}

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

std::vector<int> AudioStream::getInputChannelMap() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamInputChannelMap(get(), &count), count);
}

std::vector<int> AudioStream::getOutputChannelMap() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamOutputChannelMap(get(), &count), count);
}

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

bool AudioStream::setGetCallback(Callback callback) noexcept
{
    return setCallback(false, std::move(callback));
}

bool AudioStream::setPutCallback(Callback callback) noexcept
{
    return setCallback(true, std::move(callback));
}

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

SdlPtr<Uint8[]> AudioStream::loadWAV(IOStream &&src, SDL_AudioSpec &spec, Uint32 &length) noexcept
{
    IOStream stream(std::move(src));
    SdlPtr<Uint8[]> data = loadWAV(stream, spec, length);
    (void)stream.close();
    return data;
}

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
