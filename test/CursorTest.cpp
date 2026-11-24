// Tests for Cursor, the owning SDL_Cursor wrapper. These run headless: the tests that need the mouse use SDL's dummy
// video driver, which has no display. It has no cursors of its own, so SDL makes generic ones, and it has no system
// cursors. If the driver isn't available, those tests are skipped.
//
// A test can tell whether a cursor was destroyed by trying to set it: SDL checks the pointer against its live cursors
// without dereferencing it, and fails for a destroyed one.

#include <Sdlx/Cursor.h>

#include <gtest/gtest.h>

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

// These need no video subsystem.

TEST(CursorTest, DefaultOwnsNothing)
{
    Cursor c;
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c);
    EXPECT_EQ(c.release(), nullptr);
    EXPECT_FALSE(c.isCurrent());
}

TEST(CursorTest, SetFailsWithoutACursor)
{
    Cursor c;
    EXPECT_FALSE(c.set());
}

TEST(CursorTest, MissingBitmapsFail)
{
    Uint8 const bits[8] = {};
    Cursor noData(nullptr, bits, 8, 8, 0, 0);
    EXPECT_FALSE(noData);
    Cursor noMask(bits, nullptr, 8, 8, 0, 0);
    EXPECT_FALSE(noMask);
}

TEST(CursorTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        Cursor c;
        c.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

// Initializes the video subsystem with the dummy driver for each test
class CursorWithVideoTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        initialized_ = true;
    }

    void TearDown() override
    {
        if (initialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Returns a new 8x8 cursor
    static SDL_Cursor *newCursor()
    {
        Surface image(8, 8, SDL_PIXELFORMAT_RGBA32);
        return SDL_CreateColorCursor(image.get(), 0, 0);
    }

    // Returns true if the cursor exists. This makes it the current cursor, so it restores the default afterward.
    static bool exists(SDL_Cursor *cursor)
    {
        bool const result = SDL_SetCursor(cursor);
        SDL_SetCursor(SDL_GetDefaultCursor());
        return result;
    }

  private:
    bool initialized_ = false;
};

} // namespace

TEST_F(CursorWithVideoTest, CreatesAColorCursor)
{
    Surface image(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 3, 4);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(exists(c.get()));
}

TEST_F(CursorWithVideoTest, ColorCursorRejectsAHotSpotOutside)
{
    Surface image(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(image);
    Cursor c(image, 16, 0);
    EXPECT_FALSE(c);
}

TEST_F(CursorWithVideoTest, CreatingFromAnEmptySurfaceFails)
{
    Cursor c(Surface(), 0, 0);
    EXPECT_FALSE(c);
}

TEST_F(CursorWithVideoTest, CreatesABlackAndWhiteCursor)
{
    Uint8 const data[8] = {0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF};
    Uint8 const mask[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    Cursor c(data, mask, 8, 8, 4, 4);
    ASSERT_TRUE(c) << SDL_GetError();
    EXPECT_TRUE(exists(c.get()));
}

TEST_F(CursorWithVideoTest, CreatesAnAnimatedCursor)
{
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

TEST_F(CursorWithVideoTest, AnimatedCursorRejectsNoFrames)
{
    Surface frame(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(frame);
    SDL_CursorFrameInfo const frames[] = {{frame.get(), 100}};
    EXPECT_FALSE(Cursor::createAnimated(nullptr, 1, 0, 0));
    EXPECT_FALSE(Cursor::createAnimated(frames, 0, 0, 0));
}

TEST_F(CursorWithVideoTest, SetMakesItCurrent)
{
    Cursor c(newCursor());
    ASSERT_TRUE(c);
    EXPECT_FALSE(c.isCurrent());
    EXPECT_TRUE(c.set());
    EXPECT_TRUE(c.isCurrent());
    EXPECT_EQ(Cursor::getCurrent(), c.get());
    EXPECT_TRUE(Cursor::setDefault());
    EXPECT_FALSE(c.isCurrent());
    EXPECT_EQ(Cursor::getCurrent(), Cursor::getDefault());
}

TEST_F(CursorWithVideoTest, DestroyingTheCurrentCursorRestoresTheDefault)
{
    {
        Cursor c(newCursor());
        ASSERT_TRUE(c);
        EXPECT_TRUE(c.set());
    }
    EXPECT_EQ(Cursor::getCurrent(), Cursor::getDefault());
}

TEST_F(CursorWithVideoTest, DestructorDestroysTheCursor)
{
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    {
        Cursor c(raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(CursorWithVideoTest, MoveConstructionTransfersOwnership)
{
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

TEST_F(CursorWithVideoTest, MoveAssignmentDestroysTheOldCursor)
{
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

TEST_F(CursorWithVideoTest, SelfMoveAssignmentKeepsTheCursor)
{
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    Cursor c(raw);
    Cursor &alias = c;
    c = std::move(alias);
    EXPECT_EQ(c.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(CursorWithVideoTest, ReleaseGivesUpOwnership)
{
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

TEST_F(CursorWithVideoTest, ResetDestroysTheOldCursor)
{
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

TEST_F(CursorWithVideoTest, ResetToTheSameCursorKeepsIt)
{
    SDL_Cursor *raw = newCursor();
    ASSERT_NE(raw, nullptr);
    Cursor c(raw);
    c.reset(raw);
    EXPECT_EQ(c.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(CursorWithVideoTest, SwapExchangesCursors)
{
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

TEST_F(CursorWithVideoTest, ShowAndHide)
{
    EXPECT_TRUE(Cursor::hide());
    EXPECT_FALSE(Cursor::isVisible());
    EXPECT_TRUE(Cursor::show());
    EXPECT_TRUE(Cursor::isVisible());
}

TEST_F(CursorWithVideoTest, SystemCursorsAreUnsupportedByTheDummyDriver)
{
    Cursor c(SDL_SYSTEM_CURSOR_POINTER);
    EXPECT_FALSE(c);
}
