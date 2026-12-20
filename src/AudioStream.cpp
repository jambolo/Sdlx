#include "AudioStream.h"

#include "Callbacks.h"
#include "Lifetime.h"
#include "StdStreamIO.h"
#include "Take.h"

#include <cstdint>
#include <limits>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace Sdlx {

namespace {

// SDL checks these only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
bool checkSpec(SDL_AudioSpec const *spec, bool source) {
    switch (spec->format) {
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
    if (spec->channels < 1 || spec->channels > 8) {
        return SDL_InvalidParamError(source ? "src_spec->channels" : "dst_spec->channels");
    }
    if (spec->freq <= 0) {
        return SDL_InvalidParamError(source ? "src_spec->freq" : "dst_spec->freq");
    }
    return true;
}

// The addresses of the two elements are the attach keys of the get and put callbacks.
char const g_callbackKeys[2] = {0, 0};

using Registration = detail::CallbackRegistration<void(SDL_AudioStream *, int, int)>;

} // namespace

bool AudioStream::setCallback(bool put, Callback callback) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    void const *key = put ? &g_callbackKeys[1] : &g_callbackKeys[0];
    if (!callback) {
        bool cleared = put ? SDL_SetAudioStreamPutCallback(s, nullptr, nullptr)
                           : SDL_SetAudioStreamGetCallback(s, nullptr, nullptr);
        if (!cleared) {
            return false;
        }
        std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetAudioStreamProperties(s));
        if (state) {
            (void)state->detach(key);
        }
        return true;
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(SDL_GetAudioStreamProperties(s));
    if (!state) {
        return false;
    }
    std::shared_ptr<Registration> registration;
    try {
        registration = std::make_shared<Registration>(
            [fn = std::move(callback)](SDL_AudioStream *stream, int additional, int total) {
                AudioStream borrowed;
                borrowed.stream_ = stream;
                fn(borrowed, additional, total);
            });
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    if (!*registration) {
        return false;
    }
    std::shared_ptr<void> previous = state->attach(key, registration);
    if (state->attached(key) != registration) {
        return SDL_OutOfMemory();
    }
    bool set = put ? SDL_SetAudioStreamPutCallback(s, Registration::trampoline, registration->userdata())
                   : SDL_SetAudioStreamGetCallback(s, Registration::trampoline, registration->userdata());
    if (!set) {
        if (previous) {
            (void)state->attach(key, previous);
        } else {
            (void)state->detach(key);
        }
        return false;
    }
    return true;
}

//! @details The Lock waits until no other thread holds the stream locked. It is recursive: a thread that already holds
//! a Lock on the stream gets another at once. See Lock for when it ends.
//!
//! If the AudioStream is empty or locking fails, the Lock tests false and locks nothing; call SDL_GetError for the
//! reason.
//!
//! @param stream The AudioStream whose stream to lock. It must be a named object, not a temporary.
AudioStream::Lock::Lock(AudioStream const &stream) noexcept {
    SDL_AudioStream *s = stream.get();
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return;
    }
    std::shared_ptr<LockState> state = stream.locks_;
    if (!state) {
        try {
            state = std::make_shared<LockState>();
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            return;
        }
    }
    state->stream = s;
    state->state = stream.state_;
    if (!SDL_LockAudioStream(s)) {
        return;
    }
    stream.locks_ = state;
    ++state->count;
    state_ = std::move(state);
}

//! @details A Lock that is in effect unlocks the stream once. A Lock that failed, that the owning AudioStream already
//! ended, or whose stream has been destroyed, does nothing.
AudioStream::Lock::~Lock() {
    if (state_ && state_->stream != nullptr) {
        --state_->count;
        if (!(state_->state && state_->state->wasDestroyed())) {
            SDL_UnlockAudioStream(state_->stream);
        }
    }
}

//! @details A Lock is not in effect if locking failed, or if the AudioStream that owns the stream has been destroyed,
//! which ends its Locks.
//!
//! @return true if the Lock locked the stream and has not been ended.
AudioStream::Lock::operator bool() const noexcept { return state_ && state_->stream != nullptr; }

