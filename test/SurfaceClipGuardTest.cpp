#include <Sdlx/Surface.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <type_traits>
#include <utility>

using namespace Sdlx;

static_assert(!std::is_copy_constructible_v<Surface::ClipGuard>, "ClipGuard must not be copyable");
static_assert(!std::is_copy_assignable_v<Surface::ClipGuard>, "ClipGuard must not be copy-assignable");
static_assert(std::is_nothrow_move_constructible_v<Surface::ClipGuard>);
static_assert(std::is_nothrow_move_assignable_v<Surface::ClipGuard>);
static_assert(!std::is_constructible_v<Surface::ClipGuard, Surface &&, SDL_Rect const *>,
              "A temporary Surface must not be guarded");
static_assert(!std::is_constructible_v<Surface::ClipGuard, Surface const &, SDL_Rect const *>,
              "A const Surface must not be guarded");
static_assert(std::is_constructible_v<Surface::ClipGuard, Surface &, SDL_Rect const *>);
static_assert(!std::is_convertible_v<Surface::ClipGuard, bool>, "ClipGuard must not convert to bool implicitly");

namespace {

Surface newSurface() { return Surface(8, 8, SDL_PIXELFORMAT_RGBA32); }

SDL_Rect clipOf(Surface const &s) {
    SDL_Rect r{-1, -1, -1, -1};
    EXPECT_TRUE(s.getClipRect(r));
    return r;
}

SDL_Rect clipOfRaw(SDL_Surface *raw) {
    SDL_Rect r{-1, -1, -1, -1};
    EXPECT_TRUE(SDL_GetSurfaceClipRect(raw, &r));
    return r;
}

void expectRect(SDL_Rect const &expected, SDL_Rect const &actual) {
    EXPECT_EQ(expected.x, actual.x);
    EXPECT_EQ(expected.y, actual.y);
    EXPECT_EQ(expected.w, actual.w);
    EXPECT_EQ(expected.h, actual.h);
}

std::uint8_t redAt(Surface const &s, int x, int y) {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 0;
    EXPECT_TRUE(s.readPixel(x, y, r, g, b, a));
    return r;
}

} // namespace

TEST(SurfaceClipGuardTest, SetsAndRestoresTheClipRect) {
    Surface s = newSurface();
    SDL_Rect before = clipOf(s);
    SDL_Rect rect{2, 2, 4, 4};
    {
        Surface::ClipGuard guard(s, &rect);
        EXPECT_TRUE(guard);
        expectRect(rect, clipOf(s));
    }
    expectRect(before, clipOf(s));
}

TEST(SurfaceClipGuardTest, NullptrSetsTheWholeSurfaceAndRestoresASmallerRect) {
    Surface s = newSurface();
    SDL_Rect small{1, 1, 3, 3};
    ASSERT_TRUE(s.setClipRect(&small));
    {
        Surface::ClipGuard guard(s, nullptr);
        EXPECT_TRUE(guard);
        expectRect(SDL_Rect{0, 0, 8, 8}, clipOf(s));
    }
    expectRect(small, clipOf(s));
}

TEST(SurfaceClipGuardTest, ARectOutsideTheSurfaceLeavesAnEmptyClipRectAndRestores) {
    Surface s = newSurface();
    SDL_Rect before = clipOf(s);
    SDL_Rect outside{100, 100, 4, 4};
    {
        Surface::ClipGuard guard(s, &outside);
        EXPECT_TRUE(guard);
        SDL_Rect inside = clipOf(s);
        EXPECT_TRUE(inside.w <= 0 || inside.h <= 0);
    }
    expectRect(before, clipOf(s));
}

TEST(SurfaceClipGuardTest, ClipsFillingInsideAndRestoresItAfter) {
    Surface s = newSurface();
    std::uint32_t black = s.mapRGBA(0, 0, 0, 255);
    std::uint32_t white = s.mapRGBA(255, 255, 255, 255);
    std::uint32_t gray = s.mapRGBA(128, 128, 128, 255);
    ASSERT_TRUE(s.fillRect(nullptr, black));
    SDL_Rect rect{2, 2, 4, 4};
    {
        Surface::ClipGuard guard(s, &rect);
        ASSERT_TRUE(guard);
        s.fillRect(nullptr, white);
        EXPECT_EQ(redAt(s, 3, 3), 255);
        EXPECT_EQ(redAt(s, 0, 0), 0);
    }
    ASSERT_TRUE(s.fillRect(nullptr, gray));
    EXPECT_EQ(redAt(s, 0, 0), 128);
    EXPECT_EQ(redAt(s, 3, 3), 128);
    EXPECT_EQ(redAt(s, 7, 7), 128);
}

TEST(SurfaceClipGuardTest, NestedGuardsRestoreInLifoOrder) {
    Surface s = newSurface();
    SDL_Rect before = clipOf(s);
    SDL_Rect outerRect{1, 1, 6, 6};
    SDL_Rect innerRect{2, 2, 2, 2};
    {
        Surface::ClipGuard outer(s, &outerRect);
        {
            Surface::ClipGuard inner(s, &innerRect);
            expectRect(innerRect, clipOf(s));
        }
        expectRect(outerRect, clipOf(s));
    }
    expectRect(before, clipOf(s));
}

