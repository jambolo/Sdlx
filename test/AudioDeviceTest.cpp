// Tests AudioDevice; runs headless with the dummy and disk audio drivers.

#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::AudioDevice>);
static_assert(!std::is_copy_assignable_v<Sdlx::AudioDevice>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::AudioDevice>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::AudioDevice>);
static_assert(!std::is_convertible_v<Sdlx::AudioDevice, bool>);

namespace
{

// Polls a condition until it holds or 5 seconds pass.
bool waitFor(std::function<bool()> const &condition)
{
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!condition())
    {
        if (std::chrono::steady_clock::now() > deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
}

using DeviceStreams = std::vector<std::reference_wrapper<Sdlx::AudioStream>>;

char const *const g_notInitialized = "Audio subsystem is not initialized";
char const *const g_staleId = "Invalid audio device instance ID";
char const *const g_physicalMessage =
    "Audio streams are bound to device ids from SDL_OpenAudioDevice, not raw physical devices";

} // namespace

class AudioDeviceTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }

    void TearDown() override
    {
        SDL_Quit();
    }

    // A stream whose formats both equal the format of the device.
    static Sdlx::AudioStream makeStream(Sdlx::AudioDevice const &device)
    {
        SDL_AudioSpec spec{};
        EXPECT_TRUE(device.getFormat(spec));
        return Sdlx::AudioStream(&spec, &spec);
    }
};

class AudioDeviceLifetime : public AudioDeviceTest
{
};

class AudioDeviceDiskTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        path_ = std::filesystem::temp_directory_path() /
                ("sdlx_audiodevice_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)) + ".raw");
        std::filesystem::remove(path_);
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "disk");
        SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, path_.string().c_str());
    }

    void TearDown() override
    {
        SDL_Quit();
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }

    std::filesystem::path path_;
};

// ---------------------------------------------------------------- lifetime

TEST_F(AudioDeviceLifetime, EmptyAfterQuit)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    auto state = std::make_shared<int>(1);
    std::weak_ptr<int> weak = state;
    ASSERT_TRUE(device.setPostmixCallback([state](SDL_AudioSpec const &, float *, int) { (void)state; }));
    state.reset();
    ASSERT_FALSE(weak.expired());

    SDL_Quit();
    EXPECT_FALSE(device);
    EXPECT_EQ(device.get(), 0u);

    SDL_SetError("marker");
    device.reset();
    EXPECT_STREQ(SDL_GetError(), "marker");
    EXPECT_TRUE(weak.expired());
}

TEST_F(AudioDeviceLifetime, HoldsAudio)
{
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    {
        Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
        ASSERT_TRUE(device);
        EXPECT_NE(SDL_WasInit(SDL_INIT_AUDIO), 0u);
    }
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
}

TEST_F(AudioDeviceLifetime, ClosingUnbindsWithoutDestroyingStreams)
{
    Sdlx::Subsystem keepAudio(SDL_INIT_AUDIO); // a stream must not outlive the audio subsystem
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    Sdlx::AudioStream stream = makeStream(device);
    ASSERT_TRUE(stream);
    ASSERT_TRUE(device.bind(stream));
    EXPECT_EQ(SDL_GetAudioStreamDevice(stream.get()), device.get());

    device.reset();
    EXPECT_TRUE(stream);
    char const data[16] = {};
    EXPECT_TRUE(stream.putData(data, 0));
    EXPECT_EQ(SDL_GetAudioStreamDevice(stream.get()), 0u);
}

TEST_F(AudioDeviceLifetime, DestroyingStreamUnbindsIt)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    Sdlx::AudioStream first = makeStream(device);
    Sdlx::AudioStream second = makeStream(device);
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(device.bind(DeviceStreams{first, second}));
    EXPECT_EQ(SDL_GetAudioStreamDevice(first.get()), device.get());
    EXPECT_EQ(SDL_GetAudioStreamDevice(second.get()), device.get());

    first.reset();
    EXPECT_TRUE(device.pause());
    EXPECT_TRUE(device.resume());
    EXPECT_EQ(SDL_GetAudioStreamDevice(second.get()), device.get());
}

