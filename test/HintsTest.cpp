// Tests for Hints and ScopedHint. These run headless: hints need no subsystem.

#include <Sdlx/Hints.h>

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::HintCallback;
using Sdlx::Hints;
using Sdlx::ScopedHint;

static_assert(noexcept(Hints::get(std::string())), "Hints::get must not throw");
static_assert(!std::is_copy_constructible_v<ScopedHint>, "ScopedHint cannot be copied");
static_assert(std::is_nothrow_move_constructible_v<ScopedHint>, "ScopedHint must move without throwing");
static_assert(std::is_nothrow_default_constructible_v<ScopedHint>, "ScopedHint must be nothrow constructible");
static_assert(!std::is_convertible_v<ScopedHint, bool>, "ScopedHint must convert to bool only explicitly");

namespace {

constexpr char const *TEST_HINT = "SDLX_TEST_HINT_A";
constexpr char const *TEST_HINT_B = "SDLX_TEST_HINT_B";
constexpr char const *INVALID_NAME = "Parameter 'name' is invalid";

// Clears the test hints around each test
class HintsFixture : public ::testing::Test {
  protected:
    void SetUp() override { clear(); }

    void TearDown() override { clear(); }

    static void clear() {
        SDL_ResetHint(TEST_HINT);
        SDL_ResetHint(TEST_HINT_B);
    }
};

class HintsTest : public HintsFixture {};

class ScopedHintTest : public HintsFixture {};

// Tests that quit SDL themselves
class HintsLifetime : public HintsFixture {
  protected:
    void TearDown() override {
        SDL_Quit();
        HintsFixture::TearDown();
    }
};

class ScopedHintLifetime : public HintsLifetime {};

int g_callbackCalls = 0;
std::string g_callbackName;
std::string g_callbackOld;
std::string g_callbackNew;

void SDLCALL recordCallback(void *, char const *name, char const *oldValue, char const *newValue) {
    ++g_callbackCalls;
    g_callbackName = name != nullptr ? name : "";
    g_callbackOld = oldValue != nullptr ? oldValue : "";
    g_callbackNew = newValue != nullptr ? newValue : "";
}

} // namespace

TEST_F(HintsTest, SetAndGet) {
    EXPECT_TRUE(Hints::set(TEST_HINT, "x"));
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("x"));
}

TEST_F(HintsTest, UnsetVersusEmpty) {
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
    EXPECT_TRUE(Hints::set(TEST_HINT, ""));
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>(""));
}

TEST_F(HintsTest, GetBoolean) {
    EXPECT_TRUE(Hints::getBoolean(TEST_HINT, true));
    EXPECT_FALSE(Hints::getBoolean(TEST_HINT, false));
    Hints::set(TEST_HINT, "0");
    EXPECT_FALSE(Hints::getBoolean(TEST_HINT, true));
    Hints::set(TEST_HINT, "false");
    EXPECT_FALSE(Hints::getBoolean(TEST_HINT, true));
    Hints::set(TEST_HINT, "1");
    EXPECT_TRUE(Hints::getBoolean(TEST_HINT, false));
}

TEST_F(HintsTest, Reset) {
    EXPECT_FALSE(Hints::reset(TEST_HINT));
    Hints::set(TEST_HINT, "x");
    EXPECT_TRUE(Hints::reset(TEST_HINT));
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
}

TEST_F(HintsTest, ResetAll) {
    Hints::set(TEST_HINT, "x");
    Hints::set(TEST_HINT_B, "y");
    Hints::resetAll();
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
    EXPECT_EQ(Hints::get(TEST_HINT_B), std::nullopt);
}

TEST_F(HintsTest, EmptyNameRefused) {
    SDL_ClearError();
    EXPECT_FALSE(Hints::set("", "x"));
    EXPECT_STREQ(SDL_GetError(), INVALID_NAME);
    SDL_ClearError();
    EXPECT_FALSE(Hints::set("", "x", Sdlx::Hints::Priority::OVERRIDE));
    EXPECT_STREQ(SDL_GetError(), INVALID_NAME);
    SDL_ClearError();
    EXPECT_FALSE(Hints::reset(""));
    EXPECT_STREQ(SDL_GetError(), INVALID_NAME);
}

