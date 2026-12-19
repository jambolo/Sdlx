// Tests AudioStream; runs headless with no subsystem initialized.

#include <Sdlx/AudioStream.h>
#include <Sdlx/Properties.h>

#include "Lifetime.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::AudioStream>);
static_assert(!std::is_copy_assignable_v<Sdlx::AudioStream>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::AudioStream>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::AudioStream>);
static_assert(!std::is_convertible_v<Sdlx::AudioStream, bool>);
static_assert(!std::is_copy_constructible_v<Sdlx::AudioStream::Lock>);
static_assert(!std::is_move_constructible_v<Sdlx::AudioStream::Lock>);
static_assert(std::is_constructible_v<Sdlx::AudioStream::Lock, Sdlx::AudioStream &>);
static_assert(!std::is_constructible_v<Sdlx::AudioStream::Lock, Sdlx::AudioStream &&>);

namespace {

constexpr SDL_AudioSpec MONO_S16{SDL_AUDIO_S16LE, 1, 8000};
constexpr SDL_AudioSpec MONO_F32{SDL_AUDIO_F32LE, 1, 8000};
constexpr SDL_AudioSpec STEREO_S16{SDL_AUDIO_S16LE, 2, 8000};
constexpr SDL_AudioSpec MONO_S16_16K{SDL_AUDIO_S16LE, 1, 16000};

bool sameSpec(SDL_AudioSpec const &a, SDL_AudioSpec const &b) {
    return a.format == b.format && a.channels == b.channels && a.freq == b.freq;
}

std::string error() { return SDL_GetError(); }

} // namespace

TEST(AudioStreamTest, DefaultIsEmpty) {
    Sdlx::AudioStream s;
    EXPECT_FALSE(s);
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(s.owns());
    EXPECT_EQ(s.release(), nullptr);
    EXPECT_FALSE(Sdlx::AudioStream::borrow(nullptr));
}

TEST(AudioStreamTest, EmptyStreamFails) {
    Sdlx::AudioStream s;
    std::int16_t buf[2] = {0, 0};
    void const *bufs[1] = {buf};
    char const *expected = "Parameter 'stream' is invalid";

    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putData(buf, 2));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putPlanarData(bufs, 1, 1));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getData(buf, 2), -1);
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getAvailable(), -1);
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getQueued(), -1);
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.flush());
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.clear());
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FLOAT_EQ(s.getGain(), -1.0f);
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setGain(1.0f));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FLOAT_EQ(s.getFrequencyRatio(), 0.0f);
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFrequencyRatio(1.0f));
    EXPECT_EQ(error(), expected);

    SDL_AudioSpec a = MONO_S16;
    SDL_AudioSpec b = MONO_S16;
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.getFormat(&a, &b));
    EXPECT_EQ(error(), expected);
    EXPECT_EQ(a.format, SDL_AUDIO_UNKNOWN);
    EXPECT_EQ(a.channels, 0);
    EXPECT_EQ(a.freq, 0);
    EXPECT_EQ(b.format, SDL_AUDIO_UNKNOWN);
    EXPECT_EQ(b.channels, 0);
    EXPECT_EQ(b.freq, 0);

    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFormat(&MONO_S16, &MONO_S16));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setInputChannelMap(nullptr, 1));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setOutputChannelMap(nullptr, 1));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getProperties().get(), 0u);
    EXPECT_EQ(error(), expected);

    EXPECT_TRUE(s.getInputChannelMap().empty());
    EXPECT_TRUE(s.getOutputChannelMap().empty());
}

TEST(AudioStreamTest, CreatesWithoutAudio) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    Sdlx::AudioStream s(&MONO_S16, &MONO_F32);
    EXPECT_TRUE(s);
    EXPECT_TRUE(s.owns());
    SDL_AudioSpec src{};
    SDL_AudioSpec dst{};
    EXPECT_TRUE(s.getFormat(&src, &dst));
    EXPECT_TRUE(sameSpec(src, MONO_S16));
    EXPECT_TRUE(sameSpec(dst, MONO_F32));
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
}

TEST(AudioStreamTest, InvalidSpecFails) {
    SDL_AudioSpec const badFormat{SDL_AUDIO_UNKNOWN, 1, 8000};
    SDL_AudioSpec const zeroChannels{SDL_AUDIO_S16LE, 0, 8000};
    SDL_AudioSpec const nineChannels{SDL_AUDIO_S16LE, 9, 8000};
    SDL_AudioSpec const zeroFreq{SDL_AUDIO_S16LE, 1, 0};

    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&badFormat, &MONO_S16);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'src_spec->format' is invalid");
    }
    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&zeroChannels, &MONO_S16);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'src_spec->channels' is invalid");
    }
    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&nineChannels, &MONO_S16);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'src_spec->channels' is invalid");
    }
    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&zeroFreq, &MONO_S16);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'src_spec->freq' is invalid");
    }
    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&MONO_S16, &badFormat);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'dst_spec->format' is invalid");
    }
    {
        SDL_SetError("unchanged");
        Sdlx::AudioStream s(&badFormat, &badFormat);
        EXPECT_FALSE(s);
        EXPECT_EQ(error(), "Parameter 'src_spec->format' is invalid");
    }
}