//! @details The AudioStream destroys the stream when it is destroyed. If the audio subsystem is initialized, the
//! AudioStream also becomes empty when the stream is destroyed by other means (when the audio subsystem quits, for
//! example). With nullptr, which is the default, the AudioStream is empty.
//!
//! On failure (when memory runs out, for example), the stream is destroyed and the AudioStream is empty; call
//! SDL_GetError for the reason.
//!
//! @param stream The stream, or nullptr for an empty AudioStream
//! @warning Do not destroy the stream with SDL_DestroyAudioStream afterward, and do not give it to a second
//! AudioStream.
AudioStream::AudioStream(SDL_AudioStream *stream) noexcept { take(stream, true); }

//! @details Audio put into the stream must be in srcSpec's format, and audio taken out is in dstSpec's format. Either
//! spec may be nullptr to leave that side unset. Set it later with setFormat, or bind the stream to a device: the
//! device sets the side that faces it, and gives the other side its own format if that side is unset. Audio cannot be
//! put in or taken out while a side is unset.
//!
//! The stream needs no audio subsystem. If a spec is invalid or the stream cannot be created, the AudioStream is
//! empty; call SDL_GetError for the reason.
//!
//! @param srcSpec The format of the audio put in, or nullptr
//! @param dstSpec The format of the audio taken out, or nullptr
AudioStream::AudioStream(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept {
    if (srcSpec != nullptr && !checkSpec(srcSpec, true)) {
        return;
    }
    if (dstSpec != nullptr && !checkSpec(dstSpec, false)) {
        return;
    }
    take(SDL_CreateAudioStream(srcSpec, dstSpec), true);
}

void AudioStream::take(SDL_AudioStream *stream, bool owns) noexcept {
    stream_ = stream;
    owns_ = false;
    state_.reset();
    if (stream == nullptr) {
        return;
    }
    if (SDL_WasInit(SDL_INIT_AUDIO) != 0) {
        state_ = detail::getObjectState(SDL_GetAudioStreamProperties(stream));
        if (!state_) {
            if (owns) {
                SDL_DestroyAudioStream(stream);
            }
            stream_ = nullptr;
            return;
        }
    }
    owns_ = owns;
}

//! @details Use the pointer for SDL functions that AudioStream doesn't provide. It stays owned by the AudioStream.
//!
//! @return The stream, or nullptr if the AudioStream is empty.
//! @warning Do not call SDL_DestroyAudioStream on the pointer.
SDL_AudioStream *AudioStream::get() const noexcept { return state_ && state_->wasDestroyed() ? nullptr : stream_; }

//! @details Use it to call AudioStream functions on a stream that something else owns and will destroy. The result
//! never destroys the stream. If the audio subsystem is initialized, the result becomes empty when the stream is
//! destroyed (by its owning AudioStream, or when the audio subsystem quits).
//!
//! @param stream The stream, or nullptr for an empty AudioStream
//! @return The AudioStream that uses the stream, or an empty AudioStream on failure (when memory runs out, for
//!         example); call SDL_GetError for the reason.
//! @warning If the audio subsystem is not initialized, the result cannot tell when the stream is destroyed: the stream
//! must outlive it.
AudioStream AudioStream::borrow(SDL_AudioStream *stream) noexcept {
    AudioStream result;
    result.take(stream, false);
    return result;
}

//! @details If the AudioStream owns its stream, it ends its Locks, removes the get and put callbacks (waiting for one
//! that is running to return) and destroys the stream. A stream from openDevice closes its device when it is
//! destroyed. An empty AudioStream, or one from borrow, does nothing.
AudioStream::~AudioStream() { destroy(); }

//! @details The new AudioStream takes over the stream of other, with its Locks, and other is left empty.
//!
//! @param other The AudioStream to move from
AudioStream::AudioStream(AudioStream &&other) noexcept
    : stream_(std::exchange(other.stream_, nullptr)), owns_(std::exchange(other.owns_, false)),
      state_(std::move(other.state_)), hold_(std::move(other.hold_)), locks_(std::move(other.locks_)) {
    other.state_.reset();
    other.hold_.reset();
    other.locks_.reset();
}

//! @details The stream this AudioStream had is destroyed first if it owned it, as the destructor does. Then this
//! AudioStream takes over the stream of other, with its Locks, and other is left empty.
//!
//! @param other The AudioStream to move from
//! @return This AudioStream.
AudioStream &AudioStream::operator=(AudioStream &&other) noexcept {
    if (this != &other) {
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

//! @details The AudioStream is left empty, and the caller becomes responsible for destroying the stream with
//! SDL_DestroyAudioStream. The stream keeps its get and put callbacks. Locks made through this AudioStream stay in
//! effect until they are destroyed.
//!
//! An AudioStream from openDevice stops keeping the audio subsystem initialized. If nothing else keeps it initialized,
//! it quits at once, which destroys the released stream.
//!
//! @return The stream, or nullptr if the AudioStream was empty.
SDL_AudioStream *AudioStream::release() noexcept {
    SDL_AudioStream *s = get();
    owns_ = false;
    locks_.reset();
    state_.reset();
    stream_ = nullptr;
    hold_.reset();
    return s;
}

//! @details The stream this AudioStream had is destroyed first if it owned it, as the destructor does. Then the
//! AudioStream takes ownership of the new stream, as the constructor that takes a stream does; an AudioStream from
//! borrow becomes an owner. Resetting an AudioStream to the stream it already owns does nothing.
//!
//! @param stream The new stream, or nullptr to make the AudioStream empty
//! @warning Do not destroy the new stream with SDL_DestroyAudioStream afterward, and do not give it to a second
//! AudioStream.
void AudioStream::reset(SDL_AudioStream *stream) noexcept {
    // Destroying the stream first would leave this AudioStream adopting a freed pointer.
    if (stream != nullptr && owns_ && stream == get()) {
        return;
    }
    destroy();
    take(stream, true);
}

//! @details The two AudioStreams exchange their streams, with their ownership and their Locks.
//!
//! @param other The AudioStream to exchange with
void AudioStream::swap(AudioStream &other) noexcept {
    std::swap(stream_, other.stream_);
    std::swap(owns_, other.owns_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
    locks_.swap(other.locks_);
}

void AudioStream::destroy() noexcept {
    SDL_AudioStream *s = get();
    if (locks_) {
        if (owns_) {
            if (s != nullptr) {
                for (int i = 0; i < locks_->count; ++i) {
                    SDL_UnlockAudioStream(s);
                }
            }
            locks_->count = 0;
            locks_->stream = nullptr;
        }
        locks_.reset();
    }
    if (owns_ && s != nullptr) {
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

//! @details This is the simplest way to play or record sound. The device is opened for this stream alone, and the
//! stream converts between spec and the device's format: for a playback device, put audio into the stream; for a
//! recording device, take audio from it. The device starts paused, so call resumeDevice when the stream is ready:
//!
//! @code{.cpp}
//! SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
//! AudioStream stream = AudioStream::openDevice(AudioDevice::DEFAULT_PLAYBACK, &spec);
//! if (!stream)
//! {
//!     SDL_Log("Failed to open audio: %s", SDL_GetError());
//!     return;
//! }
//! stream.putData(samples, length);
//! stream.resumeDevice(); // the device starts paused
//! @endcode
//!
//! The stream stays bound to its device: it cannot be bound to another device, and AudioDevice::unbind leaves it bound.
//! Destroying the stream closes the device. The AudioStream keeps the audio subsystem initialized (initializing it if
//! needed) while it holds the stream.
//!
//! If the audio subsystem cannot be initialized, the device cannot be opened or the callback cannot be set, the result
//! is empty; call SDL_GetError for the reason.
//!
//! @param device The device ID, or AudioDevice::DEFAULT_PLAYBACK or AudioDevice::DEFAULT_RECORDING
//! @param spec The format of the application's side of the stream, or nullptr for the device's format
//! @param callback The get callback for a playback device or the put callback for a recording device (see
//!                     setGetCallback and setPutCallback), or empty for none
//! @return The stream, or an empty AudioStream on failure.
//! @warning Do not close the device yourself (with SDL_CloseAudioDevice, or by giving getDevice to an AudioDevice):
//! the stream would stay, unbound, and play or record nothing.
AudioStream AudioStream::openDevice(SDL_AudioDeviceID device, SDL_AudioSpec const *spec, Callback callback) noexcept {
    AudioStream result;
    detail::SubsystemHold hold(SDL_INIT_AUDIO);
    if (!hold) {
        return result;
    }
    result.take(SDL_OpenAudioDeviceStream(device, spec, nullptr, nullptr), true);
    if (result.stream_ == nullptr) {
        return result;
    }
    result.hold_ = std::move(hold);
    if (callback) {
        bool const playback = SDL_IsAudioDevicePlayback(result.getDevice());
        if (!result.setCallback(!playback, std::move(callback))) {
            result.reset();
        }
    }
    return result;
}

//! @details The stream is bound to a device by AudioDevice::bind or by openDevice.
//!
//! @return The ID of the logical device, or 0 if the stream is not bound or the AudioStream is empty; call
//!         SDL_GetError for the reason.
SDL_AudioDeviceID AudioStream::getDevice() const noexcept {
    SDL_AudioStream *s = get();
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return 0;
    }
    return SDL_GetAudioStreamDevice(s);
}

//! @details It pauses the whole device, so every stream bound to it stops playing or recording until the device is
//! resumed. The audio already in the streams stays there.
//!
//! @return true on success, false on failure (the stream is not bound, for example); call SDL_GetError for the reason.
bool AudioStream::pauseDevice() noexcept {
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_PauseAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

//! @details It resumes the whole device, so every stream bound to it plays or records again. A device from openDevice
//! starts paused and needs this call to start.
//!
//! @return true on success, false on failure (the stream is not bound, for example); call SDL_GetError for the reason.
bool AudioStream::resumeDevice() noexcept {
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_ResumeAudioStreamDevice(s) : SDL_InvalidParamError("stream");
}

//! @details A device from openDevice starts paused; one from AudioDevice::open does not.
//!
//! @return true if the device is paused; false if it is not, if the stream is not bound or if the AudioStream is
//!         empty.
bool AudioStream::isDevicePaused() const noexcept {
    SDL_AudioStream *s = get();
    return s != nullptr ? SDL_AudioStreamDevicePaused(s) : SDL_InvalidParamError("stream");
}

//! @details The properties belong to the stream and are destroyed with it; the returned Properties does not destroy
//! them. They are created by the first call if the stream has none yet. Set SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN
//! to false in them to keep the stream when the audio subsystem quits.
//!
//! @return The properties, or an empty Properties on failure (the AudioStream is empty, for example); call SDL_GetError
//!         for the reason.
Properties AudioStream::getProperties() const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return Properties();
    }
    return Properties::borrow(SDL_GetAudioStreamProperties(s));
}

//! @details The input format is that of the audio put into the stream, and the output format that of the audio taken
//! out. It fails if a requested side has no format set. If the AudioStream is empty, both outputs are zeroed.
//!
//! @param srcSpec Receives the input format, or nullptr
//! @param dstSpec Receives the output format, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::getFormat(SDL_AudioSpec *srcSpec, SDL_AudioSpec *dstSpec) const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        if (srcSpec != nullptr) {
            *srcSpec = SDL_AudioSpec{};
        }
        if (dstSpec != nullptr) {
            *dstSpec = SDL_AudioSpec{};
        }
        return SDL_InvalidParamError("stream");
    }
    return SDL_GetAudioStreamFormat(s, srcSpec, dstSpec);
}

//! @details A nullptr spec leaves that side unchanged. Audio already in the stream keeps the format it was put in with,
//! and is still converted correctly. Changing a side's channel count resets that side's channel map.
//!
//! If the stream is bound to a device, the side that faces the device is set by the device: a spec for that side is
//! ignored.
//!
//! @param srcSpec The new input format, or nullptr
//! @param dstSpec The new output format, or nullptr
//! @return true on success, false on failure (an invalid spec, for example); call SDL_GetError for the reason.
bool AudioStream::setFormat(SDL_AudioSpec const *srcSpec, SDL_AudioSpec const *dstSpec) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream and specs only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    if (srcSpec != nullptr && !checkSpec(srcSpec, true)) {
        return false;
    }
    if (dstSpec != nullptr && !checkSpec(dstSpec, false)) {
        return false;
    }
    return SDL_SetAudioStreamFormat(s, srcSpec, dstSpec);
}

