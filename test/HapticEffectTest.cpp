// Tests HapticEffect; runs headless and never opens a haptic device.

#include <Sdlx/Haptic.h>

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

static_assert(!std::is_copy_constructible_v<Sdlx::HapticEffect>);
static_assert(!std::is_copy_assignable_v<Sdlx::HapticEffect>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::HapticEffect>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::HapticEffect>);
static_assert(std::is_nothrow_default_constructible_v<Sdlx::HapticEffect>);
static_assert(!std::is_convertible_v<Sdlx::HapticEffect, bool>);

namespace
{

// Initializes the haptic subsystem for each test and quits SDL afterwards.
class HapticEffectTest : public ::testing::Test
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
};

// Returns a constant effect.
SDL_HapticEffect constantEffect()
{
    SDL_HapticEffect e;
    SDL_zero(e);
    e.type = SDL_HAPTIC_CONSTANT;
    e.constant.length = 100;
    return e;
}

TEST_F(HapticEffectTest, DefaultIsEmpty)
{
    Sdlx::HapticEffect e;
    EXPECT_EQ(e.get(), -1);
    EXPECT_FALSE(e);
    EXPECT_FALSE(e.getHaptic());
    EXPECT_EQ(e.release(), -1);
    e.reset();
    EXPECT_EQ(e.get(), -1);
}

TEST_F(HapticEffectTest, EmptyOperationsFail)
{
    Sdlx::HapticEffect e;
    SDL_HapticEffect const effect = constantEffect();

    SDL_ClearError();
    EXPECT_FALSE(e.update(effect));
    EXPECT_STREQ(SDL_GetError(), "Haptic: Invalid effect identifier.");

    SDL_ClearError();
    EXPECT_FALSE(e.run());
    EXPECT_STREQ(SDL_GetError(), "Haptic: Invalid effect identifier.");

    SDL_ClearError();
    EXPECT_FALSE(e.run(SDL_HAPTIC_INFINITY));
    EXPECT_STREQ(SDL_GetError(), "Haptic: Invalid effect identifier.");

    SDL_ClearError();
    EXPECT_FALSE(e.stop());
    EXPECT_STREQ(SDL_GetError(), "Haptic: Invalid effect identifier.");

    SDL_ClearError();
    EXPECT_FALSE(e.getStatus());
    EXPECT_STREQ(SDL_GetError(), "Haptic: Invalid effect identifier.");
}

TEST_F(HapticEffectTest, EmptyHapticRefused)
{
    SDL_ClearError();
    Sdlx::HapticEffect e(Sdlx::Haptic(), constantEffect());
    EXPECT_FALSE(e);
    EXPECT_EQ(e.get(), -1);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'haptic' is invalid");
}

TEST_F(HapticEffectTest, BorrowedHapticRefused)
{
    int local = 0;
    SDL_Haptic *fake = reinterpret_cast<SDL_Haptic *>(&local);
    Sdlx::Haptic b = Sdlx::Haptic::borrow(fake);
    ASSERT_TRUE(b);

    SDL_ClearError();
    Sdlx::HapticEffect e(b, constantEffect());
    EXPECT_FALSE(e);
    EXPECT_STREQ(SDL_GetError(), "The haptic effect needs an owned, open haptic device");
}

TEST_F(HapticEffectTest, MoveAndSwapEmpty)
{
    Sdlx::HapticEffect a;
    Sdlx::HapticEffect b(std::move(a));
    EXPECT_EQ(b.get(), -1);
    EXPECT_EQ(a.get(), -1);

    Sdlx::HapticEffect c;
    c = std::move(b);
    EXPECT_EQ(c.get(), -1);
    EXPECT_EQ(b.get(), -1);

    c.swap(a);
    EXPECT_EQ(c.get(), -1);
    EXPECT_EQ(a.get(), -1);
}

TEST_F(HapticEffectTest, StateDoesNotSurviveQuit)
{
    Sdlx::HapticEffect e;
    SDL_Quit();
    e.reset();
    EXPECT_EQ(e.get(), -1);
}

} // namespace