TEST(AudioStreamTest, CreatesWithoutFormats) {
    Sdlx::AudioStream s(nullptr, nullptr);
    ASSERT_TRUE(s);
    std::int16_t samples[4] = {1, 2, 3, 4};
    SDL_AudioSpec src{};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.getFormat(&src, nullptr));
    EXPECT_EQ(error(), "Stream has no source format");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putData(samples, 8));
    EXPECT_EQ(error(), "Stream has no source format");
    EXPECT_EQ(s.getAvailable(), 0);
    EXPECT_TRUE(s.setFormat(&MONO_S16, &MONO_S16));
    EXPECT_TRUE(s.putData(samples, 8));
    EXPECT_EQ(s.getAvailable(), 8);
}

TEST(AudioStreamTest, PutAndGetConvert) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_F32);
    ASSERT_TRUE(s);
    std::int16_t in[4] = {0, 16384, -16384, 32767};
    EXPECT_TRUE(s.putData(in, 8));
    EXPECT_EQ(s.getQueued(), 8);
    EXPECT_EQ(s.getAvailable(), 16);
    float out[4] = {};
    EXPECT_EQ(s.getData(out, 16), 16);
    EXPECT_FLOAT_EQ(out[0], 0.0f);
    EXPECT_FLOAT_EQ(out[1], 0.5f);
    EXPECT_FLOAT_EQ(out[2], -0.5f);
    EXPECT_FLOAT_EQ(out[3], 32767.0f / 32768.0f);
    EXPECT_EQ(s.getAvailable(), 0);
    EXPECT_EQ(s.getQueued(), 0);
}

TEST(AudioStreamTest, GetDataChopsPartialFrames) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    std::int16_t in[4] = {1, 2, 3, 4};
    EXPECT_TRUE(s.putData(in, 8));
    std::int16_t buf[4] = {};
    EXPECT_EQ(s.getData(buf, 7), 4);
    EXPECT_EQ(s.getData(buf, 3), 0);
    EXPECT_EQ(s.getData(buf, 0), 0);
    EXPECT_EQ(s.getAvailable(), 4);
}

TEST(AudioStreamTest, PutRefusesPartialFrames) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    std::int16_t buf[2] = {1, 2};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putData(buf, 2));
    EXPECT_EQ(error(), "Can't add partial sample frames");
    EXPECT_EQ(s.getQueued(), 0);
}

TEST(AudioStreamTest, BadBuffersFail) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t buf[2] = {1, 2};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putData(nullptr, 2));
    EXPECT_EQ(error(), "Parameter 'buf' is invalid");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putData(buf, -1));
    EXPECT_EQ(error(), "Parameter 'len' is invalid");
    EXPECT_TRUE(s.putData(buf, 0));
    EXPECT_EQ(s.getQueued(), 0);
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getData(nullptr, 2), -1);
    EXPECT_EQ(error(), "Parameter 'buf' is invalid");
    SDL_SetError("unchanged");
    EXPECT_EQ(s.getData(buf, -1), -1);
    EXPECT_EQ(error(), "Parameter 'len' is invalid");
}

TEST(AudioStreamTest, ClearEmptiesTheStream) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t buf[4] = {1, 2, 3, 4};
    EXPECT_TRUE(s.putData(buf, 8));
    EXPECT_TRUE(s.clear());
    EXPECT_EQ(s.getQueued(), 0);
    EXPECT_EQ(s.getAvailable(), 0);
}

TEST(AudioStreamTest, GainScalesOutput) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_F32);
    ASSERT_TRUE(s);
    EXPECT_FLOAT_EQ(s.getGain(), 1.0f);
    EXPECT_TRUE(s.setGain(0.5f));
    EXPECT_FLOAT_EQ(s.getGain(), 0.5f);
    std::int16_t in[1] = {16384};
    EXPECT_TRUE(s.putData(in, 2));
    float f = 0.0f;
    EXPECT_EQ(s.getData(&f, 4), 4);
    EXPECT_FLOAT_EQ(f, 0.25f);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setGain(-1.0f));
    EXPECT_EQ(error(), "Parameter 'gain' is invalid");
    EXPECT_FLOAT_EQ(s.getGain(), 0.5f);
}

TEST(AudioStreamTest, FrequencyRatio) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    EXPECT_FLOAT_EQ(s.getFrequencyRatio(), 1.0f);
    EXPECT_TRUE(s.setFrequencyRatio(2.0f));
    EXPECT_FLOAT_EQ(s.getFrequencyRatio(), 2.0f);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFrequencyRatio(0.001f));
    EXPECT_EQ(error(), "Frequency ratio is too low");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFrequencyRatio(1000.0f));
    EXPECT_EQ(error(), "Frequency ratio is too high");
    EXPECT_FLOAT_EQ(s.getFrequencyRatio(), 2.0f);
}

TEST(AudioStreamTest, SetFormatChangesOneSide) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.setFormat(nullptr, &MONO_F32));
    SDL_AudioSpec src{};
    SDL_AudioSpec dst{};
    EXPECT_TRUE(s.getFormat(&src, &dst));
    EXPECT_TRUE(sameSpec(src, MONO_S16));
    EXPECT_TRUE(sameSpec(dst, MONO_F32));

    SDL_AudioSpec bad{SDL_AUDIO_UNKNOWN, 1, 8000};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFormat(&bad, nullptr));
    EXPECT_EQ(error(), "Parameter 'src_spec->format' is invalid");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setFormat(nullptr, &bad));
    EXPECT_EQ(error(), "Parameter 'dst_spec->format' is invalid");
    EXPECT_TRUE(s.getFormat(&src, &dst));
    EXPECT_TRUE(sameSpec(src, MONO_S16));
    EXPECT_TRUE(sameSpec(dst, MONO_F32));
}

