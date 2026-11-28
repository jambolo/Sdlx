// Tests for Timer. These run headless: SDL timers need no subsystem and no window. Every cross-thread wait is bounded
// by a timeout, so a failing test fails instead of hanging.

#include <Sdlx/Timer.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::Timer;

static_assert(!std::is_copy_constructible_v<Timer>);
static_assert(std::is_nothrow_move_constructible_v<Timer>);
static_assert(std::is_nothrow_default_constructible_v<Timer>);
static_assert(!std::is_convertible_v<Timer, bool>);
static_assert(!std::is_convertible_v<Timer::Function, Timer>);

namespace
{

using namespace std::chrono_literals;

// State shared between the test thread and the timer thread
struct State
{
    std::mutex m;
    std::condition_variable cv;
    std::atomic<int> count{0};
    std::atomic<bool> probe{false};
    bool entered = false;
    bool released = false;
    bool done = false;
    SDL_TimerID id = 0;
    std::vector<Uint64> intervals;
    std::thread::id threadId;
    Timer *timer = nullptr;
    std::optional<Timer> *optTimer = nullptr;

    // Counts a call and records its arguments
    void record(SDL_TimerID callId, Uint64 interval)
    {
        {
            std::lock_guard<std::mutex> lock(m);
            ++count;
            id = callId;
            intervals.push_back(interval);
            threadId = std::this_thread::get_id();
        }
        cv.notify_all();
    }

    // Counts a call without recording
    void bump()
    {
        {
            std::lock_guard<std::mutex> lock(m);
            ++count;
        }
        cv.notify_all();
    }

    // Waits up to about 5 seconds for the predicate
    template <typename Pred> bool waitFor(Pred pred)
    {
        std::unique_lock<std::mutex> lock(m);
        return cv.wait_for(lock, 5s, pred);
    }

    bool waitCount(int n)
    {
        return waitFor([&] { return count.load() >= n; });
    }

    bool waitProbe()
    {
        return waitFor([&] { return probe.load(); });
    }
};

// Sets State::probe when the last copy is destroyed
struct Token
{
    explicit Token(std::shared_ptr<State> s) : state(std::move(s)) {}
    Token(Token const &) = delete;
    Token &operator=(Token const &) = delete;

    ~Token()
    {
        {
            std::lock_guard<std::mutex> lock(state->m);
            state->probe = true;
        }
        state->cv.notify_all();
    }

    std::shared_ptr<State> state;
};

std::shared_ptr<Token> makeProbe(std::shared_ptr<State> const &s)
{
    return std::make_shared<Token>(s);
}

// A callable that counts calls and keeps its interval, holding a probe
Timer::Function counter(std::shared_ptr<State> const &st)
{
    return [st, tok = makeProbe(st)](SDL_TimerID, Uint32 interval) -> Uint32 {
        (void)tok;
        st->bump();
        return interval;
    };
}

class TimerTest : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }
};

class TimerLifetime : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }
};

} // namespace

TEST_F(TimerTest, DefaultIsEmpty)
{
    Timer t;
    EXPECT_FALSE(t);
    EXPECT_EQ(t.get(), 0u);
    SDL_ClearError();
    t.reset();
    EXPECT_STREQ(SDL_GetError(), "");
}

TEST_F(TimerTest, EmptyFunctionRefused)
{
    SDL_ClearError();
    Timer a(10, Timer::Function{});
    EXPECT_FALSE(a);
    EXPECT_STRNE(SDL_GetError(), "");

    SDL_ClearError();
    Timer b(Timer::NANOSECONDS, 10, Timer::FunctionNS{});
    EXPECT_FALSE(b);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(TimerTest, MillisecondTimerRepeats)
{
    auto st = std::make_shared<State>();
    Timer t(1, [st](SDL_TimerID id, Uint32 interval) -> Uint32 {
        st->record(id, interval);
        return interval;
    });
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(3));
    std::lock_guard<std::mutex> lock(st->m);
    EXPECT_EQ(st->id, t.get());
    EXPECT_EQ(st->intervals.front(), 1u);
    EXPECT_NE(st->threadId, std::this_thread::get_id());
}

