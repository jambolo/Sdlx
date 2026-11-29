// Tests for Log and LogOutput. These run headless: they use only SDL's log.

#include <Sdlx/Log.h>

#include <gtest/gtest.h>

#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::Log;
using Sdlx::LogOutput;

static_assert(!std::is_copy_constructible_v<LogOutput>, "LogOutput cannot be copied");
static_assert(std::is_nothrow_move_constructible_v<LogOutput>, "LogOutput must move without throwing");
static_assert(std::is_nothrow_default_constructible_v<LogOutput>, "LogOutput must be nothrow constructible");
static_assert(!std::is_convertible_v<LogOutput, bool>, "LogOutput must convert to bool only explicitly");

namespace
{

constexpr int TEST_CATEGORY = SDL_LOG_CATEGORY_CUSTOM + 42;

struct Record
{
    int category;
    SDL_LogPriority priority;
    std::string text;
    std::thread::id thread;
};

// Collects the messages of TEST_CATEGORY (SDL's own messages are ignored)
struct Recorder
{
    std::vector<Record> records;

    LogOutput::Function function()
    {
        return [this](int category, SDL_LogPriority priority, char const *message) {
            if (category == TEST_CATEGORY)
            {
                records.push_back({category, priority, message, std::this_thread::get_id()});
            }
        };
    }
};

bool isDefaultPair()
{
    SDL_LogOutputFunction function = nullptr;
    void *userdata = &function;
    SDL_GetLogOutputFunction(&function, &userdata);
    return function == SDL_GetDefaultLogOutputFunction() && userdata == nullptr;
}

// Lets every priority through for TEST_CATEGORY, and restores the defaults afterwards
class LogOutputTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        Log::resetPriorities();
        Log::setPriority(TEST_CATEGORY, SDL_LOG_PRIORITY_TRACE);
    }

    void TearDown() override
    {
        Log::resetPriorities();
    }
};

} // namespace

TEST(LogTest, PriorityRoundTrip)
{
    Log::resetPriorities();
    Log::setPriority(TEST_CATEGORY, SDL_LOG_PRIORITY_DEBUG);
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY), SDL_LOG_PRIORITY_DEBUG);
    Log::setPriority(TEST_CATEGORY, SDL_LOG_PRIORITY_CRITICAL);
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY), SDL_LOG_PRIORITY_CRITICAL);
    Log::resetPriorities();
}

TEST(LogTest, SetPrioritiesSetsEveryCategory)
{
    Log::resetPriorities();
    Log::setPriorities(SDL_LOG_PRIORITY_WARN);
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY), SDL_LOG_PRIORITY_WARN);
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY + 1), SDL_LOG_PRIORITY_WARN);
    Log::resetPriorities();
}

TEST(LogTest, ResetPrioritiesReturnsToTheBaseline)
{
    Log::resetPriorities();
    SDL_LogPriority baseline = Log::getPriority(TEST_CATEGORY);
    Log::setPriorities(baseline == SDL_LOG_PRIORITY_TRACE ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_TRACE);
    EXPECT_NE(Log::getPriority(TEST_CATEGORY), baseline);
    Log::resetPriorities();
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY), baseline);
}

TEST(LogTest, PriorityPrefixRefusesInvalidPriorities)
{
    EXPECT_FALSE(Log::setPriorityPrefix(SDL_LOG_PRIORITY_INVALID, "x"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'priority' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(Log::setPriorityPrefix(SDL_LOG_PRIORITY_COUNT, "x"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'priority' is invalid");
}

TEST(LogTest, PriorityPrefixAcceptsAValidPriority)
{
    EXPECT_TRUE(Log::setPriorityPrefix(SDL_LOG_PRIORITY_WARN, "warning: ")) << SDL_GetError();
    EXPECT_TRUE(Log::setPriorityPrefix(SDL_LOG_PRIORITY_WARN, ""));
    SDL_Quit();
}

TEST_F(LogOutputTest, DefaultIsEmpty)
{
    LogOutput o;
    EXPECT_FALSE(o);
    SDL_SetError("unchanged");
    o.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(LogOutputTest, RefusesAnEmptyFunction)
{
    LogOutput o{LogOutput::Function()};
    EXPECT_FALSE(o);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'function' is invalid");
}

TEST_F(LogOutputTest, ReceivesMessages)
{
    Recorder r;
    LogOutput o(r.function());
    EXPECT_TRUE(o);
    Log::message(TEST_CATEGORY, SDL_LOG_PRIORITY_WARN, "hello");
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].category, TEST_CATEGORY);
    EXPECT_EQ(r.records[0].priority, SDL_LOG_PRIORITY_WARN);
    EXPECT_EQ(r.records[0].text, "hello");
}

TEST_F(LogOutputTest, NamedFunctionsUseTheirPriorities)
{
    Recorder r;
    LogOutput o(r.function());
    Log::trace(TEST_CATEGORY, "a");
    Log::verbose(TEST_CATEGORY, "b");
    Log::debug(TEST_CATEGORY, "c");
    Log::info(TEST_CATEGORY, "d");
    Log::warn(TEST_CATEGORY, "e");
    Log::error(TEST_CATEGORY, "f");
    Log::critical(TEST_CATEGORY, "g");
    ASSERT_EQ(r.records.size(), 7u);
    SDL_LogPriority const expected[] = {SDL_LOG_PRIORITY_TRACE,   SDL_LOG_PRIORITY_VERBOSE, SDL_LOG_PRIORITY_DEBUG,
                                        SDL_LOG_PRIORITY_INFO,    SDL_LOG_PRIORITY_WARN,    SDL_LOG_PRIORITY_ERROR,
                                        SDL_LOG_PRIORITY_CRITICAL};
    char const *const texts[] = {"a", "b", "c", "d", "e", "f", "g"};
    for (size_t i = 0; i < 7; ++i)
    {
        EXPECT_EQ(r.records[i].priority, expected[i]) << i;
        EXPECT_EQ(r.records[i].text, texts[i]) << i;
        EXPECT_EQ(r.records[i].category, TEST_CATEGORY) << i;
    }
}

TEST_F(LogOutputTest, DropsOneTrailingNewline)
{
    Recorder r;
    LogOutput o(r.function());
    Log::info(TEST_CATEGORY, "line\n");
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].text, "line");
}

TEST_F(LogOutputTest, DoesNotFormat)
{
    Recorder r;
    LogOutput o(r.function());
    Log::info(TEST_CATEGORY, "100%s %d");
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].text, "100%s %d");
}