TEST(SurfaceClipGuardTest, MoveConstructionTransfersTheRestore) {
    Surface s = newSurface();
    SDL_Rect before = clipOf(s);
    SDL_Rect rect{2, 2, 4, 4};
    {
        Surface::ClipGuard source(s, &rect);
        {
            Surface::ClipGuard destination(std::move(source));
            EXPECT_FALSE(source);
            EXPECT_TRUE(destination);
            expectRect(rect, clipOf(s));
        }
        expectRect(before, clipOf(s));
        SDL_Rect other{1, 1, 1, 1};
        ASSERT_TRUE(s.setClipRect(&other));
    }
    // The emptied source must not restore a second time.
    expectRect(SDL_Rect{1, 1, 1, 1}, clipOf(s));
}

TEST(SurfaceClipGuardTest, MoveAssignmentRestoresTheAssignedToGuardFirst) {
    Surface s1 = newSurface();
    Surface s2 = newSurface();
    SDL_Rect small{1, 1, 5, 5};
    ASSERT_TRUE(s2.setClipRect(&small));
    SDL_Rect before1 = clipOf(s1);
    SDL_Rect r1{2, 2, 2, 2};
    SDL_Rect r2{3, 3, 2, 2};
    Surface::ClipGuard g1(s1, &r1);
    Surface::ClipGuard g2(s2, &r2);
    expectRect(r1, clipOf(s1));
    g1 = std::move(g2);
    expectRect(before1, clipOf(s1));
    expectRect(r2, clipOf(s2));
    EXPECT_TRUE(g1);
    EXPECT_FALSE(g2);
    g1.reset();
    expectRect(small, clipOf(s2));
}

TEST(SurfaceClipGuardTest, SelfMoveAssignmentDoesNothing) {
    Surface s = newSurface();
    SDL_Rect rect{2, 2, 4, 4};
    Surface::ClipGuard guard(s, &rect);
    Surface::ClipGuard &alias = guard;
    guard = std::move(alias);
    EXPECT_TRUE(guard);
    expectRect(rect, clipOf(s));
}

TEST(SurfaceClipGuardTest, ResetRestoresAtOnce) {
    Surface s = newSurface();
    SDL_Rect before = clipOf(s);
    SDL_Rect rect{2, 2, 4, 4};
    Surface::ClipGuard guard(s, &rect);
    ASSERT_TRUE(guard);
    guard.reset();
    EXPECT_FALSE(guard);
    expectRect(before, clipOf(s));
}

TEST(SurfaceClipGuardTest, DefaultConstructedIsFalse) {
    Surface::ClipGuard guard;
    EXPECT_FALSE(guard);
    guard.reset();
    EXPECT_FALSE(guard);
}

TEST(SurfaceClipGuardTest, EmptySurfaceGivesAnEmptyGuardAndAnError) {
    Surface s;
    SDL_ClearError();
    SDL_Rect rect{0, 0, 1, 1};
    Surface::ClipGuard guard(s, &rect);
    EXPECT_FALSE(guard);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'surface' is invalid");
}

TEST(SurfaceClipGuardTest, EndingAGuardKeepsTheError) {
    Surface s = newSurface();
    SDL_Rect rect{2, 2, 4, 4};
    {
        Surface::ClipGuard guard(s, &rect);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    {
        Surface::ClipGuard guard(s, &rect);
        SDL_SetError("unchanged");
        guard.reset();
        EXPECT_STREQ(SDL_GetError(), "unchanged");
    }
}

class SurfaceClipGuardLifetime : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(SurfaceClipGuardLifetime, HoldsAShare) {
    SDL_Surface *raw = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr);
    {
        Surface s = Surface::share(raw);
        EXPECT_EQ(raw->refcount, 2);
        SDL_Rect rect{2, 2, 4, 4};
        {
            Surface::ClipGuard guard(s, &rect);
            EXPECT_EQ(raw->refcount, 3);
        }
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroySurface(raw);
}

TEST_F(SurfaceClipGuardLifetime, RestoresAfterTheOwnerIsReset) {
    SDL_Surface *raw = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr);
    SDL_Rect before = clipOfRaw(raw);
    {
        Surface s = Surface::share(raw);
        SDL_Rect rect{2, 2, 4, 4};
        Surface::ClipGuard guard(s, &rect);
        s.reset();
        EXPECT_TRUE(guard);
        expectRect(rect, clipOfRaw(raw));
        guard.reset();
        expectRect(before, clipOfRaw(raw));
    }
    SDL_DestroySurface(raw);
}

TEST_F(SurfaceClipGuardLifetime, GuardOnAFreedBorrowIsFalseAndEndsQuietly) {
    SDL_Surface *raw = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr);
    Surface b = Surface::borrow(raw);
    SDL_Rect rect{2, 2, 4, 4};
    {
        Surface::ClipGuard guard(b, &rect);
        ASSERT_TRUE(guard);
        SDL_DestroySurface(raw);
        EXPECT_FALSE(guard);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(SurfaceClipGuardLifetime, GuardOnAnOwnerAfterQuitIsFalseAndEndsQuietly) {
    {
        Surface s(8, 8, SDL_PIXELFORMAT_RGBA32);
        SDL_Rect rect{2, 2, 4, 4};
        Surface::ClipGuard guard(s, &rect);
        ASSERT_TRUE(guard);
        SDL_Quit();
        EXPECT_FALSE(guard);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
