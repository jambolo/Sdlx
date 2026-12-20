// Tests AudioStream with the audio subsystem initialized; runs headless with the dummy audio driver.

#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace {

constexpr SDL_AudioSpec MONO_S16{SDL_AUDIO_S16LE, 1, 8000};
constexpr char INVALID_STREAM[] = "Parameter 'stream' is invalid";

} // namespace

class AudioStreamLifetime : public ::testing::Test {
  protected:
    void SetUp() override { SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"); }
    void TearDown() override { SDL_Quit(); }
};

TEST_F(AudioStreamLifetime, EmptyAfterAudioQuits) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    Sdlx::AudioStream b = Sdlx::AudioStream::borrow(s.get());
    ASSERT_TRUE(b);

    audio = Sdlx::Subsystem();

    EXPECT_FALSE(s);
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
    char const data[4] = {};
    SDL_ClearError();
    EXPECT_FALSE(s.putData(data, sizeof(data)));
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);
    SDL_ClearError();
    EXPECT_EQ(s.getAvailable(), -1);
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);

    SDL_SetError("marker");
    s.reset();
    EXPECT_EQ(std::string(SDL_GetError()), "marker");
}

TEST_F(AudioStreamLifetime, EmptyAfterQuitWithAudio) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);

    SDL_Quit();

    EXPECT_FALSE(s);
    EXPECT_EQ(s.get(), nullptr);
    SDL_SetError("marker");
    s.reset();
    EXPECT_EQ(std::string(SDL_GetError()), "marker");
}

TEST_F(AudioStreamLifetime, AutoCleanupFalseSurvivesQuit) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    ASSERT_TRUE(SDL_SetBooleanProperty(SDL_GetAudioStreamProperties(s.get()), SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN,
                                       false));

    SDL_Quit();

    ASSERT_TRUE(s);
    char const data[4] = {};
    EXPECT_TRUE(s.putData(data, sizeof(data)));
    EXPECT_EQ(s.getAvailable(), static_cast<int>(sizeof(data)));
}

TEST_F(AudioStreamLifetime, CreatedBeforeAudioSurvivesAudioQuit) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    {
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
        ASSERT_TRUE(static_cast<bool>(audio));
    }
    ASSERT_TRUE(s);
    char const data[4] = {};
    EXPECT_TRUE(s.putData(data, sizeof(data)));
    EXPECT_EQ(s.getAvailable(), static_cast<int>(sizeof(data)));
}

TEST_F(AudioStreamLifetime, BorrowEmptyAfterOwnerDestroys) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream owner(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(owner);
    Sdlx::AudioStream b = Sdlx::AudioStream::borrow(owner.get());
    ASSERT_TRUE(b);

    owner.reset();

    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
}

TEST_F(AudioStreamLifetime, LockEndsWhenAudioQuits) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    {
        Sdlx::AudioStream::Lock lock(s);
        ASSERT_TRUE(static_cast<bool>(lock));
        audio = Sdlx::Subsystem();
        EXPECT_FALSE(s);
    }
    EXPECT_FALSE(s);
}

TEST_F(AudioStreamLifetime, CallbackRunsWithAudioUp) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    int calls = 0;
    bool borrowed = false;
    ASSERT_TRUE(s.setPutCallback([&](Sdlx::AudioStream &stream, int, int) {
        ++calls;
        borrowed = !stream.owns() && static_cast<bool>(stream);
    }));
    char const data[4] = {};
    EXPECT_TRUE(s.putData(data, sizeof(data)));
    EXPECT_EQ(calls, 1);
    EXPECT_TRUE(borrowed);
}

TEST_F(AudioStreamLifetime, DeviceStreamHoldsAudio) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK);
    ASSERT_TRUE(s);
    EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    s.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
}

TEST_F(AudioStreamLifetime, DestroyingDeviceStreamClosesItsDevice) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK);
    ASSERT_TRUE(s);
    SDL_AudioDeviceID const dev = s.getDevice();
    ASSERT_NE(dev, 0u);
    s.reset();
    SDL_ClearError();
    EXPECT_FALSE(SDL_PauseAudioDevice(dev));
    EXPECT_EQ(std::string(SDL_GetError()), "Invalid audio device instance ID");
}