//! @details The ratio is the playback speed: 1.0f, the default, plays at normal speed. See setFrequencyRatio.
//!
//! @return The ratio, or 0.0f if the AudioStream is empty.
float AudioStream::getFrequencyRatio() const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return 0.0f;
    }
    return SDL_GetAudioStreamFrequencyRatio(s);
}

//! @details The ratio speeds up or slows down the audio, and changes its pitch with it: 2.0f plays twice as fast, 0.5f
//! at half speed. It applies to the audio that is taken out from then on, including audio already in the stream.
//!
//! @param ratio The ratio, from 0.01f to 100.0f
//! @return true on success, false on failure (a ratio out of range, for example); call SDL_GetError for the reason.
bool AudioStream::setFrequencyRatio(float ratio) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamFrequencyRatio(s, ratio);
}

//! @details The gain is the stream's volume: 1.0f, the default, leaves the audio unchanged. See setGain.
//!
//! @return The gain, or -1.0f if the AudioStream is empty.
float AudioStream::getGain() const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return -1.0f;
    }
    return SDL_GetAudioStreamGain(s);
}

//! @details The output samples are multiplied by the gain: 1.0f leaves them unchanged, 0.0f makes silence and larger
//! values make the audio louder. It applies to the audio that is taken out from then on, including audio already in
//! the stream.
//!
//! @param gain The gain, 0.0f or more
//! @return true on success, false on failure (a negative gain, for example); call SDL_GetError for the reason.
bool AudioStream::setGain(float gain) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream and gain only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    if (gain < 0.0f) {
        return SDL_InvalidParamError("gain");
    }
    return SDL_SetAudioStreamGain(s, gain);
}