TEST_F(AudioDeviceLifetime, PostmixClearedBeforeCallableReleased)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    std::thread::id testThread = std::this_thread::get_id();

    for (int round = 0; round < 2; ++round)
    {
        auto state = std::make_shared<int>(round);
        std::weak_ptr<int> weak = state;
        auto ran = std::make_shared<std::atomic<bool>>(false);
        ASSERT_TRUE(device.setPostmixCallback(
            [state, ran, testThread](SDL_AudioSpec const &, float *, int)
            {
                if (std::this_thread::get_id() != testThread)
                {
                    ran->store(true);
                }
                (void)state;
            }));
        state.reset();
        ASSERT_TRUE(waitFor([&] { return ran->load(); }));
        if (round == 0)
        {
            ASSERT_TRUE(device.setPostmixCallback({}));
            EXPECT_TRUE(weak.expired());
        }
        else
        {
            device.reset();
            EXPECT_TRUE(weak.expired());
        }
    }
}

// -------------------------------------------------------------- disk driver

TEST_F(AudioDeviceDiskTest, PlaybackWritesExactBytes)
{
    std::vector<unsigned char> expected;
    {
        Sdlx::Subsystem keepAudio(SDL_INIT_AUDIO); // a stream must not outlive the audio subsystem
        Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
        ASSERT_TRUE(device);
        SDL_AudioSpec fmt{};
        ASSERT_TRUE(device.getFormat(fmt));
        Sdlx::AudioStream stream(&fmt, &fmt);
        ASSERT_TRUE(stream);

        int frameSize = SDL_AUDIO_FRAMESIZE(fmt);
        int silence = Sdlx::AudioStream::getSilenceValue(fmt.format);
        ASSERT_GT(frameSize, 0);
        expected.resize(static_cast<std::size_t>(frameSize) * 400);
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            int value = 1 + static_cast<int>((i * 7) % 250);
            if (value == silence)
            {
                value = 251;
            }
            expected[i] = static_cast<unsigned char>(value);
        }
        ASSERT_TRUE(stream.putData(expected.data(), static_cast<int>(expected.size())));
        ASSERT_TRUE(device.bind(stream));
        ASSERT_TRUE(device.resume());
        ASSERT_TRUE(waitFor([&] { return stream.getQueued() == 0; }));
        device.reset(); // closes the file
    }
    std::ifstream file(path_, std::ios::binary);
    ASSERT_TRUE(file.is_open());
    std::vector<unsigned char> written((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    EXPECT_NE(std::search(written.begin(), written.end(), expected.begin(), expected.end()), written.end());
}

// ------------------------------------------------------------ general tests

TEST_F(AudioDeviceTest, AudioDownFailures)
{
    Sdlx::AudioDevice borrowed = Sdlx::AudioDevice::borrow(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK);
    SDL_ClearError();
    EXPECT_FALSE(borrowed.pause());
    EXPECT_STREQ(SDL_GetError(), g_notInitialized);

    SDL_ClearError();
    EXPECT_TRUE(Sdlx::AudioDevice::getPlaybackDevices().empty());
    EXPECT_STREQ(SDL_GetError(), g_notInitialized);

    EXPECT_EQ(Sdlx::AudioDevice::getCurrentDriver(), nullptr);
}

TEST_F(AudioDeviceTest, StaleId)
{
    Sdlx::Subsystem audio(SDL_INIT_AUDIO);
    ASSERT_TRUE(audio);
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    SDL_AudioDeviceID id = device.get();
    device.reset();

    Sdlx::AudioDevice stale = Sdlx::AudioDevice::borrow(id);
    SDL_ClearError();
    EXPECT_FALSE(stale.pause());
    EXPECT_STREQ(SDL_GetError(), g_staleId);
    SDL_ClearError();
    EXPECT_FLOAT_EQ(stale.getGain(), -1.0f);
    EXPECT_STREQ(SDL_GetError(), g_staleId);
}

TEST_F(AudioDeviceTest, OpenInvalidIdFails)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open(0xDEADBEEFu);
    EXPECT_FALSE(device);
    EXPECT_EQ(device.get(), 0u);
    EXPECT_FALSE(device.owns());
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_AUDIO), 0u);
}

