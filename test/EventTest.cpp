// Tests for Event. These run headless: they use only the events subsystem and its queue, and a software renderer that
// draws to an in-memory surface.

#include <Sdlx/Event.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <type_traits>

using Sdlx::Event;

static_assert(std::is_trivially_copyable_v<Event>, "Event must be a plain value");
static_assert(std::is_nothrow_default_constructible_v<Event>, "Event must be nothrow constructible");
static_assert(!std::is_convertible_v<std::uint32_t, Event>, "Creating an event from a type must be explicit");
static_assert(!std::is_convertible_v<SDL_Event, Event>, "Wrapping an SDL_Event must be explicit");
static_assert(!std::is_convertible_v<Event, SDL_Event>, "Event must not convert implicitly");

// These need no events subsystem.

TEST(EventTest, DefaultIsZero) {
    Event e;
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_FIRST));
    EXPECT_EQ(e.timestamp(), 0u);
    EXPECT_EQ(e->common.reserved, 0u);
}

TEST(EventTest, CreatesAnEventOfAType) {
    Event e(SDL_EVENT_QUIT);
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_QUIT));
    EXPECT_EQ(e->type, static_cast<std::uint32_t>(SDL_EVENT_QUIT));
    EXPECT_EQ(e.timestamp(), 0u);
}

TEST(EventTest, CopiesAnSDLEvent) {
    SDL_Event raw{};
    raw.type = SDL_EVENT_KEY_DOWN;
    raw.key.key = SDLK_A;
    Event e(raw);
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_KEY_DOWN));
    EXPECT_EQ(e->key.key, SDLK_A);
    EXPECT_NE(e.get(), &raw);
}

TEST(EventTest, CopiesAreIndependent) {
    Event a(SDL_EVENT_KEY_DOWN);
    a->key.key = SDLK_A;
    Event b = a;
    b->key.key = SDLK_B;
    EXPECT_EQ(a->key.key, SDLK_A);
    EXPECT_EQ(b->key.key, SDLK_B);
}

TEST(EventTest, Description) {
    Event e(SDL_EVENT_QUIT);
    std::string const description = e.getDescription();
    EXPECT_NE(description.find("SDL_EVENT_QUIT"), std::string::npos) << description;
}

TEST(EventTest, NoWindow) {
    Event e(SDL_EVENT_QUIT);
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
    Event sent(SDL_EVENT_USER);
    sent->user.code = 42;
    EXPECT_TRUE(sent.push());
    EXPECT_NE(sent.timestamp(), 0u); // push sets a missing timestamp

    Event received;
    ASSERT_TRUE(received.poll());
    EXPECT_EQ(received.type(), static_cast<std::uint32_t>(SDL_EVENT_USER));
    EXPECT_EQ(received->user.code, 42);
    EXPECT_EQ(received.timestamp(), sent.timestamp());
}

TEST_F(EventWithQueueTest, PollWithoutAnEventLeavesItUnchanged) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event e(SDL_EVENT_USER);
    e->user.code = 7;
    EXPECT_FALSE(e.poll());
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_USER));
    EXPECT_EQ(e->user.code, 7);
}

TEST_F(EventWithQueueTest, Wait) {
    Event sent(SDL_EVENT_USER);
    ASSERT_TRUE(sent.push());
    Event received;
    EXPECT_TRUE(received.wait());
    EXPECT_EQ(received.type(), static_cast<std::uint32_t>(SDL_EVENT_USER));
}

TEST_F(EventWithQueueTest, WaitTimeout) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event e;
    EXPECT_FALSE(e.waitTimeout(0));
    Event sent(SDL_EVENT_USER);
    ASSERT_TRUE(sent.push());
    EXPECT_TRUE(e.waitTimeout(100));
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_USER));
}

TEST_F(EventWithQueueTest, HasAndFlush) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));
    Event e(SDL_EVENT_USER);
    ASSERT_TRUE(e.push());
    EXPECT_TRUE(Event::has(SDL_EVENT_USER));
    EXPECT_TRUE(Event::has(SDL_EVENT_USER, SDL_EVENT_LAST));
    EXPECT_FALSE(Event::has(SDL_EVENT_QUIT));
    Event::flush(SDL_EVENT_USER);
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));

    ASSERT_TRUE(e.push());
    Event::flush(SDL_EVENT_USER, SDL_EVENT_LAST);
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));
}

TEST_F(EventWithQueueTest, Peep) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_Event events[2]{};
    events[0].type = SDL_EVENT_USER;
    events[1].type = SDL_EVENT_USER;
    EXPECT_EQ(Event::peep(events, 2, SDL_ADDEVENT, 0, 0), 2);
    EXPECT_EQ(Event::peep(nullptr, 0, SDL_PEEKEVENT, SDL_EVENT_USER, SDL_EVENT_USER), 2);
    SDL_Event taken[2]{};
    EXPECT_EQ(Event::peep(taken, 2, SDL_GETEVENT, SDL_EVENT_USER, SDL_EVENT_USER), 2);
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));
}