//! @details See setInputChannelMap.
//!
//! @return A copy of the map; empty if the channels are in their usual order (setting a map that keeps the order
//!         removes the map), or on failure.
std::vector<int> AudioStream::getInputChannelMap() const noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamInputChannelMap(get(), &count), count);
}

//! @details See setOutputChannelMap.
//!
//! @return A copy of the map; empty if the channels are in their usual order (setting a map that keeps the order
//!         removes the map), or on failure.
std::vector<int> AudioStream::getOutputChannelMap() const noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetAudioStreamOutputChannelMap(get(), &count), count);
}

//! @details The map reorders or silences the channels of the audio put into the stream from then on; it cannot change
//! their number. Audio already in the stream keeps the order it was put in with. The map is copied.
//!
//! @param chmap One source channel index per channel (-1 for silence), or nullptr to remove the map
//! @param count The number of entries, which must equal the channel count of the input format
//! @return true on success, false on failure (the AudioStream is empty, for example); call SDL_GetError for the reason.
bool AudioStream::setInputChannelMap(int const *chmap, int count) noexcept {
    SDL_AudioStream *s = get();
    // SDL 3.4.20 forms the stream's spec address before checking it, which is undefined for nullptr.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamInputChannelMap(s, chmap, count);
}

//! @details The map reorders or silences the channels of the audio taken out of the stream; it cannot change their
//! number. The map is copied.
//!
//! @param chmap One source channel index per channel (-1 for silence), or nullptr to remove the map
//! @param count The number of entries, which must equal the channel count of the output format
//! @return true on success, false on failure (the AudioStream is empty, for example); call SDL_GetError for the reason.
bool AudioStream::setOutputChannelMap(int const *chmap, int count) noexcept {
    SDL_AudioStream *s = get();
    // SDL 3.4.20 forms the stream's spec address before checking it, which is undefined for nullptr.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    return SDL_SetAudioStreamOutputChannelMap(s, chmap, count);
}