TEST_F(HintsTest, LowerPriorityKeepsValue) {
    EXPECT_TRUE(Hints::set(TEST_HINT, "top", Sdlx::Hints::Priority::OVERRIDE));
    EXPECT_FALSE(Hints::set(TEST_HINT, "low", Sdlx::Hints::Priority::NORMAL));
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("top"));
}

TEST_F(HintsLifetime, HintErasedByQuit) {
    ASSERT_TRUE(Hints::set(TEST_HINT, "x"));
    SDL_Quit();
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
}

TEST_F(HintsLifetime, SdlBehavior) {
    ASSERT_TRUE(SDL_SetHintWithPriority(TEST_HINT, "top", SDL_HINT_OVERRIDE));
    EXPECT_FALSE(SDL_SetHintWithPriority(TEST_HINT, "low", SDL_HINT_NORMAL));
    EXPECT_STREQ(SDL_GetHint(TEST_HINT), "top");

    g_callbackCalls = 0;
    ASSERT_TRUE(SDL_AddHintCallback(TEST_HINT, recordCallback, nullptr));
    EXPECT_EQ(g_callbackCalls, 1);
    EXPECT_EQ(g_callbackName, TEST_HINT);
    EXPECT_EQ(g_callbackOld, "top");
    EXPECT_EQ(g_callbackNew, "top");
    SDL_RemoveHintCallback(TEST_HINT, recordCallback, nullptr);
}

TEST_F(ScopedHintTest, EmptyGuard) {
    ScopedHint h;
    EXPECT_FALSE(h);
    h.reset();
    EXPECT_FALSE(h);
}

TEST_F(ScopedHintTest, EmptyNameRefused) {
    SDL_ClearError();
    ScopedHint h("", "x");
    EXPECT_FALSE(h);
    EXPECT_STREQ(SDL_GetError(), INVALID_NAME);
}

TEST_F(ScopedHintTest, RestoresPrevious) {
    Hints::set(TEST_HINT, "old");
    {
        ScopedHint h(TEST_HINT, "new");
        EXPECT_TRUE(h);
        EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("new"));
    }
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("old"));
}

TEST_F(ScopedHintTest, ResetsWhenUnset) {
    {
        ScopedHint h(TEST_HINT, "new");
        EXPECT_TRUE(h);
    }
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
}

TEST_F(ScopedHintTest, LifoNesting) {
    Hints::set(TEST_HINT, "base");
    {
        ScopedHint a(TEST_HINT, "one");
        {
            ScopedHint b(TEST_HINT, "two");
            EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("two"));
        }
        EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("one"));
    }
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("base"));
}

TEST_F(ScopedHintTest, FailedSetRestoresNothing) {
    Hints::set(TEST_HINT, "top", Sdlx::Hints::Priority::OVERRIDE);
    {
        ScopedHint h(TEST_HINT, "low", Sdlx::Hints::Priority::NORMAL);
        EXPECT_FALSE(h);
    }
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("top"));
}

TEST_F(ScopedHintTest, EndingKeepsError) {
    ScopedHint h(TEST_HINT, "new");
    SDL_SetError("kept");
    h.reset();
    EXPECT_STREQ(SDL_GetError(), "kept");
}

TEST_F(ScopedHintTest, Moves) {
    ScopedHint a(TEST_HINT, "new");
    ScopedHint b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
    a.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("new"));

    ScopedHint c(TEST_HINT_B, "other");
    c = std::move(b);
    EXPECT_EQ(Hints::get(TEST_HINT_B), std::nullopt);
    EXPECT_FALSE(b);
    EXPECT_TRUE(c);
    c.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
}