TEST_F(AudioDeviceTest, EmptyObject)
{
    Sdlx::Subsystem audio(SDL_INIT_AUDIO);
    ASSERT_TRUE(audio);
    Sdlx::AudioDevice device;
    EXPECT_FALSE(device);
    EXPECT_EQ(device.get(), 0u);
    EXPECT_FALSE(device.owns());
    EXPECT_FALSE(device.pause());
    EXPECT_FALSE(device.resume());
    EXPECT_FALSE(device.isPaused());
    EXPECT_FLOAT_EQ(device.getGain(), -1.0f);
    EXPECT_FALSE(device.setGain(1.0f));
    SDL_AudioSpec spec{};
    EXPECT_FALSE(device.getFormat(spec));
    EXPECT_TRUE(device.getChannelMap().empty());
    EXPECT_TRUE(device.getName().empty());
    EXPECT_FALSE(device.isPlayback());
    EXPECT_FALSE(device.setPostmixCallback([](SDL_AudioSpec const &, float *, int) {}));
    Sdlx::AudioStream stream;
    SDL_ClearError();
    EXPECT_FALSE(device.bind(stream));
    EXPECT_STREQ(SDL_GetError(), g_staleId);
    EXPECT_EQ(device.release(), 0u);
    device.reset();
    EXPECT_FALSE(device);
}

TEST_F(AudioDeviceTest, Moves)
{
    Sdlx::AudioDevice a = Sdlx::AudioDevice::open();
    ASSERT_TRUE(a);
    SDL_AudioDeviceID id = a.get();

    Sdlx::AudioDevice b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_EQ(b.get(), id);
    EXPECT_TRUE(b.owns());

    Sdlx::AudioDevice c;
    c = std::move(b);
    EXPECT_FALSE(b);
    EXPECT_EQ(c.get(), id);

    Sdlx::AudioDevice d = Sdlx::AudioDevice::open();
    ASSERT_TRUE(d);
    SDL_AudioDeviceID otherId = d.get();
    c = std::move(d); // closes the first
    EXPECT_EQ(c.get(), otherId);
    Sdlx::AudioDevice stale = Sdlx::AudioDevice::borrow(id);
    EXPECT_FALSE(stale.pause());

    Sdlx::AudioDevice e = Sdlx::AudioDevice::open();
    ASSERT_TRUE(e);
    SDL_AudioDeviceID eId = e.get();
    swap(c, e);
    EXPECT_EQ(c.get(), eId);
    EXPECT_EQ(e.get(), otherId);
}

TEST_F(AudioDeviceTest, ReleaseResetBorrow)
{
    Sdlx::Subsystem audio(SDL_INIT_AUDIO);
    ASSERT_TRUE(audio);
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    SDL_AudioDeviceID id = device.release();
    EXPECT_NE(id, 0u);
    EXPECT_FALSE(device);

    Sdlx::AudioDevice adopted(id);
    EXPECT_EQ(adopted.get(), id);
    EXPECT_TRUE(adopted.owns());

    Sdlx::AudioDevice borrowed = Sdlx::AudioDevice::borrow(id);
    EXPECT_EQ(borrowed.get(), id);
    EXPECT_FALSE(borrowed.owns());
    EXPECT_TRUE(borrowed.pause());
    borrowed.reset();
    EXPECT_FALSE(borrowed);
    EXPECT_TRUE(adopted.isPaused());

    adopted.reset(); // closes
    EXPECT_FALSE(adopted);
    Sdlx::AudioDevice stale = Sdlx::AudioDevice::borrow(id);
    EXPECT_FALSE(stale.resume());

    Sdlx::AudioDevice reopened = Sdlx::AudioDevice::open();
    ASSERT_TRUE(reopened);
    SDL_AudioDeviceID reId = reopened.get();
    reopened.reset(reId); // the same ID is a no-op
    EXPECT_EQ(reopened.get(), reId);
    EXPECT_TRUE(reopened.resume());
}

TEST_F(AudioDeviceTest, PauseResume)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    EXPECT_FALSE(device.isPaused());
    EXPECT_TRUE(device.pause());
    EXPECT_TRUE(device.isPaused());
    EXPECT_TRUE(device.resume());
    EXPECT_FALSE(device.isPaused());
}

TEST_F(AudioDeviceTest, Gain)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    EXPECT_FLOAT_EQ(device.getGain(), 1.0f);
    EXPECT_TRUE(device.setGain(0.5f));
    EXPECT_FLOAT_EQ(device.getGain(), 0.5f);
    SDL_ClearError();
    EXPECT_FALSE(device.setGain(-0.5f));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'gain' is invalid");
    EXPECT_FLOAT_EQ(device.getGain(), 0.5f);
}

