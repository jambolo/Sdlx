// Tests for Display, the SDL_DisplayID value wrapper. They run headless with SDL's dummy video driver, which has one
// display and no fullscreen modes.

#include <Sdlx/Display.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <vector>

using Sdlx::Display;

static_assert(std::is_trivially_copyable_v<Display>, "Display must be trivially copyable");
static_assert(std::is_nothrow_default_constructible_v<Display>, "Display must be nothrow default constructible");
static_assert(!std::is_convertible_v<SDL_DisplayID, Display>, "Creating from an ID must be explicit");
static_assert(!std::is_convertible_v<Display, bool>, "operator bool must be explicit");

namespace
{

// Initializes the video subsystem with the dummy driver for each test
class DisplayWithVideoTest : public ::testing::Test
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

  private:
    bool initialized_ = false;
};

// Like DisplayWithVideoTest, but a test may quit video itself
class DisplayLifetime : public ::testing::Test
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
        if (initialized_ && SDL_WasInit(SDL_INIT_VIDEO) != 0)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

  private:
    bool initialized_ = false;
};

void expectRect(SDL_Rect const &r, int x, int y, int w, int h)
{
    EXPECT_EQ(r.x, x);
    EXPECT_EQ(r.y, y);
    EXPECT_EQ(r.w, w);
    EXPECT_EQ(r.h, h);
}

} // namespace

TEST(DisplayTest, DefaultIsZero)
{
    Display d;
    EXPECT_EQ(d.get(), 0u);
    EXPECT_FALSE(d);
    EXPECT_EQ(Display(5).get(), 5u);
    EXPECT_TRUE(Display(5));
}

TEST(DisplayTest, ComparesByID)
{
    EXPECT_TRUE(Display(3) == Display(3));
    EXPECT_TRUE(Display(3) != Display(4));
    EXPECT_FALSE(Display(3) == Display(4));
}

TEST(DisplayTest, FailsWithoutVideo)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    EXPECT_TRUE(Display::getAll().empty());
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");

    EXPECT_EQ(Display::getPrimary().get(), 0u);
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");

    EXPECT_EQ(Display::forPoint(SDL_Point{0, 0}).get(), 0u);
    EXPECT_STREQ(SDL_GetError(), "Couldn't find any displays");

    EXPECT_EQ(Display::forRect(SDL_Rect{0, 0, 10, 10}).get(), 0u);
    EXPECT_STREQ(SDL_GetError(), "Couldn't find any displays");

    EXPECT_EQ(Display(1).getName(), "");
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");

    SDL_Rect rect{};
    EXPECT_FALSE(Display(1).getBounds(rect));
    EXPECT_TRUE(Display(1).getFullscreenModes().empty());
    EXPECT_FALSE(Display(1).getProperties());
}

TEST_F(DisplayWithVideoTest, GetAllListsTheDummyDisplay)
{
    EXPECT_EQ(Display::getAll().size(), 1u);
    EXPECT_EQ(Display::getAll()[0], Display::getPrimary());
    EXPECT_TRUE(Display::getPrimary());
}

TEST_F(DisplayWithVideoTest, PrimaryDisplayValues)
{
    Display p = Display::getPrimary();
    EXPECT_EQ(p.getName(), std::to_string(p.get()));

    SDL_Rect r{};
    EXPECT_TRUE(p.getBounds(r));
    expectRect(r, 0, 0, 1024, 768);

    SDL_Rect u{};
    EXPECT_TRUE(p.getUsableBounds(u));
    expectRect(u, 0, 0, 1024, 768);

    EXPECT_EQ(p.getNaturalOrientation(), SDL_ORIENTATION_LANDSCAPE);
    EXPECT_EQ(p.getCurrentOrientation(), SDL_ORIENTATION_LANDSCAPE);
    EXPECT_FLOAT_EQ(p.getContentScale(), 1.0f);
}