TEST_F(EventWithQueueTest, DisablingATypeRemovesItsEvents) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    EXPECT_TRUE(Event::isEnabled(SDL_EVENT_USER));
    Event e(SDL_EVENT_USER);
    ASSERT_TRUE(e.push());
    Event::setEnabled(SDL_EVENT_USER, false);
    EXPECT_FALSE(Event::isEnabled(SDL_EVENT_USER));
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));

    // Disabling stops only SDL's own events. Pushed events are still queued.
    EXPECT_TRUE(e.push());
    EXPECT_TRUE(Event::has(SDL_EVENT_USER));
    Event::setEnabled(SDL_EVENT_USER, true);
    EXPECT_TRUE(Event::isEnabled(SDL_EVENT_USER));
}

TEST_F(EventWithQueueTest, FailedWaitLeavesItUnchanged) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event e(SDL_EVENT_USER);
    e->user.code = 7;
    EXPECT_FALSE(e.waitTimeout(0));
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_USER));
    EXPECT_EQ(e->user.code, 7);
}

TEST_F(EventWithQueueTest, RegisteredEvents) {
    std::uint32_t const type = Event::registerEvents(2);
    ASSERT_NE(type, 0u);
    EXPECT_GE(type, static_cast<std::uint32_t>(SDL_EVENT_USER));
    Event sent(type + 1);
    ASSERT_TRUE(sent.push());
    Event received;
    ASSERT_TRUE(received.poll());
    EXPECT_EQ(received.type(), type + 1);
}

TEST_F(EventWithQueueTest, Filter) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    int count = 0;
    Event::setFilter(countAndDropUser, &count);
    SDL_EventFilter filter = nullptr;
    void *userdata = nullptr;
    EXPECT_TRUE(Event::getFilter(filter, userdata));
    EXPECT_EQ(filter, &countAndDropUser);
    EXPECT_EQ(userdata, &count);

    Event user(SDL_EVENT_USER);
    EXPECT_FALSE(user.push());
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));
    Event quit(SDL_EVENT_QUIT);
    EXPECT_TRUE(quit.push());
    EXPECT_TRUE(Event::has(SDL_EVENT_QUIT));
    EXPECT_EQ(count, 2);

    Event::setFilter(nullptr, nullptr);
    EXPECT_FALSE(Event::getFilter(filter, userdata));
}

TEST_F(EventWithQueueTest, Watch) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    int count = 0;
    ASSERT_TRUE(Event::addWatch(countAndDropUser, &count));
    Event user(SDL_EVENT_USER);
    EXPECT_TRUE(user.push()); // a watch can't drop events
    EXPECT_TRUE(Event::has(SDL_EVENT_USER));
    EXPECT_EQ(count, 1);
    Event::removeWatch(countAndDropUser, &count);
    EXPECT_TRUE(user.push());
    EXPECT_EQ(count, 1);
}

TEST_F(EventWithQueueTest, FilterQueue) {
    Event::flush(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    Event user(SDL_EVENT_USER);
    Event quit(SDL_EVENT_QUIT);
    ASSERT_TRUE(user.push());
    ASSERT_TRUE(quit.push());
    int count = 0;
    Event::filterQueue(countAndDropUser, &count);
    EXPECT_EQ(count, 2);
    EXPECT_FALSE(Event::has(SDL_EVENT_USER));
    EXPECT_TRUE(Event::has(SDL_EVENT_QUIT));
}

TEST_F(EventWithQueueTest, RendererConvertsAnEvent) {
    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(target);
    Sdlx::Renderer renderer(target);
    ASSERT_TRUE(renderer);
    Event e(SDL_EVENT_QUIT);
    EXPECT_TRUE(renderer.convertEventToRenderCoordinates(e));
    EXPECT_EQ(e.type(), static_cast<std::uint32_t>(SDL_EVENT_QUIT));
}

namespace {

// Initializes video with the dummy driver for each test, and quits SDL afterwards
class EventWindow : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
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
    Sdlx::Window w("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(SDL_EVENT_WINDOW_SHOWN);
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
    Sdlx::Window w("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(SDL_EVENT_KEY_DOWN);
    e->key.windowID = w.getID();
    Sdlx::Window b = e.getWindow();
    EXPECT_EQ(b.get(), w.get());
    EXPECT_FALSE(b.owns());
}

TEST_F(EventWindow, ZeroWindowIdGivesEmptyWindow) {
    Sdlx::Window w("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(w) << SDL_GetError();
    Event e(SDL_EVENT_WINDOW_SHOWN);
    e->window.windowID = 0;
    EXPECT_FALSE(e.getWindow());
    EXPECT_TRUE(w);
}