//! @details The audio must be in the stream's input format, with its channels interleaved. It is copied, so the buffer
//! can be reused or freed afterward. The length must be a whole number of sample frames. It fails if the stream's
//! input or output format is not set.
//!
//! @param buf The audio data
//! @param len The length of the data, in bytes; 0 does nothing
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::putData(void const *buf, int len) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    if (buf == nullptr) {
        return SDL_InvalidParamError("buf");
    }
    if (len < 0) {
        return SDL_InvalidParamError("len");
    }
    return SDL_PutAudioStreamData(s, buf, len);
}

//! @details The stream reads the audio from buf when it needs it, instead of copying it now, which saves a copy of
//! large or static data. As with putData, the audio must be in the stream's input format, with its channels
//! interleaved, and the length must be a whole number of sample frames.
//!
//! The bytes must stay valid and unchanged until the stream no longer needs them. That is when onComplete is called:
//! during a getData once all the audio has been taken out and flush has been called after it was put in, or when the
//! stream is cleared or destroyed, whichever comes first. onComplete is called once, on the thread that does this;
//! the stream is locked then, unless it is being destroyed. For a length of 0 it is called at once. If the call fails,
//! onComplete is destroyed without being called. Static data needs no completion:
//!
//! @code{.cpp}
//! static std::int16_t const s_click[] = {0, 16000, -16000, 0}; // static, so it outlives the stream
//! stream.putDataNoCopy(s_click, sizeof(s_click));
//! @endcode
//!
//! To hand over data that the stream should free when it is done, use the overload that takes a std::vector.
//!
//! @param buf The audio data
//! @param len The length of the data, in bytes
//! @param onComplete The function to call when the stream no longer needs the data, or empty for none
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning Without onComplete, keep the bytes valid until the stream is cleared or destroyed.
bool AudioStream::putDataNoCopy(void const *buf, int len, CompletionCallback onComplete) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    if (buf == nullptr) {
        return SDL_InvalidParamError("buf");
    }
    if (len < 0) {
        return SDL_InvalidParamError("len");
    }
    if (!onComplete) {
        return SDL_PutAudioStreamDataNoCopy(s, buf, len, nullptr, nullptr);
    }
    detail::OneShotCallback<void(void const *, int)> record(std::move(onComplete));
    if (!record) {
        return false;
    }
    if (!SDL_PutAudioStreamDataNoCopy(s, buf, len, decltype(record)::trampoline, record.userdata())) {
        return false;
    }
    (void)record.release();
    return true;
}