TEST(AudioStreamTest, PutPlanarInterleaves) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    std::int16_t left[2] = {1, 2}, right[2] = {3, 4};
    void const *both[2] = {left, right};
    std::int16_t out[4] = {};

    EXPECT_TRUE(s.putPlanarData(both, 2, 2));
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 3);
    EXPECT_EQ(out[2], 2);
    EXPECT_EQ(out[3], 4);

    EXPECT_TRUE(s.putPlanarData(both, 1, 2));
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 0);
    EXPECT_EQ(out[2], 2);
    EXPECT_EQ(out[3], 0);

    void const *noRight[2] = {left, nullptr};
    EXPECT_TRUE(s.putPlanarData(noRight, 2, 2));
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 0);
    EXPECT_EQ(out[2], 2);
    EXPECT_EQ(out[3], 0);

    EXPECT_TRUE(s.putPlanarData(both, -1, 2));
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 3);
    EXPECT_EQ(out[2], 2);
    EXPECT_EQ(out[3], 4);

    EXPECT_TRUE(s.putPlanarData(both, 2, 0));
    EXPECT_EQ(s.getQueued(), 0);
}

TEST(AudioStreamTest, PutPlanarMonoNeedsItsChannel) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t left[2] = {1, 2};
    void const *one[1] = {left};
    std::int16_t out[2] = {};
    EXPECT_TRUE(s.putPlanarData(one, 1, 2));
    EXPECT_EQ(s.getData(out, 4), 4);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 2);

    char const *expected = "Parameter 'channel_buffers' is invalid";
    void const *none[1] = {nullptr};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putPlanarData(none, 1, 2));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putPlanarData(one, 0, 2));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putPlanarData(nullptr, 1, 2));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putPlanarData(one, 1, -1));
    EXPECT_EQ(error(), "Parameter 'num_samples' is invalid");
    EXPECT_TRUE(s.putPlanarData(none, 0, 0));
    EXPECT_EQ(s.getQueued(), 0);
}

TEST(AudioStreamTest, MoveTransfersOwnership) {
    Sdlx::AudioStream a(&MONO_S16, &MONO_S16);
    SDL_AudioStream *raw = a.get();
    ASSERT_NE(raw, nullptr);
    Sdlx::AudioStream b(std::move(a));
    EXPECT_EQ(b.get(), raw);
    EXPECT_TRUE(b.owns());
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)

    Sdlx::AudioStream c(&MONO_S16, &MONO_F32);
    c = std::move(b);
    EXPECT_EQ(c.get(), raw);
    EXPECT_FALSE(b); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    std::int16_t buf[1] = {1};
    EXPECT_TRUE(c.putData(buf, 2));

    Sdlx::AudioStream &alias = c;
    c = std::move(alias);
    EXPECT_EQ(c.get(), raw);
}

TEST(AudioStreamTest, ReleaseAndReset) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    SDL_AudioStream *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    std::int16_t buf[1] = {1};
    EXPECT_TRUE(SDL_PutAudioStreamData(raw, buf, 2));
    SDL_DestroyAudioStream(raw);

    s.reset(SDL_CreateAudioStream(&MONO_S16, &MONO_F32));
    EXPECT_TRUE(s);
    EXPECT_TRUE(s.owns());
    s.reset();
    EXPECT_FALSE(s);
}

TEST(AudioStreamTest, ResetToOwnStreamKeepsIt) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t sample = 1234;
    ASSERT_TRUE(s.putData(&sample, 2));
    SDL_AudioStream *raw = s.get();

    s.reset(raw);
    EXPECT_EQ(s.get(), raw);
    EXPECT_TRUE(s.owns());
    EXPECT_EQ(s.getAvailable(), 2);
    std::int16_t out = 0;
    EXPECT_EQ(s.getData(&out, 2), 2);
    EXPECT_EQ(out, sample);
}

TEST(AudioStreamTest, BorrowNeverDestroys) {
    Sdlx::AudioStream o(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(o);
    Sdlx::AudioStream b = Sdlx::AudioStream::borrow(o.get());
    EXPECT_EQ(b.get(), o.get());
    EXPECT_FALSE(b.owns());
    std::int16_t buf[1] = {1};
    EXPECT_TRUE(b.putData(buf, 2));
    b.reset();
    EXPECT_FALSE(b);
    EXPECT_EQ(o.getQueued(), 2);
}

TEST(AudioStreamTest, SwapExchanges) {
    Sdlx::AudioStream a(&MONO_S16, &MONO_S16);
    Sdlx::AudioStream b(&MONO_S16, &MONO_F32);
    SDL_AudioStream *rawA = a.get();
    SDL_AudioStream *rawB = b.get();
    ASSERT_NE(rawA, nullptr);
    ASSERT_NE(rawB, nullptr);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), rawB);
    EXPECT_EQ(b.get(), rawA);
    a.swap(b);
    EXPECT_EQ(a.get(), rawA);
    EXPECT_EQ(b.get(), rawB);
}

TEST(AudioStreamTest, PropertiesAreBorrowed) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    Sdlx::Properties p = s.getProperties();
    EXPECT_NE(p.get(), 0u);
    EXPECT_FALSE(p.owns());
    EXPECT_TRUE(p.setNumber("Sdlx.test", 7));
    EXPECT_EQ(s.getProperties().getNumber("Sdlx.test", 0), 7);
}

TEST(AudioStreamTest, FlushReleasesTheResamplerPadding) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16_16K);
    ASSERT_TRUE(s);
    std::vector<std::int16_t> zeros(1000);
    EXPECT_TRUE(s.putData(zeros.data(), 2000));
    int before = s.getAvailable();
    EXPECT_TRUE(s.flush());
    int after = s.getAvailable();
    EXPECT_LT(before, after);
    EXPECT_GT(after, 0);
}