TEST_F(TimerTest, NanosecondTimerRepeats)
{
    auto st = std::make_shared<State>();
    Timer t(Timer::NANOSECONDS, 1000000, [st](SDL_TimerID id, Uint64 interval) -> Uint64 {
        st->record(id, interval);
        return interval;
    });
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(3));
    std::lock_guard<std::mutex> lock(st->m);
    EXPECT_EQ(st->id, t.get());
    EXPECT_EQ(st->intervals.front(), 1000000u);
    EXPECT_NE(st->threadId, std::this_thread::get_id());
}

TEST_F(TimerTest, ReturnValueBecomesNextInterval)
{
    auto st = std::make_shared<State>();
    Timer t(1, [st](SDL_TimerID id, Uint32 interval) -> Uint32 {
        st->record(id, interval);
        return 2;
    });
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(2));
    std::lock_guard<std::mutex> lock(st->m);
    ASSERT_GE(st->intervals.size(), 2u);
    EXPECT_EQ(st->intervals[0], 1u);
    EXPECT_EQ(st->intervals[1], 2u);
}

TEST_F(TimerTest, ReturningZeroStops)
{
    auto st = std::make_shared<State>();
    Timer t(1, [st](SDL_TimerID, Uint32) -> Uint32 {
        st->bump();
        return 0;
    });
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(1));
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), 1);
    EXPECT_TRUE(t);
    SDL_ClearError();
    t.reset();
    EXPECT_STREQ(SDL_GetError(), "");
}

TEST_F(TimerTest, ZeroIntervalReturningZeroRunsOnce)
{
    auto st = std::make_shared<State>();
    Timer t(0, [st](SDL_TimerID, Uint32) -> Uint32 {
        st->bump();
        return 0;
    });
    ASSERT_TRUE(st->waitCount(1));
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), 1);
}

TEST_F(TimerTest, ResetStopsCallsAndDestroysCallable)
{
    auto st = std::make_shared<State>();
    Timer t(1, counter(st));
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(2));
    t.reset();
    EXPECT_FALSE(t);
    ASSERT_TRUE(st->waitProbe());
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);
}

TEST_F(TimerTest, DestructionStopsCallsAndDestroysCallable)
{
    auto st = std::make_shared<State>();
    {
        Timer t(1, counter(st));
        ASSERT_TRUE(t);
        ASSERT_TRUE(st->waitCount(2));
    }
    ASSERT_TRUE(st->waitProbe());
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);

    auto st2 = std::make_shared<State>();
    std::optional<Timer> opt;
    opt.emplace(1, counter(st2));
    ASSERT_TRUE(*opt);
    ASSERT_TRUE(st2->waitCount(2));
    opt.reset();
    ASSERT_TRUE(st2->waitProbe());
    c = st2->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st2->count.load(), c);
}

TEST_F(TimerTest, MoveConstructionKeepsTimerRunning)
{
    auto st = std::make_shared<State>();
    Timer a(1, counter(st));
    ASSERT_TRUE(a);
    ASSERT_TRUE(st->waitCount(1));
    SDL_TimerID id = a.get();
    Timer b(std::move(a));
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(b.get(), id);
    int c = st->count.load();
    ASSERT_TRUE(st->waitCount(c + 2));
}

TEST_F(TimerTest, MoveAssignmentEndsTargetsPreviousTimer)
{
    auto st1 = std::make_shared<State>();
    auto st2 = std::make_shared<State>();
    Timer a(1, counter(st1));
    Timer b(1, counter(st2));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    ASSERT_TRUE(st1->waitCount(1));
    ASSERT_TRUE(st2->waitCount(1));
    b = std::move(a);
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move)
    EXPECT_TRUE(b);
    ASSERT_TRUE(st2->waitProbe());
    int c2 = st2->count.load();
    int c1 = st1->count.load();
    ASSERT_TRUE(st1->waitCount(c1 + 2));
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st2->count.load(), c2);
}

