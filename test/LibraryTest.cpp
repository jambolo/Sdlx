// Tests for Sdlx::Library. Headless: only SDL_INIT_EVENTS is brought up (plus failing-video tests). Every test leaves
// SDL fully quit, so the executable also passes when run as a single process.

#include <SDL3/SDL.h>

#include <Sdlx/Library.h>
#include <Sdlx/Lifetime.h>
#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>

static_assert(!std::is_copy_constructible_v<Sdlx::Library>);
static_assert(!std::is_move_constructible_v<Sdlx::Library>);
static_assert(!std::is_copy_assignable_v<Sdlx::Library>);
static_assert(!std::is_move_assignable_v<Sdlx::Library>);

class LibraryTest : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

class LibraryLifetime : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

class LibraryMetadata : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

class LibraryMainThread : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

namespace
{
constexpr auto DEADLINE = std::chrono::seconds(5);
} // namespace

TEST_F(LibraryTest, InitsAndQuits)
{
    {
        Sdlx::Library lib(SDL_INIT_EVENTS);
        EXPECT_TRUE(lib);
        EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    }
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LibraryTest, DefaultInitsNothing)
{
    Sdlx::Library lib;
    EXPECT_TRUE(lib);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LibraryTest, FailedInitIsEmpty)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    SDL_ClearError();
    Sdlx::Library lib(SDL_INIT_VIDEO);
    EXPECT_FALSE(lib);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LibraryTest, FailedLibraryQuitsNothing)
{
    Sdlx::Subsystem events(SDL_INIT_EVENTS);
    ASSERT_TRUE(events);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    {
        Sdlx::Library lib(SDL_INIT_VIDEO);
        EXPECT_FALSE(lib);
    }
    EXPECT_TRUE(events);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LibraryTest, KeepsSubsystemUp)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    {
        Sdlx::Subsystem events(SDL_INIT_EVENTS);
        EXPECT_TRUE(events);
        events.reset();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LibraryLifetime, EndingQuitsSdl)
{
    Sdlx::Subsystem events;
    std::uint64_t session = 0;
    {
        Sdlx::Library lib(SDL_INIT_EVENTS);
        ASSERT_TRUE(lib);
        events = Sdlx::Subsystem(SDL_INIT_EVENTS);
        EXPECT_TRUE(events);
        session = Sdlx::detail::currentSession();
        EXPECT_TRUE(Sdlx::detail::isCurrentSession(session));
    }
    EXPECT_FALSE(events);
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_FALSE(Sdlx::detail::isCurrentSession(session));
    {
        Sdlx::Library again(SDL_INIT_EVENTS);
        EXPECT_TRUE(again);
        Sdlx::Subsystem fresh(SDL_INIT_EVENTS);
        EXPECT_TRUE(fresh);
    }
}

TEST_F(LibraryLifetime, StaleLibraryQuitsNothing)
{
    std::optional<Sdlx::Library> lib;
    lib.emplace(SDL_INIT_EVENTS);
    SDL_Quit();
    EXPECT_FALSE(*lib);
    Sdlx::Subsystem fresh(SDL_INIT_EVENTS);
    ASSERT_TRUE(fresh);
    lib.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LibraryLifetime, NestedInnerEndsOuter)
{
    std::optional<Sdlx::Library> outer;
    outer.emplace(SDL_INIT_EVENTS);
    {
        Sdlx::Library inner(SDL_INIT_EVENTS);
        EXPECT_TRUE(inner);
    }
    EXPECT_FALSE(*outer);
    Sdlx::Subsystem fresh(SDL_INIT_EVENTS);
    ASSERT_TRUE(fresh);
    outer.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LibraryLifetime, PendingStepRunsBeforeQuit)
{
    int runs = 0;
    bool eventsUp = false;
    std::shared_ptr<Sdlx::detail::ObjectState> state;
    {
        Sdlx::Library lib(SDL_INIT_EVENTS);
        ASSERT_TRUE(lib);
        state = Sdlx::detail::getObjectState(SDL_CreateProperties());
        ASSERT_TRUE(state);
        state->addPreDestroyStep([&]() {
            ++runs;
            eventsUp = SDL_WasInit(SDL_INIT_EVENTS) != 0;
        });
    }
    EXPECT_EQ(runs, 1);
    EXPECT_TRUE(eventsUp);
    EXPECT_FALSE(state->alive());
}

TEST_F(LibraryLifetime, StepOnDestroyedPropertiesDoesNotRun)
{
    int runs = 0;
    {
        Sdlx::Library lib(SDL_INIT_EVENTS);
        ASSERT_TRUE(lib);
        SDL_PropertiesID props = SDL_CreateProperties();
        auto state = Sdlx::detail::getObjectState(props);
        ASSERT_TRUE(state);
        state->addPreDestroyStep([&]() { ++runs; });
        SDL_DestroyProperties(props);
    }
    EXPECT_EQ(runs, 0);
}

TEST_F(LibraryLifetime, RemovedStepDoesNotRun)
{
    int runs = 0;
    {
        Sdlx::Library lib(SDL_INIT_EVENTS);
        ASSERT_TRUE(lib);
        auto state = Sdlx::detail::getObjectState(SDL_CreateProperties());
        ASSERT_TRUE(state);
        std::uint64_t id = state->addPreDestroyStep([&]() { ++runs; });
        EXPECT_TRUE(state->removePreDestroyStep(id));
    }
    EXPECT_EQ(runs, 0);
}

