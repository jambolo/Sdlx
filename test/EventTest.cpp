// Tests for Event. These run headless: they use only the events subsystem and its queue, and a software renderer that
// draws to an in-memory surface.

#include <Sdlx/Event.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

using Sdlx::Event;

static_assert(std::is_trivially_copyable_v<Event>, "Event must be a plain value");
static_assert(std::is_nothrow_default_constructible_v<Event>, "Event must be nothrow constructible");
static_assert(noexcept(std::declval<Event const &>().getDescription()), "Event::getDescription must not throw");
static_assert(!std::is_convertible_v<std::uint32_t, Event>, "Creating an event from a type must be explicit");
static_assert(!std::is_convertible_v<SDL_Event, Event>, "Wrapping an SDL_Event must be explicit");
static_assert(!std::is_convertible_v<Event, SDL_Event>, "Event must not convert implicitly");

// These need no events subsystem.

TEST(EventTest, DefaultIsZero) {
    Event e;
    EXPECT_EQ(e.type(), Sdlx::Event::Type::FIRST);
    EXPECT_EQ(e.timestamp(), std::chrono::nanoseconds::zero());
    EXPECT_EQ(e->common.reserved, 0u);
}

TEST(EventTest, CreatesAnEventOfAType) {
    Event e(Sdlx::Event::Type::QUIT);
    EXPECT_EQ(e.type(), Sdlx::Event::Type::QUIT);
    EXPECT_EQ(e->type, static_cast<std::uint32_t>(SDL_EVENT_QUIT));
    EXPECT_EQ(e.timestamp(), std::chrono::nanoseconds::zero());
}

TEST(EventTest, CopiesAnSDLEvent) {
    SDL_Event raw{};
    raw.type = SDL_EVENT_KEY_DOWN;
    raw.key.key = SDLK_A;
    Event e(raw);
    EXPECT_EQ(e.type(), Sdlx::Event::Type::KEY_DOWN);
    EXPECT_EQ(e->key.key, SDLK_A);
    EXPECT_NE(e.get(), &raw);
}

TEST(EventTest, CopiesAreIndependent) {
    Event a(Sdlx::Event::Type::KEY_DOWN);
    a->key.key = SDLK_A;
    Event b = a;
    b->key.key = SDLK_B;
    EXPECT_EQ(a->key.key, SDLK_A);
    EXPECT_EQ(b->key.key, SDLK_B);
}

TEST(EventTest, Description) {
    Event e(Sdlx::Event::Type::QUIT);
    std::string const description = e.getDescription();
    EXPECT_NE(description.find("SDL_EVENT_QUIT"), std::string::npos) << description;
}

TEST(EventTest, NoWindow) {
    Event e(Sdlx::Event::Type::QUIT);
    EXPECT_FALSE(e.getWindow());
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST(EventWithoutEventsTest, WaitFails) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    Event e;
    EXPECT_FALSE(e.wait());
}

namespace {

// Initializes the events subsystem for each test, so each starts with an empty queue and no filter
class EventWithQueueTest : public ::testing::Test {
  protected:
    void SetUp() override { ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError(); }

    void TearDown() override {
        Event::setFilter(nullptr, nullptr);
        SDL_QuitSubSystem(SDL_INIT_EVENTS);
    }
};

// Counts the events it sees, and drops SDL_EVENT_USER events
bool SDLCALL countAndDropUser(void *userdata, SDL_Event *event) {
    ++*static_cast<int *>(userdata);
    return event->type != SDL_EVENT_USER;
}

} // namespace

TEST_F(EventWithQueueTest, PushThenPoll) {
    Event sent(Sdlx::Event::Type::USER);
    sent->user.code = 42;
    EXPECT_TRUE(sent.push());
    EXPECT_NE(sent.timestamp(), std::chrono::nanoseconds::zero()); // push sets a missing timestamp

    Event received;
    ASSERT_TRUE(received.poll());
    EXPECT_EQ(received.type(), Sdlx::Event::Type::USER);
    EXPECT_EQ(received->user.code, 42);
    EXPECT_EQ(received.timestamp(), sent.timestamp());
}

TEST_F(EventWithQueueTest, PollWithoutAnEventLeavesItUnchanged) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    Event e(Sdlx::Event::Type::USER);
    e->user.code = 7;
    EXPECT_FALSE(e.poll());
    EXPECT_EQ(e.type(), Sdlx::Event::Type::USER);
    EXPECT_EQ(e->user.code, 7);
}