TEST(AudioStreamTest, InputChannelMapReorders) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.getInputChannelMap().empty());
    int swap[2] = {1, 0};
    EXPECT_TRUE(s.setInputChannelMap(swap, 2));
    EXPECT_EQ(s.getInputChannelMap(), (std::vector<int>{1, 0}));
    std::int16_t in[2] = {100, 200};
    EXPECT_TRUE(s.putData(in, 4));
    std::int16_t out[2] = {0, 0};
    EXPECT_EQ(s.getData(out, 4), 4);
    EXPECT_EQ(out[0], 200);
    EXPECT_EQ(out[1], 100);
    EXPECT_TRUE(s.setInputChannelMap(nullptr, 2));
    EXPECT_TRUE(s.getInputChannelMap().empty());
}

TEST(AudioStreamTest, OutputChannelMapReorders) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    int swap[2] = {1, 0};
    EXPECT_TRUE(s.setOutputChannelMap(swap, 2));
    EXPECT_EQ(s.getOutputChannelMap(), (std::vector<int>{1, 0}));
    std::int16_t in[2] = {100, 200};
    EXPECT_TRUE(s.putData(in, 4));
    std::int16_t out[2] = {0, 0};
    EXPECT_EQ(s.getData(out, 4), 4);
    EXPECT_EQ(out[0], 200);
    EXPECT_EQ(out[1], 100);
    EXPECT_TRUE(s.setInputChannelMap(swap, 2));
    EXPECT_TRUE(s.putData(in, 4));
    std::int16_t out2[2] = {0, 0};
    EXPECT_EQ(s.getData(out2, 4), 4);
    EXPECT_EQ(out2[0], 100);
    EXPECT_EQ(out2[1], 200);
}

TEST(AudioStreamTest, ChannelMapErrors) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    int one[1] = {0};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setInputChannelMap(one, 1));
    EXPECT_EQ(error(), "Wrong number of channels");
    int bogus[2] = {2, 0};
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setInputChannelMap(bogus, 2));
    EXPECT_EQ(error(), "Invalid channel mapping");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setOutputChannelMap(bogus, 2));
    EXPECT_EQ(error(), "Invalid channel mapping");
    int identity[2] = {0, 1};
    EXPECT_TRUE(s.setInputChannelMap(identity, 2));
    EXPECT_TRUE(s.getInputChannelMap().empty());
}

TEST(AudioStreamLifetime, StreamSurvivesQuit) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_F32);
    ASSERT_TRUE(s);
    (void)s.getProperties();
    std::int16_t sample = 16384;
    EXPECT_TRUE(s.putData(&sample, 2));
    SDL_Quit();
    EXPECT_TRUE(s);
    EXPECT_EQ(s.getAvailable(), 4);
    float f = 0.0f;
    EXPECT_EQ(s.getData(&f, 4), 4);
    EXPECT_FLOAT_EQ(f, 0.5f);
    EXPECT_TRUE(s.putData(&sample, 2));
    s.reset();
    EXPECT_FALSE(s);
}

TEST(AudioStreamCallbackTest, PutCallbackSeesNewData) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_F32);
    ASSERT_TRUE(s);
    std::vector<std::pair<int, int>> calls;
    SDL_AudioStream *seen = nullptr;
    bool owned = true;
    EXPECT_TRUE(s.setPutCallback([&](Sdlx::AudioStream &stream, int additional, int total) {
        calls.emplace_back(additional, total);
        seen = stream.get();
        owned = stream.owns();
    }));
    std::int16_t buf[4] = {1, 2, 3, 4};
    EXPECT_TRUE(s.putData(buf, 8));
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0].first, 16);
    EXPECT_EQ(calls[0].second, 16);
    EXPECT_EQ(seen, s.get());
    EXPECT_FALSE(owned);
}

TEST(AudioStreamCallbackTest, GetCallbackCanSupplyData) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::vector<std::pair<int, int>> calls;
    std::int16_t pattern[4] = {1, 2, 3, 4};
    EXPECT_TRUE(s.setGetCallback([&](Sdlx::AudioStream &stream, int additional, int total) {
        calls.emplace_back(additional, total);
        stream.putData(pattern, 8);
    }));
    std::int16_t out[4] = {0, 0, 0, 0};
    EXPECT_EQ(s.getData(out, 8), 8);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0].first, 8);
    EXPECT_EQ(calls[0].second, 8);
    EXPECT_EQ(std::memcmp(out, pattern, 8), 0);
}

TEST(AudioStreamCallbackTest, ClearingStopsCallsAndReleasesTheCallable) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> watch = token;
    int count = 0;
    EXPECT_TRUE(s.setPutCallback([token, &count](Sdlx::AudioStream &, int, int) { ++count; }));
    token.reset();
    std::int16_t buf[1] = {0};
    EXPECT_TRUE(s.putData(buf, 2));
    EXPECT_EQ(count, 1);
    EXPECT_TRUE(s.setPutCallback({}));
    EXPECT_TRUE(watch.expired());
    EXPECT_TRUE(s.putData(buf, 2));
    EXPECT_EQ(count, 1);
}

TEST(AudioStreamCallbackTest, ReplacingReleasesThePreviousCallable) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    auto token1 = std::make_shared<int>(0);
    std::weak_ptr<int> watch1 = token1;
    int first = 0;
    int second = 0;
    EXPECT_TRUE(s.setPutCallback([token1, &first](Sdlx::AudioStream &, int, int) { ++first; }));
    token1.reset();
    EXPECT_TRUE(s.setPutCallback([&second](Sdlx::AudioStream &, int, int) { ++second; }));
    EXPECT_TRUE(watch1.expired());
    std::int16_t buf[1] = {0};
    EXPECT_TRUE(s.putData(buf, 2));
    EXPECT_EQ(first, 0);
    EXPECT_EQ(second, 1);
}

