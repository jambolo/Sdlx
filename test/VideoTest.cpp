// Tests for Video, the static functions for SDL's video subsystem. The tests that need video use SDL's dummy video
// driver, which needs no display. If the driver isn't available, those tests are skipped.

#include <Sdlx/Video.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>

using Sdlx::Video;

static_assert(!std::is_default_constructible_v<Sdlx::Video>, "Video must not be constructible");

// These need no video subsystem.

TEST(VideoTest, ListsTheBuiltInDrivers)
{
    int const n = Video::getNumDrivers();
    ASSERT_GT(n, 0);
    bool foundDummy = false;
    for (int i = 0; i < n; ++i)
    {
        char const *name = Video::getDriverName(i);
        ASSERT_NE(name, nullptr) << "index " << i;
        if (std::strcmp(name, "dummy") == 0)
        {
            foundDummy = true;
        }
    }
    EXPECT_TRUE(foundDummy);

    SDL_ClearError();
    EXPECT_EQ(Video::getDriverName(-1), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'index' is invalid");
    SDL_ClearError();
    EXPECT_EQ(Video::getDriverName(n), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'index' is invalid");
}

TEST(VideoTest, FailsWithoutVideo)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    EXPECT_EQ(Video::getCurrentDriver(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_EQ(Video::getSystemTheme(), SDL_SYSTEM_THEME_UNKNOWN);
    EXPECT_TRUE(Video::isScreenSaverEnabled());

    EXPECT_FALSE(Video::enableScreenSaver());
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    SDL_ClearError();
    EXPECT_FALSE(Video::disableScreenSaver());
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
}

namespace
{

// Initializes the video subsystem with the dummy driver for each test
class VideoWithVideoTest : public ::testing::Test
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

} // namespace

TEST_F(VideoWithVideoTest, CurrentDriverIsDummy) { EXPECT_STREQ(Video::getCurrentDriver(), "dummy"); }

TEST_F(VideoWithVideoTest, SystemThemeIsUnknownOnTheDummyDriver)
{
    EXPECT_EQ(Video::getSystemTheme(), SDL_SYSTEM_THEME_UNKNOWN);
}

TEST_F(VideoWithVideoTest, ScreenSaverIsDisabledAtInit) { EXPECT_FALSE(Video::isScreenSaverEnabled()); }

TEST_F(VideoWithVideoTest, ScreenSaverControlIsUnsupportedOnTheDummyDriver)
{
    SDL_ClearError();
    EXPECT_FALSE(Video::enableScreenSaver());
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    EXPECT_TRUE(Video::isScreenSaverEnabled());
    EXPECT_TRUE(Video::enableScreenSaver());

    SDL_ClearError();
    EXPECT_FALSE(Video::disableScreenSaver());
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    EXPECT_FALSE(Video::isScreenSaverEnabled());
    EXPECT_TRUE(Video::disableScreenSaver());
}
