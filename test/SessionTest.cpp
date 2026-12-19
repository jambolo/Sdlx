// Tests for Sdlx::Session. Headless: only SDL_INIT_EVENTS is brought up (plus failing-video tests). Every test leaves
// SDL fully quit, so the executable also passes when run as a single process.

#include <SDL3/SDL.h>

#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>

#include "Lifetime.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>

static_assert(!std::is_copy_constructible_v<Sdlx::Session>);
static_assert(!std::is_move_constructible_v<Sdlx::Session>);
static_assert(!std::is_copy_assignable_v<Sdlx::Session>);
static_assert(!std::is_move_assignable_v<Sdlx::Session>);

class SessionTest : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

class SessionLifetime : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

class SessionMetadata : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

class SessionMainThread : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

namespace {
constexpr auto DEADLINE = std::chrono::seconds(5);
} // namespace

TEST_F(SessionTest, InitsAndQuits) {
    {
        Sdlx::Session session(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(session);
        EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    }
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SessionTest, DefaultInitsNothing) {
    Sdlx::Session session;
    EXPECT_TRUE(session);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SessionTest, FailedInitIsEmpty) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    SDL_ClearError();
    Sdlx::Session session(Sdlx::InitFlags::VIDEO);
    EXPECT_FALSE(session);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SessionTest, FailedSessionQuitsNothing) {
    Sdlx::Subsystem events(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(events);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    {
        Sdlx::Session session(Sdlx::InitFlags::VIDEO);
        EXPECT_FALSE(session);
    }
    EXPECT_TRUE(events);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SessionTest, KeepsSubsystemUp) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    {
        Sdlx::Subsystem events(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(events);
        events.reset();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SessionLifetime, EndingQuitsSdl) {
    Sdlx::Subsystem events;
    std::uint64_t number = 0;
    {
        Sdlx::Session session(Sdlx::InitFlags::EVENTS);
        ASSERT_TRUE(session);
        events = Sdlx::Subsystem(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(events);
        number = Sdlx::detail::currentSession();
        EXPECT_TRUE(Sdlx::detail::isCurrentSession(number));
    }
    EXPECT_FALSE(events);
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_FALSE(Sdlx::detail::isCurrentSession(number));
    {
        Sdlx::Session again(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(again);
        Sdlx::Subsystem fresh(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(fresh);
    }
}

TEST_F(SessionLifetime, StaleSessionQuitsNothing) {
    std::optional<Sdlx::Session> session;
    session.emplace(Sdlx::InitFlags::EVENTS);
    SDL_Quit();
    EXPECT_FALSE(*session);
    Sdlx::Subsystem fresh(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(fresh);
    session.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SessionLifetime, NestedInnerEndsOuter) {
    std::optional<Sdlx::Session> outer;
    outer.emplace(Sdlx::InitFlags::EVENTS);
    {
        Sdlx::Session inner(Sdlx::InitFlags::EVENTS);
        EXPECT_TRUE(inner);
    }
    EXPECT_FALSE(*outer);
    Sdlx::Subsystem fresh(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(fresh);
    outer.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SessionLifetime, PendingStepRunsBeforeQuit) {
    int runs = 0;
    bool eventsUp = false;
    std::shared_ptr<Sdlx::detail::ObjectState> state;
    {
        Sdlx::Session session(Sdlx::InitFlags::EVENTS);
        ASSERT_TRUE(session);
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

TEST_F(SessionLifetime, StepOnDestroyedPropertiesDoesNotRun) {
    int runs = 0;
    {
        Sdlx::Session session(Sdlx::InitFlags::EVENTS);
        ASSERT_TRUE(session);
        SDL_PropertiesID props = SDL_CreateProperties();
        auto state = Sdlx::detail::getObjectState(props);
        ASSERT_TRUE(state);
        state->addPreDestroyStep([&]() { ++runs; });
        SDL_DestroyProperties(props);
    }
    EXPECT_EQ(runs, 0);
}

TEST_F(SessionLifetime, RemovedStepDoesNotRun) {
    int runs = 0;
    {
        Sdlx::Session session(Sdlx::InitFlags::EVENTS);
        ASSERT_TRUE(session);
        auto state = Sdlx::detail::getObjectState(SDL_CreateProperties());
        ASSERT_TRUE(state);
        std::uint64_t id = state->addPreDestroyStep([&]() { ++runs; });
        EXPECT_TRUE(state->removePreDestroyStep(id));
    }
    EXPECT_EQ(runs, 0);
}

TEST_F(SessionMetadata, SetAndGetBasics) {
    EXPECT_TRUE(Sdlx::Session::setAppMetadata("Sdlx Test", "1.2.3", "org.sdlx.test"));
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING), "Sdlx Test");
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "1.2.3");
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_IDENTIFIER_STRING), "org.sdlx.test");
}

TEST_F(SessionMetadata, SetPropertyAndClear) {
    EXPECT_TRUE(Sdlx::Session::setAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, "Creator"));
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING), "Creator");
    EXPECT_TRUE(Sdlx::Session::setAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING, nullptr));
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_CREATOR_STRING), "");
}