TEST_F(EventWithQueueTest, Wait) {
    Event sent(Sdlx::Event::Type::USER);
    ASSERT_TRUE(sent.push());
    Event received;
    EXPECT_TRUE(received.wait());
    EXPECT_EQ(received.type(), Sdlx::Event::Type::USER);
}

TEST_F(EventWithQueueTest, WaitTimeout) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    Event e;
    EXPECT_FALSE(e.waitTimeout(std::chrono::milliseconds(0)));
    Event sent(Sdlx::Event::Type::USER);
    ASSERT_TRUE(sent.push());
    EXPECT_TRUE(e.waitTimeout(std::chrono::milliseconds(100)));
    EXPECT_EQ(e.type(), Sdlx::Event::Type::USER);

    // A negative time waits for as long as it takes, and a time too long to count is shortened; neither is refused
    ASSERT_TRUE(sent.push());
    EXPECT_TRUE(e.waitTimeout(std::chrono::milliseconds(-1)));
    ASSERT_TRUE(sent.push());
    EXPECT_TRUE(e.waitTimeout(std::chrono::hours(24 * 365)));
    ASSERT_TRUE(sent.push());
    EXPECT_TRUE(e.waitTimeout(std::chrono::seconds(1)));
}

static_assert(std::is_same_v<decltype(std::declval<Event const &>().timestamp()), std::chrono::nanoseconds>,
              "An event's time is a std::chrono duration");

TEST_F(EventWithQueueTest, TimestampIsTheEventsTime) {
    Event e(Sdlx::Event::Type::USER);
    e->common.timestamp = 1500000000u;
    EXPECT_EQ(e.timestamp(), std::chrono::milliseconds(1500));
}

TEST_F(EventWithQueueTest, HasAndFlush) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
    Event e(Sdlx::Event::Type::USER);
    ASSERT_TRUE(e.push());
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::USER));
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::USER, Sdlx::Event::Type::LAST));
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::QUIT));
    Event::flush(Sdlx::Event::Type::USER);
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));

    ASSERT_TRUE(e.push());
    Event::flush(Sdlx::Event::Type::USER, Sdlx::Event::Type::LAST);
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
}

TEST_F(EventWithQueueTest, Peep) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    SDL_Event events[2]{};
    events[0].type = SDL_EVENT_USER;
    events[1].type = SDL_EVENT_USER;
    EXPECT_EQ(
        Event::peep(events, 2, Sdlx::Event::Action::ADD_EVENT, Sdlx::Event::Type::FIRST, Sdlx::Event::Type::FIRST), 2);
    EXPECT_EQ(
        Event::peep(nullptr, 0, Sdlx::Event::Action::PEEK_EVENT, Sdlx::Event::Type::USER, Sdlx::Event::Type::USER), 2);
    SDL_Event taken[2]{};
    EXPECT_EQ(Event::peep(taken, 2, Sdlx::Event::Action::GET_EVENT, Sdlx::Event::Type::USER, Sdlx::Event::Type::USER),
              2);
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
}

TEST_F(EventWithQueueTest, DisablingATypeRemovesItsEvents) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    EXPECT_TRUE(Event::isEnabled(Sdlx::Event::Type::USER));
    Event e(Sdlx::Event::Type::USER);
    ASSERT_TRUE(e.push());
    Event::setEnabled(Sdlx::Event::Type::USER, false);
    EXPECT_FALSE(Event::isEnabled(Sdlx::Event::Type::USER));
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));

    // Disabling stops only SDL's own events. Pushed events are still queued.
    EXPECT_TRUE(e.push());
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::USER));
    Event::setEnabled(Sdlx::Event::Type::USER, true);
    EXPECT_TRUE(Event::isEnabled(Sdlx::Event::Type::USER));
}

TEST_F(EventWithQueueTest, FailedWaitLeavesItUnchanged) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    Event e(Sdlx::Event::Type::USER);
    e->user.code = 7;
    EXPECT_FALSE(e.waitTimeout(std::chrono::milliseconds(0)));
    EXPECT_EQ(e.type(), Sdlx::Event::Type::USER);
    EXPECT_EQ(e->user.code, 7);
}

