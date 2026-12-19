// Tests Keyboard; runs headless (dummy video driver where video is needed).
#include <Sdlx/Keyboard.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

using Sdlx::Keyboard;

static_assert(!std::is_default_constructible_v<Sdlx::Keyboard>);

namespace {

// Initializes the video subsystem with the dummy driver for each test
class KeyboardWithVideoTest : public ::testing::Test {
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

  private:
    bool initialized_ = false;
};

} // namespace

TEST(KeyboardTest, DevicesWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(Keyboard::isConnected());
    EXPECT_TRUE(Keyboard::getAll().empty());
    EXPECT_EQ(Keyboard::getName(0), "Keyboard");
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getName(12345), "");
    EXPECT_STREQ(SDL_GetError(), "Keyboard 12345 not found");
    EXPECT_FALSE(Keyboard::getFocus());
}

TEST(KeyboardTest, StateIsAllReleased) {
    int n = 0;
    bool const *s = Keyboard::getState(n);
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(n, static_cast<int>(SDL_SCANCODE_COUNT));
    for (int i = 0; i < n; ++i) {
        EXPECT_FALSE(s[i]) << i;
    }
    EXPECT_EQ(Keyboard::getState(), s);
    EXPECT_FALSE(Keyboard::isPressed(Sdlx::Keyboard::Scancode::A));
    Keyboard::reset();
    for (int i = 0; i < n; ++i) {
        EXPECT_FALSE(s[i]) << i;
    }
}

TEST(KeyboardTest, IsPressedRefusesAnInvalidScancode) {
    SDL_SetError("unchanged");
    EXPECT_FALSE(Keyboard::isPressed(Sdlx::Keyboard::Scancode::COUNT));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'scancode' is invalid");
}

TEST(KeyboardTest, ModState) {
    Sdlx::Keyboard::Keymod saved = Keyboard::getModState();
    Sdlx::Keyboard::Keymod const mods = Sdlx::Keyboard::Keymod::CAPS | Sdlx::Keyboard::Keymod::LSHIFT;
    Keyboard::setModState(mods);
    EXPECT_EQ(Keyboard::getModState(), mods);
    Keyboard::setModState(saved);
    EXPECT_EQ(Keyboard::getModState(), saved);
}

TEST(KeyboardTest, KeyAndScancodeConversion) {
    EXPECT_EQ(Keyboard::getKeyFromScancode(Sdlx::Keyboard::Scancode::A, Sdlx::Keyboard::Keymod::NONE, false), SDLK_A);
    EXPECT_EQ(Keyboard::getKeyFromScancode(Sdlx::Keyboard::Scancode::A, Sdlx::Keyboard::Keymod::SHIFT, false),
              static_cast<SDL_Keycode>('A'));
    EXPECT_EQ(Keyboard::getKeyFromScancode(Sdlx::Keyboard::Scancode::A, Sdlx::Keyboard::Keymod::SHIFT, true), SDLK_A);
    EXPECT_EQ(Keyboard::getKeyFromScancode(Sdlx::Keyboard::Scancode::ESCAPE, Sdlx::Keyboard::Keymod::NONE, false),
              SDLK_ESCAPE);
    EXPECT_EQ(Keyboard::getScancodeFromKey(SDLK_ESCAPE), Sdlx::Keyboard::Scancode::ESCAPE);
    Sdlx::Keyboard::Keymod m = Sdlx::Keyboard::Keymod::CAPS;
    EXPECT_EQ(Keyboard::getScancodeFromKey(static_cast<SDL_Keycode>('A'), m), Sdlx::Keyboard::Scancode::A);
    EXPECT_EQ(m, Sdlx::Keyboard::Keymod::SHIFT);
    EXPECT_EQ(Keyboard::getScancodeFromKey(SDLK_A, m), Sdlx::Keyboard::Scancode::A);
    EXPECT_EQ(m, Sdlx::Keyboard::Keymod::NONE);
}

TEST(KeyboardTest, Names) {
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::ESCAPE), "Escape");
    EXPECT_EQ(Keyboard::getScancodeFromName("Escape"), Sdlx::Keyboard::Scancode::ESCAPE);
    EXPECT_EQ(Keyboard::getScancodeFromName("escape"), Sdlx::Keyboard::Scancode::ESCAPE);
    EXPECT_EQ(Keyboard::getKeyName(SDLK_ESCAPE), "Escape");
    EXPECT_EQ(Keyboard::getKeyName(SDLK_A), "A");
    EXPECT_EQ(Keyboard::getKeyFromName("Escape"), SDLK_ESCAPE);
    EXPECT_EQ(Keyboard::getKeyFromName("a"), SDLK_A);
}