TEST_F(SessionMetadata, TypeDefaultsToApplication) {
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_TYPE_STRING), "application");
}

TEST_F(SessionMetadata, UnknownName) {
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Session::setAppMetadataProperty("Sdlx.bogus", "x"));
    EXPECT_STRNE(SDL_GetError(), "");
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty("Sdlx.bogus"), "");
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(SessionMetadata, NullName) {
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Session::setAppMetadataProperty(nullptr, "x"));
    EXPECT_STRNE(SDL_GetError(), "");
    SDL_ClearError();
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(nullptr), "");
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(SessionMetadata, QuitErasesMetadata) {
    EXPECT_TRUE(Sdlx::Session::setAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING, "9.9"));
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "9.9");
    SDL_Quit();
    EXPECT_EQ(Sdlx::Session::getAppMetadataProperty(SDL_PROP_APP_METADATA_VERSION_STRING), "");
}

TEST_F(SessionMainThread, IsMainThreadOnlyOnTestThread) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    EXPECT_TRUE(Sdlx::Session::isMainThread());
    bool other = true;
    std::thread t([&]() { other = Sdlx::Session::isMainThread(); });
    t.join();
    EXPECT_FALSE(other);
}

TEST_F(SessionMainThread, RunsSynchronouslyOnMainThread) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    for (bool wait : {false, true}) {
        bool ran = false;
        EXPECT_TRUE(Sdlx::Session::runOnMainThread([&]() { ran = true; }, wait));
        EXPECT_TRUE(ran);
    }
}

TEST_F(SessionMainThread, EmptyCallbackFails) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::Session::runOnMainThread(std::function<void()>(), false));
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(SessionMainThread, QueuedWithoutWaitRunsOnPump) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    std::atomic<bool> ran{false};
    std::thread::id ranOn;
    bool result = false;
    std::thread t([&]() {
        result = Sdlx::Session::runOnMainThread(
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

TEST_F(SessionMainThread, QueuedWithWaitRunsOnMainThread) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    std::atomic<bool> done{false};
    std::atomic<bool> ran{false};
    std::thread::id ranOn;
    bool result = false;
    std::thread t([&]() {
        result = Sdlx::Session::runOnMainThread(
            [&]() {
                ranOn = std::this_thread::get_id();
                ran = true;
            },
            true);
        done = true;
    });
    auto start = std::chrono::steady_clock::now();
    bool timedOut = false;
    while (!done.load()) {
        if (std::chrono::steady_clock::now() - start > DEADLINE) {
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

TEST_F(SessionMainThread, UninitializedRunsOnCallingThread) {
    bool ran = false;
    bool ranBeforeReturn = false;
    bool result = false;
    std::thread::id ranOn;
    std::thread::id caller;
    std::thread t([&]() {
        caller = std::this_thread::get_id();
        result = Sdlx::Session::runOnMainThread(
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

TEST_F(SessionMainThread, CallableIsReleasedAfterRun) {
    Sdlx::Session session(Sdlx::InitFlags::EVENTS);
    ASSERT_TRUE(session);
    std::weak_ptr<int> weak;
    {
        auto token = std::make_shared<int>(7);
        weak = token;
        EXPECT_TRUE(Sdlx::Session::runOnMainThread([token]() { (void)token; }, true));
    }
    EXPECT_TRUE(weak.expired());
}