TEST_F(TimerTest, SwapExchangesTimers)
{
    auto st1 = std::make_shared<State>();
    auto st2 = std::make_shared<State>();
    Timer a(1, counter(st1));
    Timer b(1, counter(st2));
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_TimerID ida = a.get();
    SDL_TimerID idb = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), idb);
    EXPECT_EQ(b.get(), ida);
}

TEST_F(TimerTest, ResetFromInsideCallback)
{
    auto st = std::make_shared<State>();
    Timer t(1, [st](SDL_TimerID, Uint32 interval) -> Uint32 {
        Timer *p = nullptr;
        {
            std::lock_guard<std::mutex> lock(st->m);
            p = st->timer;
            st->timer = nullptr;
        }
        if (p == nullptr)
        {
            return interval;
        }
        st->bump();
        p->reset();
        {
            std::lock_guard<std::mutex> lock(st->m);
            st->done = true;
        }
        st->cv.notify_all();
        return interval;
    });
    ASSERT_TRUE(t);
    {
        std::lock_guard<std::mutex> lock(st->m);
        st->timer = &t;
    }
    ASSERT_TRUE(st->waitFor([&] { return st->done; }));
    EXPECT_FALSE(t);
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);
}

TEST_F(TimerTest, DestroyFromInsideCallback)
{
    auto st = std::make_shared<State>();
    std::optional<Timer> opt;
    opt.emplace(1, [st](SDL_TimerID, Uint32 interval) -> Uint32 {
        std::optional<Timer> *p = nullptr;
        {
            std::lock_guard<std::mutex> lock(st->m);
            p = st->optTimer;
            st->optTimer = nullptr;
        }
        if (p == nullptr)
        {
            return interval;
        }
        st->bump();
        p->reset();
        {
            std::lock_guard<std::mutex> lock(st->m);
            st->done = true;
        }
        st->cv.notify_all();
        return interval;
    });
    ASSERT_TRUE(*opt);
    {
        std::lock_guard<std::mutex> lock(st->m);
        st->optTimer = &opt;
    }
    ASSERT_TRUE(st->waitFor([&] { return st->done; }));
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);
}

TEST_F(TimerLifetime, DestroyWhileCallbackRuns)
{
    auto st = std::make_shared<State>();
    std::optional<Timer> opt;
    opt.emplace(1, [st, tok = makeProbe(st)](SDL_TimerID, Uint32) -> Uint32 {
        (void)tok;
        st->bump();
        std::unique_lock<std::mutex> lock(st->m);
        if (!st->entered)
        {
            st->entered = true;
            st->cv.notify_all();
            st->cv.wait_for(lock, 5s, [&] { return st->released; });
        }
        return 1;
    });
    ASSERT_TRUE(*opt);
    ASSERT_TRUE(st->waitFor([&] { return st->entered; }));
    opt.reset();
    EXPECT_FALSE(st->probe.load());
    {
        std::lock_guard<std::mutex> lock(st->m);
        st->released = true;
    }
    st->cv.notify_all();
    ASSERT_TRUE(st->waitProbe());
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);
}

TEST_F(TimerLifetime, QuitWithLiveTimer)
{
    auto st = std::make_shared<State>();
    Timer t(1, counter(st));
    ASSERT_TRUE(t);
    ASSERT_TRUE(st->waitCount(1));
    SDL_Quit();
    EXPECT_FALSE(t);
    EXPECT_EQ(t.get(), 0u);
    int c = st->count.load();
    std::this_thread::sleep_for(100ms);
    EXPECT_EQ(st->count.load(), c);
    SDL_ClearError();
    t.reset();
    EXPECT_STREQ(SDL_GetError(), "");
}
