// Tests for Cursor. These run headless: the tests that need the mouse use SDL's dummy video driver, which has no
// display. It has no cursors of its own, so SDL makes generic ones, and it has no system cursors. If the driver isn't
// available, those tests are skipped.
//
// A test can tell whether a cursor was destroyed by trying to set it: SDL checks the pointer against its live cursors
// without dereferencing it, and fails for a destroyed one.

#include <Sdlx/Cursor.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <type_traits>
#include <utility>

using Sdlx::Cursor;
using Sdlx::Surface;

static_assert(!std::is_copy_constructible_v<Cursor>, "Cursor must not be copyable");
static_assert(!std::is_copy_assignable_v<Cursor>, "Cursor must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<Cursor>, "Cursor must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Cursor>, "Cursor must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Cursor>, "Cursor must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Cursor *, Cursor>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<SDL_SystemCursor, Cursor>, "Creating a cursor must be explicit");
static_assert(!std::is_convertible_v<Cursor, bool>, "operator bool must be explicit");
static_assert(noexcept(Cursor::borrow(nullptr)));
static_assert(std::is_same_v<decltype(Cursor::getCurrent()), Cursor>);
static_assert(std::is_same_v<decltype(Cursor::getDefault()), Cursor>);

// These need no video subsystem.

TEST(CursorTest, DefaultOwnsNothing) {
    Cursor c;
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c);
    EXPECT_EQ(c.release(), nullptr);
    EXPECT_FALSE(c.isCurrent());
}

TEST(CursorTest, SetFailsWithoutACursor) {
    Cursor c;
    EXPECT_FALSE(c.set());
}

TEST(CursorTest, MissingBitmapsFail) {
    std::uint8_t const bits[8] = {};
    Cursor noData(nullptr, bits, 8, 8, 0, 0);
    EXPECT_FALSE(noData);
    Cursor noMask(bits, nullptr, 8, 8, 0, 0);
    EXPECT_FALSE(noMask);
}

TEST(CursorTest, DestroyingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        Cursor c;
        c.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Initializes the video subsystem with the dummy driver for each test
class CursorWithVideoTest : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        initialized_ = true;
    }

    void TearDown() override {
        if (initialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a new 8x8 cursor
    static SDL_Cursor *newCursor() {
        Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
        return SDL_CreateColorCursor(image.get(), 0, 0);
    }

    // Returns true if the cursor exists. This makes it the current cursor, so it restores the default afterward.
    static bool exists(SDL_Cursor *cursor) {
        bool const result = SDL_SetCursor(cursor);
        SDL_SetCursor(SDL_GetDefaultCursor());
        return result;
    }

  private:
    bool initialized_ = false;
};

} // namespace

TEST_F(CursorWithVideoTest, CreatesAColorCursor) {
    Surface image(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 3, 4);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(exists(c.get()));
}

TEST_F(CursorWithVideoTest, ColorCursorRejectsAHotSpotOutside) {
    Surface image(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 16, 0);
    EXPECT_FALSE(c);
}

TEST_F(CursorWithVideoTest, CreatingFromAnEmptySurfaceFails) {
    Cursor c(Surface(), 0, 0);
    EXPECT_FALSE(c);
}

