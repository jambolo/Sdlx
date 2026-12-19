// Tests for EventWatch. These run headless: they use the event queue and never create a window.

#include <Sdlx/Event.h>
#include <Sdlx/EventWatch.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::Event;
using Sdlx::EventWatch;

static_assert(!std::is_copy_constructible_v<EventWatch>);
static_assert(std::is_nothrow_move_constructible_v<EventWatch>);
static_assert(std::is_nothrow_default_constructible_v<EventWatch>);
static_assert(!std::is_convertible_v<EventWatch, bool>);
static_assert(!std::is_convertible_v<EventWatch::Function, EventWatch>);

namespace {

// Initializes the events subsystem for each test, so each starts with an empty queue and no filter
class EventWatchWithEventsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
        Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    }

    void TearDown() override {
        Event::setFilter(nullptr, nullptr);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    }
};

// Like EventWatchWithEventsTest, but a test may quit the events subsystem itself
class EventWatchLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
        Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    }

    void TearDown() override {
        Event::setFilter(nullptr, nullptr);
        if (SDL_WasInit(SDL_INIT_EVENTS) != 0) {
            SDL_QuitSubSystem(SDL_INIT_EVENTS);
        }
    }
};

} // namespace

TEST(EventWatchTest, DefaultIsEmpty) {
    EventWatch w;
    EXPECT_FALSE(w);

    SDL_SetError("unchanged");
    w.reset();

    EXPECT_FALSE(w);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(EventWatchTest, RefusesAnEmptyFunction) {
    SDL_ClearError();
    EventWatch w{EventWatch::Function()};

    EXPECT_FALSE(w);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'function' is invalid");
}

TEST_F(EventWatchWithEventsTest, SeesPushedEvents) {
    std::vector<Sdlx::Event::Type> types;
    std::vector<std::int32_t> codes;
    EventWatch w([&](Event const &e) {
        types.push_back(e.type());
        if (e.type() == Sdlx::Event::Type::USER) {
            codes.push_back(e->user.code);
        }
    });
    ASSERT_TRUE(w);

    SDL_Event raw{};
    raw.type = SDL_EVENT_USER;
    raw.user.code = 7;
    EXPECT_TRUE(Event(raw).push());
    EXPECT_TRUE(Event(Sdlx::Event::Type::QUIT).push());

    EXPECT_EQ(types, (std::vector<Sdlx::Event::Type>{Sdlx::Event::Type::USER, Sdlx::Event::Type::QUIT}));
    EXPECT_EQ(codes, (std::vector<std::int32_t>{7}));
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::USER));
}

TEST_F(EventWatchWithEventsTest, StopsWhenDestroyed) {
    int count = 0;
    {
        EventWatch w([&count](Event const &) { ++count; });
        ASSERT_TRUE(w);
        EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
        EXPECT_EQ(count, 1);
    }

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(count, 1);
}

TEST_F(EventWatchWithEventsTest, ResetStops) {
    int count = 0;
    EventWatch w([&count](Event const &) { ++count; });
    ASSERT_TRUE(w);

    w.reset();

    EXPECT_FALSE(w);
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(count, 0);
}

TEST_F(EventWatchWithEventsTest, MoveKeepsTheWatch) {
    int countA = 0;
    int countC = 0;
    EventWatch a([&countA](Event const &) { ++countA; });
    EventWatch b(std::move(a));

    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_TRUE(b);
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(countA, 1);

    EventWatch c([&countC](Event const &) { ++countC; });
    b = std::move(c);

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(countA, 1);
    EXPECT_EQ(countC, 1);
}

TEST_F(EventWatchWithEventsTest, SeveralWatchesAllSeeTheEvent) {
    int count1 = 0;
    int count2 = 0;
    EventWatch w1([&count1](Event const &) { ++count1; });
    EventWatch w2([&count2](Event const &) { ++count2; });

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());

    EXPECT_EQ(count1, 1);
    EXPECT_EQ(count2, 1);
}

TEST_F(EventWatchWithEventsTest, WatchCanEndItselfDuringACall) {
    std::optional<EventWatch> w;
    int calls = 0;
    w.emplace([&](Event const &) {
        ++calls;
        w.reset();
    });

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(calls, 1);
    EXPECT_FALSE(w.has_value());

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(calls, 1);
}

TEST_F(EventWatchWithEventsTest, RunsOnThePushingThread) {
    std::thread::id watchId;
    EventWatch w([&watchId](Event const &) { watchId = std::this_thread::get_id(); });
    ASSERT_TRUE(w);

    std::thread::id pusherId;
    std::thread pusher([&pusherId] {
        pusherId = std::this_thread::get_id();
        Event(Sdlx::Event::Type::USER).push();
    });
    pusher.join();

    EXPECT_EQ(watchId, pusherId);
    EXPECT_NE(watchId, std::this_thread::get_id());
}

TEST_F(EventWatchLifetime, DroppedWhenEventsQuit) {
    int count = 0;
    EventWatch w([&count](Event const &) { ++count; });
    ASSERT_TRUE(w);

    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();

    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_EQ(count, 0);
    EXPECT_TRUE(w);

    SDL_SetError("unchanged");
    w.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(EventWatchLifetime, HarmlessAfterQuit) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    EventWatch w([token](Event const &) {});
    token.reset();

    SDL_Quit();
    EXPECT_FALSE(weak.expired());

    w.reset();
    EXPECT_TRUE(weak.expired());
}

TEST_F(EventWatchLifetime, CallableIsReleasedOnDestruction) {
    std::weak_ptr<int> weak;
    {
        auto token = std::make_shared<int>(1);
        weak = token;
        EventWatch w([token](Event const &) {});
        token.reset();
        EXPECT_FALSE(weak.expired());
    }

    EXPECT_TRUE(weak.expired());
}