TEST_F(EventWithQueueTest, RegisteredEvents) {
    Sdlx::Event::Type const type = Event::registerEvents(2);
    ASSERT_NE(type, Sdlx::Event::Type::FIRST);
    EXPECT_GE(type, Sdlx::Event::Type::USER);
    Event sent(static_cast<Sdlx::Event::Type>(static_cast<std::uint32_t>(type) + 1));
    ASSERT_TRUE(sent.push());
    Event received;
    ASSERT_TRUE(received.poll());
    EXPECT_EQ(static_cast<std::uint32_t>(received.type()), static_cast<std::uint32_t>(type) + 1);
}

TEST_F(EventWithQueueTest, Filter) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    int count = 0;
    Event::setFilter(countAndDropUser, &count);
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EXPECT_TRUE(Event::getFilter(filter, userdata));
    EXPECT_EQ(filter, &countAndDropUser);
    EXPECT_EQ(userdata, &count);

    Event user(Sdlx::Event::Type::USER);
    EXPECT_FALSE(user.push());
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
    Event quit(Sdlx::Event::Type::QUIT);
    EXPECT_TRUE(quit.push());
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::QUIT));
    EXPECT_EQ(count, 2);

    Event::setFilter(nullptr, nullptr);
    EXPECT_FALSE(Event::getFilter(filter, userdata));
}

TEST_F(EventWithQueueTest, Watch) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    int count = 0;
    ASSERT_TRUE(Event::addWatch(countAndDropUser, &count));
    Event user(Sdlx::Event::Type::USER);
    EXPECT_TRUE(user.push()); // a watch can't drop events
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::USER));
    EXPECT_EQ(count, 1);
    Event::removeWatch(countAndDropUser, &count);
    EXPECT_TRUE(user.push());
    EXPECT_EQ(count, 1);
}

TEST_F(EventWithQueueTest, FilterQueue) {
    Event::flush(Sdlx::Event::Type::FIRST, Sdlx::Event::Type::LAST);
    Event user(Sdlx::Event::Type::USER);
    Event quit(Sdlx::Event::Type::QUIT);
    ASSERT_TRUE(user.push());
    ASSERT_TRUE(quit.push());
    int count = 0;
    Event::filterQueue(countAndDropUser, &count);
    EXPECT_EQ(count, 2);
    EXPECT_FALSE(Event::has(Sdlx::Event::Type::USER));
    EXPECT_TRUE(Event::has(Sdlx::Event::Type::QUIT));
}

TEST_F(EventWithQueueTest, RendererConvertsAnEvent) {
    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(target);
    Sdlx::Renderer renderer(target);
    ASSERT_TRUE(renderer);
    Event e(Sdlx::Event::Type::QUIT);
    EXPECT_TRUE(renderer.convertEventToRenderCoordinates(e));
    EXPECT_EQ(e.type(), Sdlx::Event::Type::QUIT);
}

namespace {

// Initializes video with the dummy driver for each test, and quits SDL afterwards
class EventWindow : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override {
        video_.reset();
        SDL_Quit();
    }

    Sdlx::Subsystem video_;
};

} // namespace

TEST_F(EventWindow, WindowEventGivesBorrowedWindow) {
    Sdlx::Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(Sdlx::Event::Type::WINDOW_SHOWN);
    e->window.windowID = w.getID();
    Sdlx::Window b = e.getWindow();
    EXPECT_EQ(b.get(), w.get());
    EXPECT_TRUE(b);
    EXPECT_FALSE(b.owns());
    EXPECT_TRUE(w.owns());
    {
        Sdlx::Window c = e.getWindow();
        EXPECT_EQ(c.get(), w.get());
    }
    EXPECT_TRUE(w);
    w.reset();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
    EXPECT_FALSE(e.getWindow());
}

TEST_F(EventWindow, KeyEventGivesItsWindow) {
    Sdlx::Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(Sdlx::Event::Type::KEY_DOWN);
    e->key.windowID = w.getID();
    Sdlx::Window b = e.getWindow();
    EXPECT_EQ(b.get(), w.get());
    EXPECT_FALSE(b.owns());
}

TEST_F(EventWindow, ZeroWindowIdGivesEmptyWindow) {
    Sdlx::Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(Sdlx::Event::Type::WINDOW_SHOWN);
    e->window.windowID = 0;
    EXPECT_FALSE(e.getWindow());
    EXPECT_TRUE(w);
}