TEST_F(CursorWithVideoTest, CreatesABlackAndWhiteCursor) {
    std::uint8_t const data[8] = {0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF};
    std::uint8_t const mask[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    Cursor c(data, mask, 8, 8, 4, 4);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(exists(c.get()));
}

TEST_F(CursorWithVideoTest, CreatesAnAnimatedCursor) {
    Surface first(8, 8, SDL_PIXELFORMAT_RGBA32);
    Surface second(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    SDL_CursorFrameInfo const frames[] = {{first.get(), 100}, {second.get(), 100}};
    Cursor c = Cursor::createAnimated(frames, 2, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(c.set());
    EXPECT_TRUE(c.isCurrent());
}

TEST_F(CursorWithVideoTest, AnimatedCursorRejectsNoFrames) {
    Surface frame(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(frame);
    SDL_CursorFrameInfo const frames[] = {{frame.get(), 100}};
    EXPECT_FALSE(Cursor::createAnimated(nullptr, 1, 0, 0));
    EXPECT_FALSE(Cursor::createAnimated(frames, 0, 0, 0));
}

TEST_F(CursorWithVideoTest, SetMakesItCurrent) {
    Cursor c(newCursor());
    ASSERT_TRUE(c);
    EXPECT_FALSE(c.isCurrent());
    EXPECT_TRUE(c.set());
    EXPECT_TRUE(c.isCurrent());
    EXPECT_EQ(Cursor::getCurrent().get(), c.get());
    EXPECT_TRUE(Cursor::setDefault());
    EXPECT_FALSE(c.isCurrent());
    EXPECT_EQ(Cursor::getCurrent().get(), Cursor::getDefault().get());
}

TEST_F(CursorWithVideoTest, DestroyingTheCurrentCursorRestoresTheDefault) {
    {
        Cursor c(newCursor());
        ASSERT_TRUE(c);
        EXPECT_TRUE(c.set());
    }
    EXPECT_EQ(Cursor::getCurrent().get(), Cursor::getDefault().get());
}

TEST_F(CursorWithVideoTest, DestructorDestroysTheCursor) {
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    {
        Cursor c(raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(CursorWithVideoTest, MoveConstructionTransfersOwnership) {
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    {
        Cursor a(raw);
        Cursor b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(CursorWithVideoTest, MoveAssignmentDestroysTheOldCursor) {
    SDL_Cursor *first = newCursor();
    SDL_Cursor *second = newCursor();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Cursor a(first);
        Cursor b(second);
        a = std::move(b);
        EXPECT_FALSE(exists(first));
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_TRUE(exists(second));
    }
    EXPECT_FALSE(exists(second));
}

TEST_F(CursorWithVideoTest, SelfMoveAssignmentKeepsTheCursor) {
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    Cursor c(raw);
    Cursor &alias = c;
    c = std::move(alias);
    EXPECT_EQ(c.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(CursorWithVideoTest, ReleaseGivesUpOwnership) {
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    {
        Cursor c(raw);
        EXPECT_EQ(c.release(), raw);
        EXPECT_EQ(c.get(), nullptr);
    }
    EXPECT_TRUE(exists(raw));
    SDL_DestroyCursor(raw);
}

TEST_F(CursorWithVideoTest, ResetDestroysTheOldCursor) {
    SDL_Cursor *first = newCursor();
    SDL_Cursor *second = newCursor();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Cursor c(first);
    c.reset(second);
    EXPECT_FALSE(exists(first));
    EXPECT_EQ(c.get(), second);
    c.reset();
    EXPECT_FALSE(exists(second));
    EXPECT_EQ(c.get(), nullptr);
}

TEST_F(CursorWithVideoTest, ResetToTheSameCursorKeepsIt) {
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    Cursor c(raw);
    c.reset(raw);
    EXPECT_EQ(c.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(CursorWithVideoTest, SwapExchangesCursors) {
    SDL_Cursor *first = newCursor();
    SDL_Cursor *second = newCursor();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Cursor a(first);
    Cursor b(second);
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(b.get(), second);
}

TEST_F(CursorWithVideoTest, ShowAndHide) {
    EXPECT_TRUE(Cursor::hide());
    EXPECT_FALSE(Cursor::isVisible());
    EXPECT_TRUE(Cursor::show());
    EXPECT_TRUE(Cursor::isVisible());
}

TEST_F(CursorWithVideoTest, SystemCursorsAreUnsupportedByTheDummyDriver) {
    Cursor c(Sdlx::Cursor::System::POINTER);
    EXPECT_FALSE(c);
}

namespace {

// Returns true while SDL still lists the cursor. This makes it current, so it restores the default afterward.
bool isListed(SDL_Cursor *cursor) {
    bool const result = SDL_SetCursor(cursor);
    SDL_SetCursor(SDL_GetDefaultCursor());
    return result;
}

// Holds the video subsystem for each test
class CursorLifetime : public ::testing::Test {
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

TEST_F(CursorLifetime, EmptyAfterQuit) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(c);
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c.owns());
    EXPECT_FALSE(c.isCurrent());
    EXPECT_FALSE(c.set());
    EXPECT_STREQ(SDL_GetError(), "Parameter 'cursor' is invalid");
    SDL_SetError("unchanged");
    c.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(CursorLifetime, OldSessionLeavesTheNewSessionAlone) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor old(image, 0, 0);
    ASSERT_TRUE(old) << SDL_GetError();
    SDL_Quit();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    ASSERT_TRUE(video) << SDL_GetError();
    Surface image2(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor fresh(image2, 0, 0);
    ASSERT_TRUE(fresh) << SDL_GetError();
    old.reset();
    EXPECT_TRUE(isListed(fresh.get()));
    EXPECT_TRUE(fresh.owns());
    fresh.reset();
}

TEST_F(CursorLifetime, BorrowDoesNotOwn) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    SDL_Cursor *raw = c.get();
    {
        Cursor b = Cursor::borrow(raw);
        EXPECT_EQ(b.get(), raw);
        EXPECT_TRUE(b);
        EXPECT_FALSE(b.owns());
        EXPECT_TRUE(c.owns());
    }
    EXPECT_TRUE(isListed(raw));
    Cursor b2 = Cursor::borrow(raw);
    Cursor m(std::move(b2));
    EXPECT_EQ(m.get(), raw);
    EXPECT_FALSE(m.owns());
    c.swap(m);
    EXPECT_TRUE(m.owns());
    EXPECT_FALSE(c.owns());
    c.swap(m);
    EXPECT_TRUE(c.owns());
    Cursor b3 = Cursor::borrow(raw);
    EXPECT_EQ(b3.release(), raw);
    EXPECT_FALSE(b3);
    EXPECT_TRUE(isListed(raw));
    SDL_SetError("unchanged");
    Cursor n = Cursor::borrow(nullptr);
    EXPECT_FALSE(n);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(CursorLifetime, BorrowedHandleSetsTheCursor) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    Cursor b = Cursor::borrow(c.get());
    EXPECT_TRUE(b.set());
    EXPECT_TRUE(c.isCurrent());
    EXPECT_TRUE(b.isCurrent());
}

TEST_F(CursorLifetime, BorrowedHandleEmptiesAfterQuit) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    Cursor b = Cursor::borrow(c.get());
    SDL_Quit();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(CursorLifetime, BorrowedHandleAfterOwnerDestroys) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    Cursor b = Cursor::borrow(c.get());
    c.reset();
    EXPECT_FALSE(b.set());
    EXPECT_STREQ(SDL_GetError(), "Cursor not associated with the current mouse");
    EXPECT_FALSE(b.isCurrent());
}

TEST_F(CursorLifetime, GetDefaultAndGetCurrentAreBorrowed) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(Cursor::setDefault());
    Cursor d = Cursor::getDefault();
    EXPECT_TRUE(d);
    EXPECT_FALSE(d.owns());
    EXPECT_EQ(Cursor::getCurrent().get(), d.get());
    EXPECT_TRUE(c.set());
    Cursor cur = Cursor::getCurrent();
    EXPECT_EQ(cur.get(), c.get());
    EXPECT_FALSE(cur.owns());
    cur.reset();
    d.reset();
    EXPECT_TRUE(c.isCurrent());
    EXPECT_TRUE(isListed(c.get()));
    EXPECT_TRUE(Cursor::getDefault());
}

namespace {

void expectRejected(SDL_Cursor *cursor) {
    EXPECT_FALSE(SDL_SetCursor(cursor));
    EXPECT_STREQ(SDL_GetError(), "Cursor not associated with the current mouse");
}

class CursorLifetimeHold : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    }

    void TearDown() override { SDL_Quit(); }
};

} // namespace

TEST_F(CursorLifetimeHold, CreatingHoldsVideo) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    Cursor c(image, 0, 0);
    if (!c)
        GTEST_SKIP() << SDL_GetError();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(c.owns());
    c.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, EveryCreatorHoldsVideo) {
    std::uint8_t const data[8] = {0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF};
    std::uint8_t const mask[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    Cursor b(data, mask, 8, 8, 0, 0);
    ASSERT_TRUE(b) << SDL_GetError();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    b.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    Surface first(8, 8, SDL_PIXELFORMAT_RGBA32);
    Surface second(8, 8, SDL_PIXELFORMAT_RGBA32);
    SDL_CursorFrameInfo const frames[] = {{first.get(), 100}, {second.get(), 100}};
    Cursor a = Cursor::createAnimated(frames, 2, 0, 0);
    ASSERT_TRUE(a) << SDL_GetError();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    a.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, FailedCreationKeepsTheError) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);

    Cursor noImage(Surface(), 0, 0);
    EXPECT_FALSE(noImage);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'surface' is invalid");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    Cursor outside(image, 8, 0);
    EXPECT_FALSE(outside);
    EXPECT_STREQ(SDL_GetError(), "Cursor hot spot doesn't lie within cursor");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    Cursor noFrames = Cursor::createAnimated(nullptr, 1, 0, 0);
    EXPECT_FALSE(noFrames);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'frames' is invalid");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    Cursor systemCursor(Sdlx::Cursor::System::POINTER);
    EXPECT_FALSE(systemCursor);
    EXPECT_STREQ(SDL_GetError(), "CreateSystemCursor is not currently supported");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, MissingBitmapsTakeNoHold) {
    std::uint8_t const bits[8] = {};
    Cursor noData(nullptr, bits, 8, 8, 0, 0);
    EXPECT_FALSE(noData);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    Cursor noMask(bits, nullptr, 8, 8, 0, 0);
    EXPECT_FALSE(noMask);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mask' is invalid");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, CursorKeepsVideoAfterItsWindow) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Sdlx::Window w("w", 8, 8, Sdlx::Window::Flags::HIDDEN);
    if (!w)
        GTEST_SKIP() << SDL_GetError();
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    w.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(isListed(c.get()));
    c.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, AdoptedCursorHoldsVideo) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    ASSERT_TRUE(video) << SDL_GetError();
    SDL_Cursor *raw = SDL_CreateColorCursor(image.get(), 0, 0);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    Cursor c(raw);
    EXPECT_TRUE(c.owns());
    video.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(isListed(raw));
    c.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(CursorLifetimeHold, BorrowTakesNoHold) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    ASSERT_TRUE(video) << SDL_GetError();
    SDL_Cursor *raw = SDL_CreateColorCursor(image.get(), 0, 0);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    Cursor b = Cursor::borrow(raw);
    EXPECT_TRUE(b);
    EXPECT_FALSE(b.owns());
    video.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(b.set());
    EXPECT_STREQ(SDL_GetError(), "Cursor not associated with the current mouse");
}

TEST_F(CursorLifetimeHold, StaleHoldQuitsNothing) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(c);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    SDL_SetError("unchanged");
    c.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(CursorLifetimeHold, ReleaseLetsGoOfTheHold) {
    Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 0, 0);
    ASSERT_TRUE(c) << SDL_GetError();
    SDL_Cursor *raw = c.release();
    EXPECT_NE(raw, nullptr);
    EXPECT_FALSE(c);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    expectRejected(raw);
}

TEST_F(CursorLifetimeHold, NothingIsCurrentWithoutVideo) {
    {
        Cursor cur = Cursor::getCurrent();
        EXPECT_FALSE(cur);
        Cursor def = Cursor::getDefault();
        EXPECT_FALSE(def);
    }
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}