TEST(KeyboardTest, UnknownNamesFail) {
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getScancodeFromName("NoSuchKey"), Sdlx::Keyboard::Scancode::UNKNOWN);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'name' is invalid");
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getScancodeFromName(nullptr), Sdlx::Keyboard::Scancode::UNKNOWN);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'name' is invalid");
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getScancodeFromName(""), Sdlx::Keyboard::Scancode::UNKNOWN);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'name' is invalid");
    EXPECT_EQ(Keyboard::getKeyFromName(nullptr), SDLK_UNKNOWN);
    EXPECT_EQ(Keyboard::getKeyFromName("NoSuchKey"), SDLK_UNKNOWN);
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::COUNT), "");
    EXPECT_STREQ(SDL_GetError(), "Parameter 'scancode' is invalid");
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getKeyName(SDL_SCANCODE_TO_KEYCODE(static_cast<std::uint32_t>(SDL_SCANCODE_COUNT))), "");
    EXPECT_STREQ(SDL_GetError(), "Parameter 'scancode' is invalid");
}

TEST(KeyboardTest, SetScancodeNameCopiesTheName) {
    std::string original = Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::F13);
    EXPECT_EQ(original, "F13");
    char buffer[] = "Thirteen";
    EXPECT_TRUE(Keyboard::setScancodeName(Sdlx::Keyboard::Scancode::F13, buffer));
    buffer[0] = 'X';
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::F13), "Thirteen");
    EXPECT_EQ(Keyboard::getScancodeFromName("Thirteen"), Sdlx::Keyboard::Scancode::F13);
    SDL_SetError("unchanged");
    EXPECT_FALSE(Keyboard::setScancodeName(Sdlx::Keyboard::Scancode::COUNT, "x"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'scancode' is invalid");
    EXPECT_TRUE(Keyboard::setScancodeName(Sdlx::Keyboard::Scancode::F13, original.c_str()));
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::F13), "F13");
}

TEST(KeyboardTest, ScreenKeyboardWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(Keyboard::hasScreenKeyboardSupport());
    SDL_SetError("unchanged");
    EXPECT_FALSE(Keyboard::isScreenKeyboardShown(Sdlx::Window()));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
}

TEST_F(KeyboardWithVideoTest, DevicesAreConsistent) {
    std::vector<SDL_KeyboardID> ids = Keyboard::getAll();
    EXPECT_EQ(Keyboard::isConnected(), !ids.empty());
    for (SDL_KeyboardID id : ids) {
        EXPECT_FALSE(Keyboard::getName(id).empty()) << id;
    }
    EXPECT_EQ(Keyboard::getName(0), "Keyboard");
    SDL_SetError("unchanged");
    EXPECT_EQ(Keyboard::getName(12345), "");
    EXPECT_STREQ(SDL_GetError(), "Keyboard 12345 not found");
}

TEST_F(KeyboardWithVideoTest, FocusFollowsAShownWindow) {
    EXPECT_FALSE(Keyboard::getFocus());
    Sdlx::Window w("test", 64, 48, {});
    ASSERT_TRUE(w);
    Sdlx::Window f = Keyboard::getFocus();
    EXPECT_EQ(f.get(), w.get());
    EXPECT_FALSE(f.owns());
    w.reset();
    EXPECT_FALSE(f);
    EXPECT_FALSE(Keyboard::getFocus());
}

TEST_F(KeyboardWithVideoTest, ScreenKeyboard) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_FALSE(Keyboard::hasScreenKeyboardSupport());
    EXPECT_FALSE(Keyboard::isScreenKeyboardShown(w));
    SDL_SetError("unchanged");
    EXPECT_FALSE(Keyboard::isScreenKeyboardShown(Sdlx::Window()));
    EXPECT_STREQ(SDL_GetError(), "Invalid window");
}

TEST_F(KeyboardWithVideoTest, NamesWithTheDummyDriver) {
    EXPECT_EQ(Keyboard::getKeyName(SDLK_A), "A");
    EXPECT_EQ(Keyboard::getKeyFromScancode(Sdlx::Keyboard::Scancode::A, Sdlx::Keyboard::Keymod::NONE, true), SDLK_A);
    EXPECT_EQ(Keyboard::getScancodeFromKey(SDLK_A), Sdlx::Keyboard::Scancode::A);
}

TEST(KeyboardLifetime, SetNameOutlivesTheCallerAndQuit) {
    {
        std::string name = "Fourteen";
        ASSERT_TRUE(Keyboard::setScancodeName(Sdlx::Keyboard::Scancode::F14, name.c_str()));
    }
    SDL_Quit();
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::F14), "Fourteen");
    EXPECT_TRUE(Keyboard::setScancodeName(Sdlx::Keyboard::Scancode::F14, "F14"));
    EXPECT_EQ(Keyboard::getScancodeName(Sdlx::Keyboard::Scancode::F14), "F14");
}