TEST_F(AudioDeviceTest, Queries)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    SDL_AudioSpec spec{};
    int frames = 0;
    ASSERT_TRUE(device.getFormat(spec, &frames));
    EXPECT_GT(spec.freq, 0);
    EXPECT_GT(spec.channels, 0);
    EXPECT_GT(frames, 0);

    SDL_AudioSpec staticSpec{};
    int staticFrames = 0;
    ASSERT_TRUE(Sdlx::AudioDevice::getFormat(device.get(), staticSpec, &staticFrames));
    EXPECT_EQ(staticSpec.freq, spec.freq);
    EXPECT_EQ(staticSpec.channels, spec.channels);
    EXPECT_EQ(staticSpec.format, spec.format);
    EXPECT_EQ(staticFrames, frames);

    EXPECT_EQ(device.getChannelMap(), Sdlx::AudioDevice::getChannelMap(device.get()));
    EXPECT_FALSE(device.getName().empty());
    EXPECT_EQ(device.getName(), Sdlx::AudioDevice::getName(device.get()));
    EXPECT_TRUE(device.isPlayback());
    EXPECT_TRUE(Sdlx::AudioDevice::isPlayback(device.get()));
    EXPECT_FALSE(Sdlx::AudioDevice::isPhysical(device.get()));

    auto playback = Sdlx::AudioDevice::getPlaybackDevices();
    ASSERT_FALSE(playback.empty());
    EXPECT_TRUE(Sdlx::AudioDevice::isPhysical(playback[0]));
    EXPECT_TRUE(Sdlx::AudioDevice::isPlayback(playback[0]));
    EXPECT_FALSE(Sdlx::AudioDevice::getName(playback[0]).empty());

    auto recording = Sdlx::AudioDevice::getRecordingDevices();
    ASSERT_FALSE(recording.empty());
    EXPECT_TRUE(Sdlx::AudioDevice::isPhysical(recording[0]));
    EXPECT_FALSE(Sdlx::AudioDevice::isPlayback(recording[0]));

    Sdlx::AudioDevice recorder = Sdlx::AudioDevice::open(SDL_AUDIO_DEVICE_DEFAULT_RECORDING);
    ASSERT_TRUE(recorder);
    EXPECT_FALSE(recorder.isPlayback());
}

TEST_F(AudioDeviceTest, Drivers)
{
    EXPECT_GT(Sdlx::AudioDevice::getNumDrivers(), 0);
    EXPECT_NE(Sdlx::AudioDevice::getDriverName(0), nullptr);
    EXPECT_EQ(Sdlx::AudioDevice::getDriverName(-1), nullptr);
    EXPECT_EQ(Sdlx::AudioDevice::getDriverName(Sdlx::AudioDevice::getNumDrivers()), nullptr);

    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    ASSERT_NE(Sdlx::AudioDevice::getCurrentDriver(), nullptr);
    EXPECT_STREQ(Sdlx::AudioDevice::getCurrentDriver(), "dummy");
}

TEST_F(AudioDeviceTest, PostmixRefusedOnEmptyAndBorrowed)
{
    auto callback = [](SDL_AudioSpec const &, float *, int) {};
    Sdlx::AudioDevice empty;
    SDL_ClearError();
    EXPECT_FALSE(empty.setPostmixCallback(callback));
    EXPECT_STRNE(SDL_GetError(), "");

    Sdlx::AudioDevice owner = Sdlx::AudioDevice::open();
    ASSERT_TRUE(owner);
    Sdlx::AudioDevice borrowed = Sdlx::AudioDevice::borrow(owner.get());
    SDL_ClearError();
    EXPECT_FALSE(borrowed.setPostmixCallback(callback));
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_FALSE(borrowed.setPostmixCallback({}));
}