TEST(AudioStreamCallbackTest, EmptyStreamFails) {
    Sdlx::AudioStream s;
    Sdlx::AudioStream::Callback fn = [](Sdlx::AudioStream &, int, int) {};
    char const *expected = "Parameter 'stream' is invalid";

    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setGetCallback(fn));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setPutCallback(fn));
    EXPECT_EQ(error(), expected);
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.setPutCallback({}));
    EXPECT_EQ(error(), expected);
}

TEST(AudioStreamCallbackTest, CallbackSurvivesMoveAndRelease) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> watch = token;
    int count = 0;
    EXPECT_TRUE(s.setPutCallback([token, &count](Sdlx::AudioStream &, int, int) { ++count; }));
    token.reset();
    std::int16_t buf[1] = {0};
    Sdlx::AudioStream t(std::move(s));
    EXPECT_TRUE(t.putData(buf, 2));
    EXPECT_EQ(count, 1);
    SDL_AudioStream *raw = t.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_TRUE(SDL_PutAudioStreamData(raw, buf, 2));
    EXPECT_EQ(count, 2);
    SDL_DestroyAudioStream(raw);
    Sdlx::detail::runDeferredReleases();
    EXPECT_TRUE(watch.expired());
}

TEST(AudioStreamCallbackTest, RunsOnThePuttingThread) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::thread::id callbackId;
    EXPECT_TRUE(s.setPutCallback([&](Sdlx::AudioStream &, int, int) { callbackId = std::this_thread::get_id(); }));
    std::thread::id workerId;
    bool put = false;
    std::thread worker([&] {
        std::int16_t buf[1] = {0};
        workerId = std::this_thread::get_id();
        put = s.putData(buf, 2);
    });
    worker.join();
    EXPECT_TRUE(put);
    EXPECT_EQ(callbackId, workerId);
    EXPECT_NE(callbackId, std::this_thread::get_id());
}

TEST(AudioStreamLockTest, BlocksOtherThreads) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t buf[1] = {0};
    std::atomic<bool> done{false};
    bool put = false;
    std::thread worker;
    {
        Sdlx::AudioStream::Lock lock(s);
        EXPECT_TRUE(lock);
        worker = std::thread([&] {
            put = s.putData(buf, 2);
            done = true;
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        EXPECT_FALSE(done.load());
    }
    worker.join();
    EXPECT_TRUE(done.load());
    EXPECT_TRUE(put);
    EXPECT_EQ(s.getQueued(), 2);
}

TEST(AudioStreamLockTest, IsRecursive) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t buf[1] = {0};
    auto a = s.lock();
    auto b = s.lock();
    EXPECT_TRUE(a);
    EXPECT_TRUE(b);
    EXPECT_TRUE(s.putData(buf, 2));
}

TEST(AudioStreamLockTest, EmptyStreamFails) {
    Sdlx::AudioStream empty;
    SDL_SetError("unchanged");
    Sdlx::AudioStream::Lock lock(empty);
    EXPECT_FALSE(lock);
    EXPECT_EQ(error(), "Parameter 'stream' is invalid");
}

TEST(AudioStreamLockTest, OwnerEndsItsLocksBeforeDestroying) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    Sdlx::AudioStream::Lock a(s);
    Sdlx::AudioStream::Lock b(s);
    EXPECT_TRUE(a);
    EXPECT_TRUE(b);
    s.reset();
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);

    Sdlx::AudioStream u(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(u);
    Sdlx::AudioStream::Lock c(u);
    Sdlx::AudioStream v(std::move(u));
    EXPECT_TRUE(c);
    v.reset();
    EXPECT_FALSE(c);
}

TEST(AudioStreamLockTest, BorrowedLockEndsByItself) {
    Sdlx::AudioStream o(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(o);
    std::int16_t buf[1] = {0};
    {
        Sdlx::AudioStream b = Sdlx::AudioStream::borrow(o.get());
        Sdlx::AudioStream::Lock lock(b);
        b.reset();
        EXPECT_TRUE(lock);
    }
    bool put = false;
    std::thread worker([&] { put = o.putData(buf, 2); });
    worker.join();
    EXPECT_TRUE(put);
    EXPECT_EQ(o.getQueued(), 2);
}

TEST(AudioStreamLifetime, CallablesReleasedOnDestroy) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    auto getToken = std::make_shared<int>(0);
    std::weak_ptr<int> getWatch = getToken;
    auto putToken = std::make_shared<int>(0);
    std::weak_ptr<int> putWatch = putToken;
    EXPECT_TRUE(s.setGetCallback([getToken](Sdlx::AudioStream &, int, int) {}));
    EXPECT_TRUE(s.setPutCallback([putToken](Sdlx::AudioStream &, int, int) {}));
    getToken.reset();
    putToken.reset();
    s.reset();
    EXPECT_TRUE(getWatch.expired());
    EXPECT_TRUE(putWatch.expired());
}

