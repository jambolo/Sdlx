// Tests for Sdlx::Subsystem. Headless: only SDL_INIT_EVENTS is brought up (plus failing-video tests). Every test
// leaves SDL fully quit, so the executable also passes when run as a single process.

#include <SDL3/SDL.h>

#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <utility>

static_assert(std::is_copy_constructible_v<Sdlx::Subsystem> && std::is_nothrow_move_constructible_v<Sdlx::Subsystem>);

namespace
{
// A static Subsystem: made stale by the fixture's SDL_Quit, then destroyed at process exit without crashing.
Sdlx::Subsystem g_exitSubsystem;
} // namespace

class SubsystemTest : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

class SubsystemLifetime : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(SubsystemTest, DefaultIsEmpty)
{
    Sdlx::Subsystem s;
    EXPECT_FALSE(s);
    EXPECT_EQ(s.flags(), 0u);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, ZeroFlagsIsEmpty)
{
    Sdlx::Subsystem s(0);
    EXPECT_FALSE(s);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, EventsHeldForScope)
{
    {
        Sdlx::Subsystem s(SDL_INIT_EVENTS);
        EXPECT_TRUE(s);
        EXPECT_EQ(s.flags(), SDL_INIT_EVENTS);
        EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    }
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, CopiesShare)
{
    Sdlx::Subsystem original(SDL_INIT_EVENTS);
    Sdlx::Subsystem copy(original);
    original.reset();
    EXPECT_FALSE(original);
    EXPECT_TRUE(copy);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    copy.reset();
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, CopyAssignmentShares)
{
    Sdlx::Subsystem source(SDL_INIT_EVENTS);
    Sdlx::Subsystem target;
    target = source;
    EXPECT_TRUE(target);
    source.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    target.reset();
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, MoveLeavesSourceEmpty)
{
    Sdlx::Subsystem source(SDL_INIT_EVENTS);
    Sdlx::Subsystem moved(std::move(source));
    EXPECT_FALSE(source); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(source.flags(), 0u);
    EXPECT_TRUE(moved);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    Sdlx::Subsystem assigned;
    assigned = std::move(moved);
    EXPECT_FALSE(moved); // NOLINT(bugprone-use-after-move)
    EXPECT_EQ(moved.flags(), 0u);
    EXPECT_TRUE(assigned);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SubsystemTest, SwapExchanges)
{
    Sdlx::Subsystem a(SDL_INIT_EVENTS);
    Sdlx::Subsystem b;
    a.swap(b);
    EXPECT_FALSE(a);
    EXPECT_TRUE(b);
    EXPECT_EQ(b.flags(), SDL_INIT_EVENTS);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SubsystemTest, InvalidBitIsEmptyWithError)
{
    SDL_ClearError();
    Sdlx::Subsystem s(SDL_INIT_EVENTS | 0x40000000u);
    EXPECT_FALSE(s);
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, FailingVideoIsEmptyWithError)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    SDL_ClearError();
    Sdlx::Subsystem s(SDL_INIT_VIDEO);
    EXPECT_FALSE(s);
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(SubsystemTest, WasInitMatchesSdl)
{
    EXPECT_EQ(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), SDL_WasInit(SDL_INIT_EVENTS));
    EXPECT_EQ(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), 0u);
    {
        Sdlx::Subsystem s(SDL_INIT_EVENTS);
        EXPECT_EQ(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), SDL_WasInit(SDL_INIT_EVENTS));
        EXPECT_NE(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), 0u);
    }
    EXPECT_EQ(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), SDL_WasInit(SDL_INIT_EVENTS));
    EXPECT_EQ(Sdlx::Subsystem::wasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(SubsystemLifetime, QuitMakesHoldsStale)
{
    Sdlx::Subsystem old(SDL_INIT_EVENTS);
    SDL_Quit();
    EXPECT_FALSE(old);
    EXPECT_EQ(old.flags(), 0u);

    Sdlx::Subsystem copy(old);
    EXPECT_FALSE(copy);

    Sdlx::Subsystem fresh(SDL_INIT_EVENTS);
    EXPECT_TRUE(fresh);

    old.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    {
        Sdlx::Subsystem gone(std::move(copy));
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    fresh.reset();
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

// g_exitSubsystem is stale after TearDown and is destroyed at process exit; that must not crash.
TEST_F(SubsystemLifetime, StaticSubsystemSurvivesExit)
{
    g_exitSubsystem = Sdlx::Subsystem(SDL_INIT_EVENTS);
    EXPECT_TRUE(g_exitSubsystem);
}