//! @details The stream takes the vector over and frees it when it no longer needs the audio, so the caller has nothing
//! to keep alive. The audio must be in the stream's input format, with its channels interleaved, and its size must be
//! a whole number of sample frames.
//!
//! @param data The audio data; an empty vector does nothing
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::putDataNoCopy(std::vector<std::uint8_t> data) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    // SDL takes an int length.
    if (data.size() > static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max())) {
        return SDL_InvalidParamError("len");
    }
    if (data.empty()) {
        return true;
    }
    try {
        auto owned = std::make_shared<std::vector<std::uint8_t>>(std::move(data));
        void const *bytes = owned->data();
        int const length = static_cast<int>(owned->size());
        return putDataNoCopy(bytes, length, [owned](void const *, int) {});
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
}

//! @details Each array holds the samples of one channel, in the stream's input format; the stream interleaves them as
//! it copies them, so the arrays can be reused or freed afterward. An array may be nullptr, which makes its channel
//! silent, and if there are fewer arrays than channels, the remaining channels are silent. A mono stream refuses a
//! missing channel (numChannels 0, or a nullptr first array). It fails if the stream's input or output format is not
//! set.
//!
//! @param channelBuffers The arrays, one per channel
//! @param numChannels The number of arrays, or -1 for the channel count of the stream
//! @param numSamples The number of samples in each array; 0 does nothing
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::putPlanarData(void const *const *channelBuffers, int numChannels, int numSamples) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    if (channelBuffers == nullptr) {
        return SDL_InvalidParamError("channel_buffers");
    }
    if (numSamples < 0) {
        return SDL_InvalidParamError("num_samples");
    }
    if (numSamples > 0) {
        // SDL 3.4.20 defect: a mono stream ignores numChannels and reads channelBuffers[0] without checking it.
        SDL_AudioSpec spec{};
        if (SDL_GetAudioStreamFormat(s, &spec, nullptr) && spec.channels == 1 &&
            (numChannels == 0 || channelBuffers[0] == nullptr)) {
            return SDL_InvalidParamError("channel_buffers");
        }
    }
    return SDL_PutAudioStreamPlanarData(s, channelBuffers, numChannels, numSamples);
}

//! @details The audio is converted to the stream's output format, with the gain and frequency ratio applied, and
//! removed from the stream. If a get callback is set, it is called first and can add audio. The call takes no more than
//! a whole number of sample frames: if len ends in a partial frame, that part of the buffer is not written. It returns
//! less than len when less audio is available, and fails if the stream's input or output format is not set.
//!
//! @param buf Receives the audio
//! @param len The size of the buffer, in bytes
//! @return The number of bytes written, or -1 on failure; call SDL_GetError for the reason.
int AudioStream::getData(void *buf, int len) noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return -1;
    }
    if (buf == nullptr) {
        SDL_InvalidParamError("buf");
        return -1;
    }
    if (len < 0) {
        SDL_InvalidParamError("len");
        return -1;
    }
    return SDL_GetAudioStreamData(s, buf, len);
}

//! @details It is the number of bytes, in the output format, that getData could return now without calling a get
//! callback. When the stream changes the sample rate, it holds back a little input until more audio arrives or flush
//! is called. The amount is 0 if the stream's input or output format is not set.
//!
//! @return The number of bytes, or -1 on failure; call SDL_GetError for the reason.
int AudioStream::getAvailable() const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return -1;
    }
    return SDL_GetAudioStreamAvailable(s);
}