namespace {

// A canonical mono 8000 Hz 16-bit PCM WAV file holding the samples
std::vector<std::uint8_t> makeWav(std::vector<std::int16_t> const &samples) {
    std::vector<std::uint8_t> wav;
    auto u16 = [&wav](std::uint32_t v) {
        wav.push_back(static_cast<std::uint8_t>(v & 0xFF));
        wav.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
    };
    auto u32 = [&u16](std::uint32_t v) {
        u16(v & 0xFFFF);
        u16(v >> 16);
    };
    auto tag = [&wav](char const *text) { wav.insert(wav.end(), text, text + 4); };
    std::uint32_t const n = static_cast<std::uint32_t>(2 * samples.size());
    tag("RIFF");
    u32(36 + n);
    tag("WAVE");
    tag("fmt ");
    u32(16);
    u16(1);
    u16(1);
    u32(8000);
    u32(16000);
    u16(2);
    u16(16);
    tag("data");
    u32(n);
    for (std::int16_t sample : samples) {
        u16(static_cast<std::uint16_t>(sample));
    }
    return wav;
}

// A path in the temporary directory that is deleted, if the file exists, when the TempFile is created and destroyed
class TempFile {
  public:
    explicit TempFile(char const *name)
        : path_(std::filesystem::temp_directory_path() / (std::string("SdlxAudioStreamTest_") + name + ".wav")),
          string_(path_.string()) {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    ~TempFile() {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    TempFile(TempFile const &) = delete;
    TempFile &operator=(TempFile const &) = delete;

    char const *c_str() const { return string_.c_str(); }

  private:
    std::filesystem::path path_;
    std::string string_;
};

} // namespace

TEST(AudioStreamNoCopyTest, CompletesOnClear) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    void const *buf = nullptr;
    int len = -1;
    auto completion = [&](void const *b, int l) {
        ++calls;
        buf = b;
        len = l;
    };
    EXPECT_TRUE(s.putDataNoCopy(data, 8, completion));
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(s.clear());
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(buf, static_cast<void const *>(data));
    EXPECT_EQ(len, 8);
}

TEST(AudioStreamNoCopyTest, CompletesOnDestroy) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    void const *buf = nullptr;
    int len = -1;
    EXPECT_TRUE(s.putDataNoCopy(data, 8, [&](void const *b, int l) {
        ++calls;
        buf = b;
        len = l;
    }));
    EXPECT_EQ(calls, 0);
    s.reset();
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(buf, static_cast<void const *>(data));
    EXPECT_EQ(len, 8);
}

TEST(AudioStreamNoCopyTest, ZeroLengthCompletesAtOnce) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    void const *buf = nullptr;
    int len = -1;
    std::thread::id id;
    auto completion = [&](void const *b, int l) {
        ++calls;
        buf = b;
        len = l;
        id = std::this_thread::get_id();
    };
    EXPECT_TRUE(s.putDataNoCopy(data, 0, completion));
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(buf, static_cast<void const *>(data));
    EXPECT_EQ(len, 0);
    EXPECT_EQ(id, std::this_thread::get_id());
}

TEST(AudioStreamNoCopyTest, FailureDestroysTheCallableUncalled) {
    Sdlx::AudioStream s(&STEREO_S16, &STEREO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> watch = token;
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putDataNoCopy(data, 2, [&calls, token](void const *, int) { ++calls; }));
    token.reset();
    EXPECT_EQ(error(), "Can't add partial sample frames");
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(watch.expired());

    int calls2 = 0;
    auto completion2 = [&calls2](void const *, int) { ++calls2; };
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putDataNoCopy(nullptr, 4, completion2));
    EXPECT_EQ(error(), "Parameter 'buf' is invalid");
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putDataNoCopy(data, -1, completion2));
    EXPECT_EQ(error(), "Parameter 'len' is invalid");
    EXPECT_EQ(calls2, 0);
}

TEST(AudioStreamNoCopyTest, WithoutACallable) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    EXPECT_TRUE(s.putDataNoCopy(data, 8));
    std::int16_t out[4] = {0, 0, 0, 0};
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(std::memcmp(out, data, 8), 0);
}

TEST(AudioStreamNoCopyTest, OwnedVectorIsQueued) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t const samples[4] = {1, 2, 3, 4};
    std::vector<std::uint8_t> bytes(8);
    std::memcpy(bytes.data(), samples, 8);
    EXPECT_TRUE(s.putDataNoCopy(std::move(bytes)));
    EXPECT_EQ(s.getQueued(), 8);
    std::int16_t out[4] = {0, 0, 0, 0};
    EXPECT_EQ(s.getData(out, 8), 8);
    EXPECT_EQ(std::memcmp(out, samples, 8), 0);
    EXPECT_TRUE(s.putDataNoCopy(std::vector<std::uint8_t>{}));
    EXPECT_EQ(s.getQueued(), 0);
}

TEST(AudioStreamNoCopyTest, EmptyStreamFails) {
    Sdlx::AudioStream s;
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> watch = token;
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putDataNoCopy(data, 8, [&calls, token](void const *, int) { ++calls; }));
    token.reset();
    EXPECT_EQ(error(), "Parameter 'stream' is invalid");
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(watch.expired());
    SDL_SetError("unchanged");
    EXPECT_FALSE(s.putDataNoCopy(std::vector<std::uint8_t>(8)));
    EXPECT_EQ(error(), "Parameter 'stream' is invalid");
}

TEST(AudioStreamStaticsTest, LoadWAVFromAStream) {
    auto wav = makeWav({1, -2, 300, -400});
    std::istringstream stream(std::string(wav.begin(), wav.end()), std::ios::binary);
    SDL_AudioSpec spec{};
    std::uint32_t length = 0;
    auto data = Sdlx::AudioStream::loadWAV(stream, spec, length);
    ASSERT_TRUE(data);
    EXPECT_TRUE(sameSpec(spec, MONO_S16));
    EXPECT_EQ(length, 8u);
    std::int16_t const expected[4] = {1, -2, 300, -400};
    EXPECT_EQ(std::memcmp(data.get(), expected, 8), 0);
    EXPECT_FALSE(stream.bad());
}

