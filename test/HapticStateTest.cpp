// Tests the internal HapticState bookkeeping; runs headless.

#include "HapticState.h"

#include "Lifetime.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <vector>

namespace
{

// Initializes the haptic subsystem for each test and quits SDL afterwards.
class HapticState : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        if (!SDL_InitSubSystem(SDL_INIT_HAPTIC))
            GTEST_SKIP() << SDL_GetError();
    }
    void TearDown() override
    {
        SDL_Quit();
    }
    int local = 0;
    SDL_Haptic *fake = reinterpret_cast<SDL_Haptic *>(&local); // never passed to SDL
};

TEST_F(HapticState, LiveReturnsHaptic)
{
    Sdlx::detail::HapticState state;
    state.session = Sdlx::detail::currentSession();
    ASSERT_NE(state.session, 0u);
    state.haptic = fake;
    EXPECT_EQ(state.live(), fake);
}

TEST_F(HapticState, NullHapticReadsNull)
{
    Sdlx::detail::HapticState state;
    state.session = Sdlx::detail::currentSession();
    ASSERT_NE(state.session, 0u);
    state.haptic = nullptr;
    EXPECT_EQ(state.live(), nullptr);
}

TEST_F(HapticState, TrackAndUntrack)
{
    Sdlx::detail::HapticState state;
    state.session = Sdlx::detail::currentSession();
    ASSERT_NE(state.session, 0u);
    state.track(0);
    state.track(1);
    EXPECT_TRUE(state.untrack(0));
    EXPECT_FALSE(state.untrack(0));
    EXPECT_EQ(state.effects, std::vector<SDL_HapticEffectID>{1});
}

TEST_F(HapticState, CloseReturnsEffects)
{
    Sdlx::detail::HapticState state;
    state.session = Sdlx::detail::currentSession();
    ASSERT_NE(state.session, 0u);
    state.haptic = fake;
    state.track(0);
    state.track(1);
    state.untrack(0);
    EXPECT_EQ(state.close(), std::vector<SDL_HapticEffectID>{1});
    EXPECT_EQ(state.live(), nullptr);
    EXPECT_EQ(state.haptic, nullptr);
    EXPECT_TRUE(state.effects.empty());
}

TEST_F(HapticState, LiveIsNullAfterQuit)
{
    Sdlx::detail::HapticState state;
    state.session = Sdlx::detail::currentSession();
    ASSERT_NE(state.session, 0u);
    state.haptic = fake;
    SDL_Quit();
    EXPECT_EQ(state.live(), nullptr);
}

} // namespace