//! @details It is the number of bytes put into the stream and not yet taken out, in the formats they were put in with.
//! Use it to keep enough audio queued for a device, without queuing too much.
//!
//! @return The number of bytes, or -1 on failure; call SDL_GetError for the reason.
int AudioStream::getQueued() const noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        SDL_InvalidParamError("stream");
        return -1;
    }
    return SDL_GetAudioStreamQueued(s);
}

//! @details Call it when no more audio will follow for now. When the stream changes the sample rate, it holds back a
//! little input to convert the audio that follows; flush makes all of it available to getData. Audio can still be put
//! into the stream afterward.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::flush() noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    return SDL_FlushAudioStream(s);
}

//! @details The audio that was put in and not yet taken out is dropped, including audio held back for conversion. Data
//! given to putDataNoCopy is released, and its completions are called.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::clear() noexcept {
    SDL_AudioStream *s = get();
    // SDL checks the stream only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (s == nullptr) {
        return SDL_InvalidParamError("stream");
    }
    return SDL_ClearAudioStream(s);
}

//! @details The callback is called at the start of each getData, before audio is taken out, so that it can supply
//! audio on demand: what it puts into the stream is returned by that same getData. additionalAmount is the number of
//! bytes, in the input format, that the stream lacks to fill the request, and totalAmount the number of bytes the whole
//! request needs; the callback may put more or less.
//!
//! The callback runs on the thread that calls getData. For a stream bound to a playback device, that is the device's
//! audio thread, so share data with the rest of the program under a Lock or through atomics:
//!
//! @code{.cpp}
//! stream.setGetCallback([&synth](AudioStream &s, int additionalAmount, int) {
//!     std::vector<std::uint8_t> buffer(static_cast<std::size_t>(additionalAmount));
//!     synth.render(buffer.data(), additionalAmount); // runs on the audio thread
//!     s.putData(buffer.data(), additionalAmount);
//! });
//! @endcode
//!
//! The stream is locked while the callback runs. The callback receives the stream as an AudioStream that does not own
//! it; it may put audio into the stream and take audio from it, but must not destroy it. Setting a callback replaces
//! the previous one, and an empty Callback removes it. The callback stays with the stream when the AudioStream is
//! moved or released; destroying the AudioStream that owns the stream removes it, waiting for a call that is running.
//!
//! @param callback The callback, or an empty Callback to remove it
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @note A callback set before SDL_Quit is not called after it, and a stream that had properties before SDL_Quit (see
//! getProperties) cannot be given new callbacks after it.
//! @note A callback that throws an exception terminates the program.
bool AudioStream::setGetCallback(Callback callback) noexcept { return setCallback(false, std::move(callback)); }

//! @details The callback is called after each successful put (putData, putPlanarData or putDataNoCopy), so that it can
//! consume the audio as it arrives. additionalAmount and totalAmount are both the number of bytes, in the output
//! format, by which the audio available to getData grew.
//!
//! The callback runs on the thread that puts the audio. For a stream bound to a recording device, that is the device's
//! audio thread, so share data with the rest of the program under a Lock or through atomics:
//!
//! @code{.cpp}
//! stream.setPutCallback([&recorder](AudioStream &s, int additionalAmount, int) {
//!     std::vector<std::uint8_t> buffer(static_cast<std::size_t>(additionalAmount));
//!     int const got = s.getData(buffer.data(), additionalAmount); // runs on the audio thread
//!     recorder.write(buffer.data(), got);
//! });
//! @endcode
//!
//! The stream is locked while the callback runs. The callback receives the stream as an AudioStream that does not own
//! it; it may put audio into the stream and take audio from it, but must not destroy it. Setting a callback replaces
//! the previous one, and an empty Callback removes it. The callback stays with the stream when the AudioStream is
//! moved or released; destroying the AudioStream that owns the stream removes it, waiting for a call that is running.
//!
//! @param callback The callback, or an empty Callback to remove it
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @note A callback set before SDL_Quit is not called after it, and a stream that had properties before SDL_Quit (see
//! getProperties) cannot be given new callbacks after it.
//! @note A callback that throws an exception terminates the program.
bool AudioStream::setPutCallback(Callback callback) noexcept { return setCallback(true, std::move(callback)); }

//! @details The whole file is read into memory. spec receives the format of the audio, ready to give to an
//! AudioStream as its input format. On failure, spec and length are zeroed.
//!
//! @param path The path of the file
//! @param spec Receives the format of the audio
//! @param length Receives the length of the audio, in bytes
//! @return The audio, or an empty SdlPtr on failure; call SDL_GetError for the reason.
SdlPtr<std::uint8_t[]> AudioStream::loadWAV(char const *path, SDL_AudioSpec &spec, std::uint32_t &length) noexcept {
    spec = SDL_AudioSpec{};
    length = 0;
    // SDL checks the path only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (path == nullptr || *path == '\0') {
        SDL_InvalidParamError("file");
        return nullptr;
    }
    std::uint8_t *buffer = nullptr;
    SDL_LoadWAV(path, &spec, &buffer, &length);
    return SdlPtr<std::uint8_t[]>(buffer);
}

//! @details The WAV data is read from the stream's current position. The stream is left open, at the position after
//! what was read. spec receives the format of the audio, ready to give to an AudioStream as its input format. On
//! failure, spec and length are zeroed.
//!
//! @param src The stream, which must be seekable
//! @param spec Receives the format of the audio
//! @param length Receives the length of the audio, in bytes
//! @return The audio, or an empty SdlPtr on failure; call SDL_GetError for the reason.
SdlPtr<std::uint8_t[]> AudioStream::loadWAV(std::istream &src, SDL_AudioSpec &spec, std::uint32_t &length) noexcept {
    spec = SDL_AudioSpec{};
    length = 0;
    detail::IOHandle io = detail::openInput(src);
    if (!io) {
        return nullptr;
    }
    std::uint8_t *buffer = nullptr;
    SDL_LoadWAV_IO(io.get(), false, &spec, &buffer, &length);
    return SdlPtr<std::uint8_t[]>(buffer);
}

//! @details src, scaled by volume, is added to dst, and sums beyond the format's range are clipped. Mixing more than
//! two sources this way can distort the result, because of the clipping. It refuses null pointers when len is above
//! 0.
//!
//! @param dst The buffer to mix into
//! @param src The audio to add
//! @param format The sample format of both buffers
//! @param len The length of each buffer, in bytes
//! @param volume The multiplier of src, from 0.0f to 1.0f; 0.0f changes nothing
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool AudioStream::mix(std::uint8_t *dst, std::uint8_t const *src, AudioStream::Format format, std::uint32_t len,
                      float volume) noexcept {
    // SDL 3.4.20's SDL_MixAudio checks no pointer.
    if (dst == nullptr && len > 0) {
        return SDL_InvalidParamError("dst");
    }
    if (src == nullptr && len > 0) {
        return SDL_InvalidParamError("src");
    }
    return SDL_MixAudio(dst, src, static_cast<SDL_AudioFormat>(format), len, volume);
}

//! @details It converts a whole buffer in one call. For audio that arrives in pieces, use an AudioStream instead.
//!
//! @param srcSpec The format of the input
//! @param srcData The input
//! @param srcLen The length of the input, in bytes
//! @param dstSpec The format of the output
//! @param dstLen Receives the length of the output, in bytes; 0 on failure
//! @return The converted audio, or an empty SdlPtr on failure; call SDL_GetError for the reason.
SdlPtr<std::uint8_t[]> AudioStream::convertSamples(SDL_AudioSpec const &srcSpec, std::uint8_t const *srcData,
                                                   int srcLen, SDL_AudioSpec const &dstSpec, int &dstLen) noexcept {
    dstLen = 0;
    // SDL checks the arguments only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out.
    if (srcData == nullptr) {
        SDL_InvalidParamError("src_data");
        return nullptr;
    }
    if (srcLen < 0) {
        SDL_InvalidParamError("src_len");
        return nullptr;
    }
    if (!checkSpec(&srcSpec, true) || !checkSpec(&dstSpec, false)) {
        return nullptr;
    }
    std::uint8_t *dst = nullptr;
    int len = 0;
    if (!SDL_ConvertAudioSamples(&srcSpec, srcData, srcLen, &dstSpec, &dst, &len)) {
        return nullptr;
    }
    dstLen = len;
    return SdlPtr<std::uint8_t[]>(dst);
}

} // namespace Sdlx