TEST_F(ScopedHintTest, ResetIdempotent) {
    Hints::set(TEST_HINT, "old");
    ScopedHint h(TEST_HINT, "new");
    h.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("old"));
    Hints::set(TEST_HINT, "later");
    h.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("later"));
}

TEST_F(ScopedHintLifetime, GuardAliveAtQuit) {
    ScopedHint h(TEST_HINT, "new");
    ASSERT_TRUE(h);
    SDL_Quit();
    EXPECT_FALSE(h);
    h.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
}

TEST_F(ScopedHintLifetime, EndingAfterQuitLeavesNewSession) {
    Hints::set(TEST_HINT, "old");
    ScopedHint h(TEST_HINT, "new");
    ASSERT_TRUE(h);
    SDL_Quit();
    EXPECT_EQ(Hints::get(TEST_HINT), std::nullopt);
    ASSERT_TRUE(Hints::set(TEST_HINT, "fresh"));
    h.reset();
    EXPECT_EQ(Hints::get(TEST_HINT), std::optional<std::string>("fresh"));
}

static_assert(!std::is_copy_constructible_v<HintCallback>, "HintCallback cannot be copied");
static_assert(std::is_nothrow_move_constructible_v<HintCallback>, "HintCallback must move without throwing");
static_assert(std::is_nothrow_default_constructible_v<HintCallback>, "HintCallback must be nothrow constructible");
static_assert(!std::is_convertible_v<HintCallback, bool>, "HintCallback must convert to bool only explicitly");

namespace {

constexpr char const *TEST_HINT_C = "SDLX_TEST_HINT_C";
constexpr char const *INVALID_FUNCTION = "Parameter 'function' is invalid";

struct HintCall {
    bool oldSet;
    std::string oldValue;
    bool newSet;
    std::string newValue;

    bool operator==(HintCall const &o) const {
        return oldSet == o.oldSet && oldValue == o.oldValue && newSet == o.newSet && newValue == o.newValue;
    }
};

HintCall makeCall(char const *oldValue, char const *newValue) {
    return {oldValue != nullptr, oldValue != nullptr ? oldValue : "", newValue != nullptr,
            newValue != nullptr ? newValue : ""};
}

HintCall call(char const *oldValue, char const *newValue) { return makeCall(oldValue, newValue); }

// Records every call of a hint callable
HintCallback::Function recorder(std::vector<HintCall> &calls) {
    return [&calls](char const *, char const *oldValue, char const *newValue) {
        calls.push_back(makeCall(oldValue, newValue));
    };
}

class HintCallbackFixture : public ::testing::Test {
  protected:
    void SetUp() override { SDL_ResetHint(TEST_HINT_C); }

    void TearDown() override { SDL_ResetHint(TEST_HINT_C); }
};

class HintCallbackTest : public HintCallbackFixture {};

class HintCallbackLifetime : public HintCallbackFixture {
  protected:
    void TearDown() override {
        SDL_Quit();
        HintCallbackFixture::TearDown();
    }
};

} // namespace

TEST_F(HintCallbackTest, EmptyObject) {
    HintCallback c;
    EXPECT_FALSE(c);
    c.reset();
    EXPECT_FALSE(c);
}

TEST_F(HintCallbackTest, EmptyFunctionRefused) {
    SDL_ClearError();
    HintCallback c(TEST_HINT_C, HintCallback::Function());
    EXPECT_FALSE(c);
    EXPECT_STREQ(SDL_GetError(), INVALID_FUNCTION);
}

TEST_F(HintCallbackTest, EmptyNameRefused) {
    std::vector<HintCall> calls;
    SDL_ClearError();
    HintCallback c("", recorder(calls));
    EXPECT_FALSE(c);
    EXPECT_STREQ(SDL_GetError(), INVALID_NAME);
    EXPECT_TRUE(calls.empty());
}

TEST_F(HintCallbackTest, CalledOnceInConstructorUnset) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0], call(nullptr, nullptr));
}