TEST_F(LogOutputTest, FiltersByPriority)
{
    Recorder r;
    LogOutput o(r.function());
    Log::setPriority(TEST_CATEGORY, SDL_LOG_PRIORITY_WARN);
    Log::info(TEST_CATEGORY, "dropped");
    Log::warn(TEST_CATEGORY, "kept");
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].text, "kept");
}

TEST_F(LogOutputTest, EndingRestoresTheInitialPair)
{
    {
        Recorder r;
        LogOutput o(r.function());
        EXPECT_FALSE(isDefaultPair());
    }
    EXPECT_TRUE(isDefaultPair());
}

TEST_F(LogOutputTest, NestedEndingRestoresTheOuter)
{
    Recorder a;
    Recorder b;
    LogOutput outer(a.function());
    {
        LogOutput inner(b.function());
        Log::info(TEST_CATEGORY, "one");
        EXPECT_EQ(a.records.size(), 0u);
        EXPECT_EQ(b.records.size(), 1u);
    }
    Log::info(TEST_CATEGORY, "two");
    EXPECT_EQ(a.records.size(), 1u);
    EXPECT_EQ(b.records.size(), 1u);
}

TEST_F(LogOutputTest, EndingTheOuterFirstRestoresTheDefault)
{
    Recorder a;
    Recorder b;
    LogOutput outer(a.function());
    LogOutput inner(b.function());
    outer.reset();
    inner.reset();
    EXPECT_TRUE(isDefaultPair());
}

TEST_F(LogOutputTest, Moves)
{
    Recorder r;
    LogOutput a(r.function());
    LogOutput b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
    a.reset();
    Log::info(TEST_CATEGORY, "x");
    EXPECT_EQ(r.records.size(), 1u);

    LogOutput c;
    c = std::move(b);
    EXPECT_FALSE(b);
    EXPECT_TRUE(c);
    Log::info(TEST_CATEGORY, "y");
    EXPECT_EQ(r.records.size(), 2u);
}

TEST_F(LogOutputTest, MoveAssignmentEndsTheTargetFirst)
{
    Recorder ra;
    Recorder rb;
    LogOutput a(ra.function());
    LogOutput b(rb.function());
    // b is current, replacing a. Assigning a over b ends b first (restoring a), then holds a's registration.
    b = std::move(a);
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
    Log::info(TEST_CATEGORY, "z");
    EXPECT_EQ(ra.records.size(), 1u);
    EXPECT_EQ(rb.records.size(), 0u);
}

TEST_F(LogOutputTest, ResetIsIdempotent)
{
    Recorder r;
    LogOutput o(r.function());
    o.reset();
    EXPECT_FALSE(o);
    o.reset();
    EXPECT_FALSE(o);
    EXPECT_TRUE(isDefaultPair());
}

TEST_F(LogOutputTest, RunsOnTheLoggingThread)
{
    Recorder r;
    LogOutput o(r.function());
    std::thread::id id;
    std::thread t([&id] {
        id = std::this_thread::get_id();
        Log::info(TEST_CATEGORY, "thread");
    });
    t.join();
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].thread, id);
    EXPECT_NE(r.records[0].thread, std::this_thread::get_id());
}

TEST(LogLifetime, QuitResetsPriorities)
{
    Log::resetPriorities();
    SDL_LogPriority baseline = Log::getPriority(TEST_CATEGORY);
    Log::setPriority(TEST_CATEGORY,
                     baseline == SDL_LOG_PRIORITY_TRACE ? SDL_LOG_PRIORITY_WARN : SDL_LOG_PRIORITY_TRACE);
    SDL_Quit();
    EXPECT_EQ(Log::getPriority(TEST_CATEGORY), baseline);
}

TEST(LogOutputLifetime, SurvivesQuit)
{
    Log::resetPriorities();
    Recorder r;
    LogOutput o(r.function());
    SDL_Quit();
    Log::critical(TEST_CATEGORY, "after quit");
    EXPECT_TRUE(o);
    ASSERT_EQ(r.records.size(), 1u);
    EXPECT_EQ(r.records[0].text, "after quit");
    o.reset();
    EXPECT_TRUE(isDefaultPair());
    Log::resetPriorities();
}