TEST(AudioStreamStaticsTest, LoadWAVReadsFromTheStreamPosition) {
    auto wav = makeWav({1, 2});
    std::string text = "junk";
    text.append(wav.begin(), wav.end());
    std::istringstream stream(text, std::ios::binary);
    stream.seekg(4);
    SDL_AudioSpec spec{};
    std::uint32_t length = 0;
    auto data = Sdlx::AudioStream::loadWAV(stream, spec, length);
    ASSERT_TRUE(data);
    EXPECT_EQ(length, 4u);

    // The stream can be loaded again after it is rewound.
    stream.clear();
    stream.seekg(4);
    EXPECT_TRUE(Sdlx::AudioStream::loadWAV(stream, spec, length));
}

TEST(AudioStreamStaticsTest, LoadWAVFromAFile) {
    auto wav = makeWav({1, -2, 300, -400});
    TempFile file("Load");
    {
        std::ofstream out(file.c_str(), std::ios::binary);
        ASSERT_TRUE(out);
        out.write(reinterpret_cast<char const *>(wav.data()), static_cast<std::streamsize>(wav.size()));
    }
    SDL_AudioSpec spec{};
    std::uint32_t length = 0;
    auto data = Sdlx::AudioStream::loadWAV(file.c_str(), spec, length);
    ASSERT_TRUE(data);
    EXPECT_TRUE(sameSpec(spec, MONO_S16));
    EXPECT_EQ(length, 8u);

    std::ifstream in(file.c_str(), std::ios::binary);
    ASSERT_TRUE(in);
    EXPECT_TRUE(Sdlx::AudioStream::loadWAV(in, spec, length));
    EXPECT_EQ(length, 8u);

    TempFile missing("Missing");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::loadWAV(missing.c_str(), spec, length));
    EXPECT_EQ(length, 0u);
    EXPECT_FALSE(error().empty());
}

TEST(AudioStreamStaticsTest, LoadWAVRejectsNonWaveData) {
    std::istringstream stream("This is not a WAVE file at all.");
    SDL_AudioSpec spec{};
    std::uint32_t length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::loadWAV(stream, spec, length));
    EXPECT_EQ(length, 0u);
    EXPECT_EQ(spec.format, SDL_AUDIO_UNKNOWN);
    EXPECT_NE(error().find("not a Waveform file"), std::string::npos);
}

TEST(AudioStreamStaticsTest, LoadWAVRefusesAnEmptyStreamAndPath) {
    SDL_AudioSpec spec{};
    std::uint32_t length = 5;
    std::istringstream empty;
    EXPECT_FALSE(Sdlx::AudioStream::loadWAV(empty, spec, length));
    EXPECT_EQ(length, 0u);

    length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::loadWAV(static_cast<char const *>(nullptr), spec, length));
    EXPECT_EQ(error(), "Parameter 'file' is invalid");
    EXPECT_EQ(length, 0u);

    length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::loadWAV("", spec, length));
    EXPECT_EQ(error(), "Parameter 'file' is invalid");
    EXPECT_EQ(length, 0u);
}

TEST(AudioStreamStaticsTest, MixAddsAndClamps) {
    std::int16_t dst[4] = {1000, -1000, 30000, -30000};
    std::int16_t src[4] = {1000, -1000, 10000, -10000};
    EXPECT_TRUE(Sdlx::AudioStream::mix(reinterpret_cast<std::uint8_t *>(dst),
                                       reinterpret_cast<std::uint8_t const *>(src), Sdlx::AudioStream::Format::S16LE, 8,
                                       1.0f));
    EXPECT_EQ(dst[0], 2000);
    EXPECT_EQ(dst[1], -2000);
    EXPECT_EQ(dst[2], 32767);
    EXPECT_EQ(dst[3], -32768);
    EXPECT_TRUE(Sdlx::AudioStream::mix(reinterpret_cast<std::uint8_t *>(dst),
                                       reinterpret_cast<std::uint8_t const *>(src), Sdlx::AudioStream::Format::S16LE, 8,
                                       0.0f));
    EXPECT_EQ(dst[0], 2000);
    EXPECT_EQ(dst[1], -2000);
    EXPECT_EQ(dst[2], 32767);
    EXPECT_EQ(dst[3], -32768);
}

TEST(AudioStreamStaticsTest, MixErrors) {
    std::int16_t dstData[4] = {1, 2, 3, 4};
    std::int16_t srcData[4] = {1, 2, 3, 4};
    std::uint8_t *dst = reinterpret_cast<std::uint8_t *>(dstData);
    std::uint8_t const *src = reinterpret_cast<std::uint8_t const *>(srcData);
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::mix(dst, src, Sdlx::AudioStream::Format::UNKNOWN, 8, 1.0f));
    EXPECT_EQ(error(), "SDL_MixAudio(): unknown audio format");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::mix(nullptr, src, Sdlx::AudioStream::Format::S16LE, 8, 1.0f));
    EXPECT_EQ(error(), "Parameter 'dst' is invalid");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::mix(dst, nullptr, Sdlx::AudioStream::Format::S16LE, 8, 1.0f));
    EXPECT_EQ(error(), "Parameter 'src' is invalid");
    EXPECT_TRUE(Sdlx::AudioStream::mix(nullptr, nullptr, Sdlx::AudioStream::Format::S16LE, 0, 1.0f));
}