TEST_F(HintCallbackTest, CalledOnceInConstructorWithValue) {
    ASSERT_TRUE(Hints::set(TEST_HINT_C, "current"));
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    ASSERT_EQ(calls.size(), 1u);
    EXPECT_EQ(calls[0], call("current", "current"));
}

TEST_F(HintCallbackTest, SetAndResetValues) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    calls.clear();

    ASSERT_TRUE(Hints::set(TEST_HINT_C, "one"));
    ASSERT_TRUE(Hints::set(TEST_HINT_C, "two"));
    Hints::set(TEST_HINT_C, "two"); // Equal value: no call
    ASSERT_TRUE(Hints::reset(TEST_HINT_C));

    ASSERT_EQ(calls.size(), 3u);
    EXPECT_EQ(calls[0], call(nullptr, "one"));
    EXPECT_EQ(calls[1], call("one", "two"));
    EXPECT_EQ(calls[2], call("two", nullptr));
}

TEST_F(HintCallbackTest, NoCallAfterReset) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    c.reset();
    EXPECT_FALSE(c);
    calls.clear();
    Hints::set(TEST_HINT_C, "x");
    EXPECT_TRUE(calls.empty());
}

TEST_F(HintCallbackTest, RunsOnChangingThread) {
    std::thread::id seen;
    int count = 0;
    HintCallback c(TEST_HINT_C, [&](char const *, char const *, char const *) {
        seen = std::this_thread::get_id();
        ++count;
    });
    ASSERT_TRUE(c);
    EXPECT_EQ(seen, std::this_thread::get_id());

    std::thread::id other;
    std::thread t([&] {
        Hints::set(TEST_HINT_C, "threaded");
        other = std::this_thread::get_id();
    });
    t.join();
    EXPECT_EQ(count, 2);
    EXPECT_EQ(seen, other);
    EXPECT_NE(seen, std::this_thread::get_id());
}

TEST_F(HintCallbackTest, SeesScopedHint) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    calls.clear();
    {
        ScopedHint h(TEST_HINT_C, "scoped");
        ASSERT_TRUE(h);
    }
    ASSERT_EQ(calls.size(), 2u);
    EXPECT_EQ(calls[0], call(nullptr, "scoped"));
    EXPECT_EQ(calls[1], call("scoped", nullptr));
}

TEST_F(HintCallbackTest, Moves) {
    std::vector<HintCall> calls;
    HintCallback a(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(a);
    HintCallback b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
    a.reset();
    calls.clear();
    Hints::set(TEST_HINT_C, "moved");
    EXPECT_EQ(calls.size(), 1u);

    HintCallback d;
    d = std::move(b);
    EXPECT_FALSE(b);
    EXPECT_TRUE(d);
    Hints::set(TEST_HINT_C, "moved again");
    EXPECT_EQ(calls.size(), 2u);
}

TEST_F(HintCallbackTest, ResetIdempotent) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    c.reset();
    c.reset();
    EXPECT_FALSE(c);
}

TEST_F(HintCallbackTest, CallableResetsItself) {
    HintCallback c;
    int count = 0;
    c = HintCallback(TEST_HINT_C, [&](char const *, char const *, char const *) {
        ++count;
        c.reset();
    });
    // The constructor call ran before the assignment, so c is still registered
    ASSERT_TRUE(c);
    Hints::set(TEST_HINT_C, "a");
    EXPECT_FALSE(c);
    Hints::set(TEST_HINT_C, "b");
    EXPECT_EQ(count, 2);
}

TEST_F(HintCallbackLifetime, DeadAfterQuit) {
    std::vector<HintCall> calls;
    HintCallback c(TEST_HINT_C, recorder(calls));
    ASSERT_TRUE(c);
    SDL_Quit();
    EXPECT_FALSE(c);
    calls.clear();
    ASSERT_TRUE(Hints::set(TEST_HINT_C, "later"));
    EXPECT_TRUE(calls.empty());
    c.reset();
    EXPECT_FALSE(c);
}