class AudioStreamDeviceTest : public ::testing::Test {
  protected:
    void SetUp() override { SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"); }
    void TearDown() override { SDL_Quit(); }
};

namespace {

template <typename Pred> bool pollUntil(Pred pred) {
    std::uint64_t const deadline = SDL_GetTicks() + 5000;
    while (!pred()) {
        if (SDL_GetTicks() > deadline) {
            return false;
        }
        SDL_Delay(5);
    }
    return true;
}

} // namespace

TEST_F(AudioStreamDeviceTest, StartsPausedAndToggles) {
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &MONO_S16);
    ASSERT_TRUE(s);
    EXPECT_NE(s.getDevice(), 0u);
    EXPECT_TRUE(s.isDevicePaused());
    EXPECT_TRUE(s.resumeDevice());
    EXPECT_FALSE(s.isDevicePaused());
    EXPECT_TRUE(s.pauseDevice());
    EXPECT_TRUE(s.isDevicePaused());
}

TEST_F(AudioStreamDeviceTest, UnboundStreamHasNoDevice) {
    Sdlx::AudioStream s(&MONO_S16, &MONO_S16);
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_EQ(s.getDevice(), 0u);
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
}

TEST_F(AudioStreamDeviceTest, EmptyStreamFails) {
    Sdlx::AudioStream s;
    SDL_ClearError();
    EXPECT_EQ(s.getDevice(), 0u);
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);
    SDL_ClearError();
    EXPECT_FALSE(s.pauseDevice());
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);
    SDL_ClearError();
    EXPECT_FALSE(s.resumeDevice());
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);
    SDL_ClearError();
    EXPECT_FALSE(s.isDevicePaused());
    EXPECT_EQ(std::string(SDL_GetError()), INVALID_STREAM);
}

TEST_F(AudioStreamDeviceTest, InvalidDeviceGivesEmpty) {
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(0x12345678u, &MONO_S16);
    EXPECT_FALSE(s);
}

TEST_F(AudioStreamDeviceTest, PlaybackCallbackRunsOnAudioThread) {
    std::atomic<int> calls{0};
    std::atomic<bool> otherThread{false};
    SDL_ThreadID const testThread = SDL_GetCurrentThreadID();
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &MONO_S16,
                                                        [&](Sdlx::AudioStream &, int, int) {
                                                            if (SDL_GetCurrentThreadID() != testThread) {
                                                                otherThread = true;
                                                            }
                                                            ++calls;
                                                        });
    ASSERT_TRUE(s);
    ASSERT_TRUE(s.resumeDevice());
    EXPECT_TRUE(pollUntil([&] { return calls.load() > 0; }));
    EXPECT_TRUE(otherThread.load());
    ASSERT_TRUE(s.pauseDevice());
}

TEST_F(AudioStreamDeviceTest, RecordingCallbackIsPutCallback) {
    std::atomic<int> calls{0};
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_RECORDING, &MONO_S16,
                                                        [&](Sdlx::AudioStream &, int, int) { ++calls; });
    ASSERT_TRUE(s);
    // A get callback would run on getData; a put callback does not.
    char buf[16];
    (void)s.getData(buf, sizeof(buf));
    EXPECT_EQ(calls.load(), 0);
    ASSERT_TRUE(s.resumeDevice());
    EXPECT_TRUE(pollUntil([&] { return calls.load() > 0; }));
    ASSERT_TRUE(s.pauseDevice());
}

TEST_F(AudioStreamDeviceTest, EmptyAfterQuit) {
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &MONO_S16);
    ASSERT_TRUE(s);
    SDL_Quit();
    EXPECT_FALSE(s);
    EXPECT_EQ(s.get(), nullptr);
}

TEST_F(AudioStreamDeviceTest, MovesAndSwapKeepDeviceStream) {
    Sdlx::AudioStream a = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &MONO_S16);
    ASSERT_TRUE(a);
    Sdlx::AudioStream b(std::move(a));
    EXPECT_FALSE(a);
    ASSERT_TRUE(b);
    EXPECT_NE(b.getDevice(), 0u);
    Sdlx::AudioStream c;
    c = std::move(b);
    ASSERT_TRUE(c);
    Sdlx::AudioStream d;
    swap(c, d);
    EXPECT_FALSE(c);
    ASSERT_TRUE(d);
    EXPECT_TRUE(d.resumeDevice());
    d.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
}

TEST_F(AudioStreamDeviceTest, ReleaseReturnsRawStream) {
    Sdlx::Subsystem audio(Sdlx::InitFlags::AUDIO);
    ASSERT_TRUE(static_cast<bool>(audio));
    Sdlx::AudioStream s = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &MONO_S16);
    ASSERT_TRUE(s);
    SDL_AudioStream *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    EXPECT_NE(SDL_GetAudioStreamDevice(raw), 0u);
    SDL_DestroyAudioStream(raw);
}