TEST(AudioStreamStaticsTest, ConvertSamples) {
    std::int16_t in[4] = {0, 16384, -16384, 32767};
    int length = -1;
    auto out =
        Sdlx::AudioStream::convertSamples(MONO_S16, reinterpret_cast<std::uint8_t const *>(in), 8, MONO_F32, length);
    ASSERT_TRUE(out);
    ASSERT_EQ(length, 16);
    float values[4] = {};
    std::memcpy(values, out.get(), 16);
    EXPECT_FLOAT_EQ(values[0], 0.0f);
    EXPECT_FLOAT_EQ(values[1], 0.5f);
    EXPECT_FLOAT_EQ(values[2], -0.5f);
    EXPECT_FLOAT_EQ(values[3], 32767.0f / 32768.0f);
}

TEST(AudioStreamStaticsTest, ConvertSamplesErrors) {
    std::int16_t in[4] = {0, 1, 2, 3};
    std::uint8_t const *bytes = reinterpret_cast<std::uint8_t const *>(in);
    int length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::convertSamples(MONO_S16, nullptr, 8, MONO_F32, length));
    EXPECT_EQ(error(), "Parameter 'src_data' is invalid");
    EXPECT_EQ(length, 0);

    length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::convertSamples(MONO_S16, bytes, -1, MONO_F32, length));
    EXPECT_EQ(error(), "Parameter 'src_len' is invalid");
    EXPECT_EQ(length, 0);

    length = 5;
    SDL_AudioSpec const badSrc{SDL_AUDIO_UNKNOWN, 1, 8000};
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::convertSamples(badSrc, bytes, 8, MONO_F32, length));
    EXPECT_EQ(error(), "Parameter 'src_spec->format' is invalid");
    EXPECT_EQ(length, 0);

    length = 5;
    SDL_AudioSpec const badDst{SDL_AUDIO_S16LE, 1, 0};
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::convertSamples(MONO_S16, bytes, 8, badDst, length));
    EXPECT_EQ(error(), "Parameter 'dst_spec->freq' is invalid");
    EXPECT_EQ(length, 0);

    length = 5;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::AudioStream::convertSamples(MONO_S16, bytes, 3, MONO_F32, length));
    EXPECT_EQ(error(), "Can't add partial sample frames");
    EXPECT_EQ(length, 0);
}

TEST(AudioStreamStaticsTest, FormatNameAndSilence) {
    EXPECT_EQ(std::string(Sdlx::AudioStream::getFormatName(Sdlx::AudioStream::Format::S16LE)), "SDL_AUDIO_S16LE");
    EXPECT_EQ(std::string(Sdlx::AudioStream::getFormatName(Sdlx::AudioStream::Format::F32LE)), "SDL_AUDIO_F32LE");
    EXPECT_EQ(std::string(Sdlx::AudioStream::getFormatName(Sdlx::AudioStream::Format::UNKNOWN)), "SDL_AUDIO_UNKNOWN");
    EXPECT_EQ(Sdlx::AudioStream::getSilenceValue(Sdlx::AudioStream::Format::U8), 0x80);
    EXPECT_EQ(Sdlx::AudioStream::getSilenceValue(Sdlx::AudioStream::Format::S16LE), 0);
    EXPECT_EQ(Sdlx::AudioStream::getSilenceValue(Sdlx::AudioStream::Format::F32LE), 0);
}

TEST(AudioStreamNoCopyTest, CompletesOnceConsumed) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    void const *seenBuf = nullptr;
    int seenLen = 0;
    EXPECT_TRUE(s.putDataNoCopy(data, 8, [&](void const *buf, int len) {
        ++calls;
        seenBuf = buf;
        seenLen = len;
    }));
    EXPECT_EQ(calls, 0);
    EXPECT_TRUE(s.flush());
    std::int16_t out[8] = {};
    EXPECT_EQ(s.getData(out, 16), 8);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(seenBuf, static_cast<void const *>(data));
    EXPECT_EQ(seenLen, 8);
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], 2);
    EXPECT_EQ(out[2], 3);
    EXPECT_EQ(out[3], 4);
    EXPECT_EQ(s.getData(out, 16), 0);
    EXPECT_EQ(calls, 1);
}

TEST(AudioStreamLifetime, CallbacksEndAtQuit) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    auto token = std::make_shared<int>(0);
    std::weak_ptr<int> watch = token;
    int count = 0;
    EXPECT_TRUE(s.setPutCallback([token, &count](Sdlx::AudioStream &, int, int) { ++count; }));
    token.reset();
    std::int16_t buf[1] = {7};
    EXPECT_TRUE(s.putData(buf, 2));
    EXPECT_EQ(count, 1);
    SDL_Quit();
    Sdlx::detail::runDeferredReleases();
    EXPECT_TRUE(watch.expired());
    EXPECT_TRUE(s.putData(buf, 2));
    EXPECT_EQ(count, 1);
    EXPECT_FALSE(s.setPutCallback([&count](Sdlx::AudioStream &, int, int) { ++count; }));
    s.reset();
    EXPECT_FALSE(s);
}

TEST(AudioStreamLifetime, CompletionRunsWhenDestroyedAfterQuit) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    std::int16_t data[4] = {1, 2, 3, 4};
    int calls = 0;
    EXPECT_TRUE(s.putDataNoCopy(data, 8, [&calls](void const *, int) { ++calls; }));
    SDL_Quit();
    EXPECT_EQ(calls, 0);
    s.reset();
    EXPECT_EQ(calls, 1);
}