TEST_F(DisplayWithVideoTest, DesktopAndCurrentModes)
{
    Display p = Display::getPrimary();
    SDL_DisplayMode m{};
    EXPECT_TRUE(p.getDesktopMode(m));
    EXPECT_EQ(m.displayID, p.get());
    EXPECT_EQ(m.format, SDL_PIXELFORMAT_XRGB8888);
    EXPECT_EQ(m.w, 1024);
    EXPECT_EQ(m.h, 768);
    EXPECT_FLOAT_EQ(m.pixel_density, 1.0f);

    SDL_DisplayMode c{};
    EXPECT_TRUE(p.getCurrentMode(c));
    EXPECT_EQ(c.displayID, m.displayID);
    EXPECT_EQ(c.format, m.format);
    EXPECT_EQ(c.w, m.w);
    EXPECT_EQ(c.h, m.h);
}

TEST_F(DisplayWithVideoTest, FullscreenModesAreEmptyOnTheDummyDriver)
{
    Display p = Display::getPrimary();
    EXPECT_TRUE(p.getFullscreenModes().empty());

    SDL_DisplayMode m{};
    EXPECT_FALSE(p.getClosestFullscreenMode(640, 480, 0.0f, false, m));
    EXPECT_STREQ(SDL_GetError(), "Couldn't find any matching video modes");
}

TEST_F(DisplayWithVideoTest, LookupByPointAndRect)
{
    Display p = Display::getPrimary();
    EXPECT_EQ(Display::forPoint(SDL_Point{10, 10}), p);
    EXPECT_EQ(Display::forRect(SDL_Rect{0, 0, 100, 100}), p);
    EXPECT_EQ(Display::forPoint(SDL_Point{5000, 5000}), p);
}

TEST_F(DisplayWithVideoTest, PropertiesAreBorrowed)
{
    Display p = Display::getPrimary();
    auto props = p.getProperties();
    EXPECT_TRUE(props);
    EXPECT_FALSE(props.owns());
    EXPECT_EQ(p.getProperties().get(), props.get());
}

TEST_F(DisplayWithVideoTest, InvalidDisplayFails)
{
    Display bad;
    EXPECT_EQ(bad.getName(), "");
    EXPECT_STREQ(SDL_GetError(), "Invalid display");

    SDL_Rect r{};
    EXPECT_FALSE(bad.getBounds(r));
    EXPECT_FALSE(bad.getUsableBounds(r));
    EXPECT_EQ(bad.getNaturalOrientation(), SDL_ORIENTATION_UNKNOWN);
    EXPECT_EQ(bad.getCurrentOrientation(), SDL_ORIENTATION_UNKNOWN);
    EXPECT_FLOAT_EQ(bad.getContentScale(), 0.0f);
    EXPECT_FALSE(bad.getProperties());

    SDL_DisplayMode m{};
    EXPECT_FALSE(bad.getDesktopMode(m));
    EXPECT_FALSE(bad.getCurrentMode(m));
    EXPECT_TRUE(bad.getFullscreenModes().empty());
    EXPECT_FALSE(bad.getClosestFullscreenMode(640, 480, 0.0f, false, m));
    EXPECT_STREQ(SDL_GetError(), "Invalid display");
}

TEST_F(DisplayWithVideoTest, FailedModeQueriesLeaveTheModeUnchanged)
{
    SDL_DisplayMode m{};
    m.w = 123;
    EXPECT_FALSE(Display().getDesktopMode(m));
    EXPECT_EQ(m.w, 123);
    EXPECT_FALSE(Display().getCurrentMode(m));
    EXPECT_EQ(m.w, 123);
}

TEST_F(DisplayWithVideoTest, WindowGetDisplayReturnsADisplay)
{
    Sdlx::Window w("test", 64, 48, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_EQ(w.getDisplay(), Display::getPrimary());
    EXPECT_EQ(Sdlx::Window().getDisplay().get(), 0u);
}

TEST_F(DisplayLifetime, StaleDisplayFailsAfterVideoRestarts)
{
    Display d = Display::getPrimary();
    ASSERT_TRUE(d);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    EXPECT_NE(Display::getPrimary(), d);
    EXPECT_EQ(d.getName(), "");
    EXPECT_STREQ(SDL_GetError(), "Invalid display");
    SDL_Rect r{};
    EXPECT_FALSE(d.getBounds(r));
    EXPECT_TRUE(d);
}

TEST_F(DisplayLifetime, DisplayFailsAfterQuit)
{
    Display d = Display::getPrimary();
    SDL_Quit();
    EXPECT_EQ(d.getName(), "");
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_TRUE(Display::getAll().empty());
}