TEST_F(LibraryMetadata, SetAndGetBasics)
{
    EXPECT_TRUE(Sdlx::Library::setAppMetadata("Sdlx Test", "1.2.3", "org.sdlx.test"));
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING), "Sdlx Test");
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "1.2.3");
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_IDENTIFIER_STRING), "org.sdlx.test");
}

TEST_F(LibraryMetadata, SetPropertyAndClear)
{
    EXPECT_TRUE(Sdlx::Library::setAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, "Creator"));
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING), "Creator");
    EXPECT_TRUE(Sdlx::Library::setAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, nullptr));
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING), "");
}

TEST_F(LibraryMetadata, TypeDefaultsToApplication)
{
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_TYPE_STRING), "application");
}

TEST_F(LibraryMetadata, UnknownName)
{
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Library::setAppMetadataProperty("Sdlx.bogus", "x"));
    EXPECT_STRNE(SDL_GetError(), "");
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty("Sdlx.bogus"), "");
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(LibraryMetadata, NullName)
{
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Library::setAppMetadataProperty(nullptr, "x"));
    EXPECT_STRNE(SDL_GetError(), "");
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(nullptr), "");
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(LibraryMetadata, QuitErasesMetadata)
{
    EXPECT_TRUE(Sdlx::Library::setAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING, "9.9"));
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "9.9");
    SDL_Quit();
    EXPECT_EQ(Sdlx::Library::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "");
}

TEST_F(LibraryMainThread, IsMainThreadOnlyOnTestThread)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    EXPECT_TRUE(Sdlx::Library::isMainThread());
    bool other = true;
    std::thread t([&]() { other = Sdlx::Library::isMainThread(); });
    t.join();
    EXPECT_FALSE(other);
}

TEST_F(LibraryMainThread, RunsSynchronouslyOnMainThread)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    for (bool wait : {false, true})
    {
        bool ran = false;
        EXPECT_TRUE(Sdlx::Library::runOnMainThread([&]() { ran = true; }, wait));
        EXPECT_TRUE(ran);
    }
}

TEST_F(LibraryMainThread, EmptyCallbackFails)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Library::runOnMainThread(std::function<void()>(), false));
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(LibraryMainThread, QueuedWithoutWaitRunsOnPump)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    std::atomic<bool> ran{false};
    std::thread::id ranOn;
    bool result = false;
    std::thread t([&]() {
        result = Sdlx::Library::runOnMainThread(
            [&]() {
                ranOn = std::this_thread::get_id();
                ran = true;
            },
            false);
    });
    t.join();
    EXPECT_TRUE(result);
    EXPECT_FALSE(ran.load());
    SDL_PumpEvents();
    EXPECT_TRUE(ran.load());
    EXPECT_EQ(ranOn, std::this_thread::get_id());
}

TEST_F(LibraryMainThread, QueuedWithWaitRunsOnMainThread)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    std::atomic<bool> done{false};
    std::atomic<bool> ran{false};
    std::thread::id ranOn;
    bool result = false;
    std::thread t([&]() {
        result = Sdlx::Library::runOnMainThread(
            [&]() {
                ranOn = std::this_thread::get_id();
                ran = true;
            },
            true);
        done = true;
    });
    auto start = std::chrono::steady_clock::now();
    bool timedOut = false;
    while (!done.load())
    {
        if (std::chrono::steady_clock::now() - start > DEADLINE)
        {
            timedOut = true;
            SDL_Quit();
            break;
        }
        SDL_PumpEvents();
        SDL_Delay(1);
    }
    t.join();
    ASSERT_FALSE(timedOut) << "runOnMainThread did not complete within the deadline";
    EXPECT_TRUE(result);
    EXPECT_TRUE(ran.load());
    EXPECT_EQ(ranOn, std::this_thread::get_id());
}

TEST_F(LibraryMainThread, UninitializedRunsOnCallingThread)
{
    bool ran = false;
    bool ranBeforeReturn = false;
    bool result = false;
    std::thread::id ranOn;
    std::thread::id caller;
    std::thread t([&]() {
        caller = std::this_thread::get_id();
        result = Sdlx::Library::runOnMainThread(
            [&]() {
                ranOn = std::this_thread::get_id();
                ran = true;
            },
            false);
        ranBeforeReturn = ran;
    });
    t.join();
    EXPECT_TRUE(result);
    EXPECT_TRUE(ranBeforeReturn);
    EXPECT_EQ(ranOn, caller);
}

TEST_F(LibraryMainThread, CallableIsReleasedAfterRun)
{
    Sdlx::Library lib(SDL_INIT_EVENTS);
    ASSERT_TRUE(lib);
    std::weak_ptr<int> weak;
    {
        auto token = std::make_shared<int>(7);
        weak = token;
        EXPECT_TRUE(Sdlx::Library::runOnMainThread([token]() { (void)token; }, true));
    }
    EXPECT_TRUE(weak.expired());
}
