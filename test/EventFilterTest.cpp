// Tests for EventFilter. These run headless: they use only the events subsystem and its queue.

#include <Sdlx/Event.h>
#include <Sdlx/EventFilter.h>

#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <utility>

using Sdlx::Event;
using Sdlx::EventFilter;

static_assert(!std::is_copy_constructible_v<EventFilter>, "EventFilter cannot be copied");
static_assert(std::is_nothrow_move_constructible_v<EventFilter>, "EventFilter must move without throwing");
static_assert(std::is_nothrow_default_constructible_v<EventFilter>, "EventFilter must be nothrow constructible");
static_assert(!std::is_convertible_v<EventFilter, bool>, "EventFilter must convert to bool only explicitly");
static_assert(!std::is_convertible_v<EventFilter::Function, EventFilter>, "Creating a filter must be explicit");

namespace {

// Counts the events it sees, and drops SDL_EVENT_USER events
bool SDLCALL countAndDropUser(void *userdata, SDL_Event *event) {
    ++*static_cast<int *>(userdata);
    return event->type != SDL_EVENT_USER;
}

// Initializes the events subsystem for each test, so each starts with an empty queue and no filter
class EventFilterWithEventsTest : public ::testing::Test {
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

// Like the above, but a test may quit the events subsystem itself
class EventFilterLifetime : public ::testing::Test {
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

TEST(EventFilterTest, DefaultIsEmpty) {
    EventFilter f;
    EXPECT_FALSE(f);
    SDL_SetError("unchanged");
    f.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(EventFilterTest, RefusesAnEmptyFunction) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EventFilter f{EventFilter::Function()};
    EXPECT_FALSE(f);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'function' is invalid");
    EXPECT_FALSE(Event::getFilter(filter, userdata));
}

TEST_F(EventFilterWithEventsTest, DropsRejectedEvents) {
    EventFilter f([](Event const &e) { return e.type() != Sdlx::Event::Type::USER; });
    EXPECT_TRUE(f);
    EXPECT_FALSE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_STREQ(SDL_GetError(), "");
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
    EXPECT_TRUE(Event(Sdlx::Event::Type::QUIT).push());
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::QUIT));
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterWithEventsTest, FiltersTheQueueWhenInstalled) {
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    EXPECT_TRUE(Event(Sdlx::Event::Type::QUIT).push());
    EventFilter f([](Event const &e) { return e.type() != Sdlx::Event::Type::USER; });
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::QUIT));
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterWithEventsTest, RemovedWhenDestroyed) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    {
        EventFilter f([](Event const &e) { return e.type() != Sdlx::Event::Type::USER; });
        EXPECT_TRUE(f);
    }
    EXPECT_FALSE(Event::getFilter(filter, userdata));
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterWithEventsTest, RestoresThePreviousFilter) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    int count = 0;
    Event::setFilter(countAndDropUser, &count);
    {
        EventFilter f([](Event const &) { return true; });
        EXPECT_TRUE(Event::getFilter(filter, userdata));
        EXPECT_NE(filter, countAndDropUser);
        Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    }
    EXPECT_TRUE(Event::getFilter(filter, userdata));
    EXPECT_EQ(filter, countAndDropUser);
    EXPECT_EQ(userdata, &count);
}

TEST_F(EventFilterWithEventsTest, NestedFiltersRestoreInReverseOrder) {
    int countA = 0;
    int countB = 0;
    EventFilter a([&countA](Event const &) {
        ++countA;
        return true;
    });
    {
        EventFilter b([&countB](Event const &) {
            ++countB;
            return true;
        });
        EXPECT_TRUE(Event(Sdlx::Event::Type::QUIT).push());
        EXPECT_EQ(countB, 1);
        EXPECT_EQ(countA, 0);
        Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    }
    EXPECT_TRUE(Event(Sdlx::Event::Type::QUIT).push());
    EXPECT_EQ(countA, 1);
    EXPECT_EQ(countB, 1);
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterWithEventsTest, LeavesAFilterThatReplacedIt) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EventFilter f([](Event const &) { return true; });
    int count = 0;
    Event::setFilter(countAndDropUser, &count);
    f.reset();
    EXPECT_TRUE(Event::getFilter(filter, userdata));
    EXPECT_EQ(filter, countAndDropUser);
    EXPECT_EQ(userdata, &count);
}

TEST_F(EventFilterWithEventsTest, OutOfOrderEndRemovesAnEndedPrevious) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EventFilter a([](Event const &) { return true; });
    EventFilter b([](Event const &) { return true; });
    a.reset();
    b.reset();
    EXPECT_FALSE(Event::getFilter(filter, userdata));
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterWithEventsTest, MoveKeepsTheFilter) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EventFilter a([](Event const &e) { return e.type() != Sdlx::Event::Type::USER; });
    EventFilter b(std::move(a));
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_TRUE(b);
    EXPECT_FALSE(Event(Sdlx::Event::Type::USER).push());
    b = EventFilter();
    EXPECT_FALSE(b);
    EXPECT_FALSE(Event::getFilter(filter, userdata));
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
}

TEST_F(EventFilterLifetime, ClearedWhenEventsQuit) {
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EventFilter f([](Event const &e) { return e.type() != Sdlx::Event::Type::USER; });
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    EXPECT_FALSE(Event::getFilter(filter, userdata));
    EXPECT_TRUE(Event(Sdlx::Event::Type::USER).push());
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    f.reset();
    EXPECT_FALSE(Event::getFilter(filter, userdata));
}

TEST_F(EventFilterLifetime, CallableIsReleasedOnDestruction) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    {
        EventFilter f([token](Event const &) { return true; });
        token.reset();
        EXPECT_FALSE(weak.expired());
    }
    EXPECT_TRUE(weak.expired());
}