TEST_F(AudioDeviceTest, ReplacingPostmixReleasesOld)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    auto first = std::make_shared<int>(1);
    std::weak_ptr<int> weakFirst = first;
    ASSERT_TRUE(device.setPostmixCallback([first](SDL_AudioSpec const &, float *, int) { (void)first; }));
    first.reset();
    EXPECT_FALSE(weakFirst.expired());

    auto second = std::make_shared<int>(2);
    std::weak_ptr<int> weakSecond = second;
    ASSERT_TRUE(device.setPostmixCallback([second](SDL_AudioSpec const &, float *, int) { (void)second; }));
    second.reset();
    EXPECT_TRUE(weakFirst.expired());
    EXPECT_FALSE(weakSecond.expired());
    device.reset();
    EXPECT_TRUE(weakSecond.expired());
}

TEST_F(AudioDeviceTest, PostmixSeesF32Spec)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    auto format = std::make_shared<std::atomic<int>>(0);
    ASSERT_TRUE(device.setPostmixCallback([format](SDL_AudioSpec const &spec, float *, int)
                                          { format->store(static_cast<int>(spec.format)); }));
    ASSERT_TRUE(waitFor([&] { return format->load() != 0; }));
    EXPECT_EQ(format->load(), static_cast<int>(SDL_AUDIO_F32));
    EXPECT_TRUE(device.setPostmixCallback({}));
}

TEST_F(AudioDeviceTest, BindErrors)
{
    Sdlx::Subsystem audio(SDL_INIT_AUDIO);
    ASSERT_TRUE(audio);
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    Sdlx::AudioStream stream = makeStream(device);
    ASSERT_TRUE(stream);

    // physical id
    Sdlx::AudioDevice physical = Sdlx::AudioDevice::borrow(Sdlx::AudioDevice::getPlaybackDevices().at(0));
    SDL_ClearError();
    EXPECT_FALSE(physical.bind(stream));
    EXPECT_STREQ(SDL_GetError(), g_physicalMessage);
    SDL_ClearError();
    EXPECT_FALSE(physical.bind(DeviceStreams{stream}));
    EXPECT_STREQ(SDL_GetError(), g_physicalMessage);

    // empty device
    Sdlx::AudioDevice empty;
    SDL_ClearError();
    EXPECT_FALSE(empty.bind(stream));
    EXPECT_STREQ(SDL_GetError(), g_staleId);
    SDL_ClearError();
    EXPECT_FALSE(empty.bind(DeviceStreams{stream}));
    EXPECT_STREQ(SDL_GetError(), g_staleId);

    // empty stream
    Sdlx::AudioStream nothing;
    EXPECT_FALSE(device.bind(nothing));

    // all or nothing
    Sdlx::AudioStream good = makeStream(device);
    ASSERT_TRUE(good);
    SDL_ClearError();
    EXPECT_FALSE(device.bind(DeviceStreams{good, nothing}));
    EXPECT_NE(std::string(SDL_GetError()).find("is NULL"), std::string::npos) << SDL_GetError();
    EXPECT_EQ(SDL_GetAudioStreamDevice(good.get()), 0u);
    SDL_ClearError();
    EXPECT_FALSE(device.bind(DeviceStreams{nothing}));
    EXPECT_NE(std::string(SDL_GetError()).find("Stream #0 is NULL"), std::string::npos) << SDL_GetError();

    // empty vector
    EXPECT_TRUE(device.bind(DeviceStreams{}));
    EXPECT_TRUE(empty.bind(DeviceStreams{}));
}

TEST_F(AudioDeviceTest, UnbindOverloads)
{
    Sdlx::AudioDevice device = Sdlx::AudioDevice::open();
    ASSERT_TRUE(device);
    Sdlx::AudioStream a = makeStream(device);
    Sdlx::AudioStream b = makeStream(device);
    ASSERT_TRUE(device.bind(a));
    ASSERT_TRUE(device.bind(b));
    EXPECT_EQ(SDL_GetAudioStreamDevice(a.get()), device.get());

    Sdlx::AudioDevice::unbind(a);
    EXPECT_EQ(SDL_GetAudioStreamDevice(a.get()), 0u);
    EXPECT_EQ(SDL_GetAudioStreamDevice(b.get()), device.get());

    ASSERT_TRUE(device.bind(a));
    Sdlx::AudioDevice::unbind(DeviceStreams{a, b});
    EXPECT_EQ(SDL_GetAudioStreamDevice(a.get()), 0u);
    EXPECT_EQ(SDL_GetAudioStreamDevice(b.get()), 0u);

    Sdlx::AudioDevice::unbind(DeviceStreams{}); // no effect
}
