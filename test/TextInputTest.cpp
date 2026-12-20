// Tests Window::TextInput and the Window text input functions; runs headless with the dummy video driver.

#include <Sdlx/Properties.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using TextInput = Sdlx::Window::TextInput;

static_assert(!std::is_copy_constructible_v<TextInput>);
static_assert(std::is_nothrow_move_constructible_v<TextInput>);
static_assert(std::is_nothrow_default_constructible_v<TextInput>);
static_assert(std::is_constructible_v<TextInput, Sdlx::Window &>);
static_assert(!std::is_constructible_v<TextInput, Sdlx::Window &&>);
static_assert(!std::is_constructible_v<TextInput, Sdlx::Window const &>);
static_assert(!std::is_constructible_v<TextInput, Sdlx::Window &&, Sdlx::Properties const &>);
static_assert(!std::is_convertible_v<TextInput, bool>);

namespace {

// Initializes the video subsystem with the dummy driver for each test
class TextInputWithVideoTest : public ::testing::Test {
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

// Same setup; a test may quit SDL itself
class TextInputLifetime : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
    }

    void TearDown() override {
        if (SDL_WasInit(SDL_INIT_VIDEO) != 0) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }
};

} // namespace

TEST(TextInputTest, FailsWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    Sdlx::Window w;
    TextInput t(w);
    EXPECT_FALSE(t);
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_FALSE(w.isTextInputActive());
    EXPECT_FALSE(TextInput());
}

TEST_F(TextInputWithVideoTest, StartsAndStops) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_FALSE(w.isTextInputActive());
    {
        TextInput t(w);
        EXPECT_TRUE(t);
        EXPECT_TRUE(w.isTextInputActive());
    }
    EXPECT_FALSE(w.isTextInputActive());
}

TEST_F(TextInputWithVideoTest, NestedGuardsStopWithTheLast) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    {
        TextInput a(w);
        TextInput b(w);
        EXPECT_TRUE(a);
        EXPECT_TRUE(b);
        a.end();
        EXPECT_FALSE(a);
        EXPECT_TRUE(b);
        EXPECT_TRUE(w.isTextInputActive());
        b.end();
        EXPECT_FALSE(w.isTextInputActive());
    }
    {
        TextInput c(w);
        TextInput d(w);
        d.end();
        EXPECT_TRUE(w.isTextInputActive());
        c.end();
        EXPECT_FALSE(w.isTextInputActive());
    }
}

TEST_F(TextInputWithVideoTest, StartsWithProperties) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Sdlx::Properties p = Sdlx::Properties::create();
    ASSERT_TRUE(p.setNumber(SDL_PROP_TEXTINPUT_TYPE_NUMBER, SDL_TEXTINPUT_TYPE_NUMBER));
    TextInput t(w, p);
    EXPECT_TRUE(t);
    EXPECT_TRUE(w.isTextInputActive());
    TextInput u(w, Sdlx::Properties());
    EXPECT_TRUE(u);
    t.end();
    EXPECT_TRUE(w.isTextInputActive());
    u.end();
    EXPECT_FALSE(w.isTextInputActive());
}

TEST_F(TextInputWithVideoTest, EmptyWindowFails) {
    Sdlx::Window empty;
    TextInput t(empty);
    EXPECT_FALSE(t);
    EXPECT_STREQ(SDL_GetError(), "Invalid window");
    EXPECT_FALSE(empty.isTextInputActive());
    EXPECT_FALSE(empty.clearComposition());
    SDL_Rect r{};
    int c = 0;
    EXPECT_FALSE(empty.getTextInputArea(r, c));
    EXPECT_STREQ(SDL_GetError(), "Invalid window");
    EXPECT_FALSE(empty.setTextInputArea(nullptr, 0));
}

TEST_F(TextInputWithVideoTest, MovesTransferTheGuard) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput a(w);
    TextInput b(std::move(a));
    EXPECT_FALSE(a); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_TRUE(b);
    EXPECT_TRUE(w.isTextInputActive());
    TextInput c(w);
    b = std::move(c);
    EXPECT_FALSE(c); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_TRUE(b);
    EXPECT_TRUE(w.isTextInputActive());
    b = TextInput();
    EXPECT_FALSE(b);
    EXPECT_FALSE(w.isTextInputActive());
}

TEST_F(TextInputWithVideoTest, EndIsIdempotent) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput t(w);
    t.end();
    t.end();
    EXPECT_FALSE(t);
    EXPECT_FALSE(w.isTextInputActive());
    TextInput u(w);
    EXPECT_TRUE(u);
    EXPECT_TRUE(w.isTextInputActive());
    u.end();
}

TEST_F(TextInputWithVideoTest, TextInputAreaRoundTrips) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    SDL_Rect in{1, 2, 30, 40};
    EXPECT_TRUE(w.setTextInputArea(&in, 5));
    SDL_Rect r{};
    int c = 0;
    EXPECT_TRUE(w.getTextInputArea(r, c));
    EXPECT_EQ(r.x, 1);
    EXPECT_EQ(r.y, 2);
    EXPECT_EQ(r.w, 30);
    EXPECT_EQ(r.h, 40);
    EXPECT_EQ(c, 5);
    EXPECT_TRUE(w.setTextInputArea(nullptr, 9));
    EXPECT_TRUE(w.getTextInputArea(r, c));
    EXPECT_EQ(r.x, 0);
    EXPECT_EQ(r.y, 0);
    EXPECT_EQ(r.w, 0);
    EXPECT_EQ(r.h, 0);
    EXPECT_EQ(c, 0);
}

TEST_F(TextInputWithVideoTest, ClearCompositionSucceedsOnTheDummyDriver) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.clearComposition());
    TextInput t(w);
    EXPECT_TRUE(w.clearComposition());
}

TEST_F(TextInputWithVideoTest, WorksThroughABorrowedWindow) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Sdlx::Window b = Sdlx::Window::borrow(w.get());
    TextInput t(b);
    EXPECT_TRUE(t);
    EXPECT_TRUE(w.isTextInputActive());
    t.end();
    EXPECT_FALSE(w.isTextInputActive());
}

TEST_F(TextInputLifetime, GuardIsEmptyOnceTheWindowIsDestroyed) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput t(w);
    w.reset();
    EXPECT_FALSE(t);
    SDL_SetError("unchanged");
    t.end();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextInputLifetime, GuardOutlivesAMovedWindow) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput t(w);
    Sdlx::Window w2(std::move(w));
    EXPECT_TRUE(t);
    EXPECT_TRUE(w2.isTextInputActive());
    t.end();
    EXPECT_FALSE(w2.isTextInputActive());
}

TEST_F(TextInputLifetime, StaleGuardLeavesANewWindowAlone) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput t(w);
    w.reset();
    Sdlx::Window w2("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w2);
    ASSERT_TRUE(SDL_StartTextInput(w2.get()));
    t.end();
    EXPECT_TRUE(w2.isTextInputActive());
    SDL_StopTextInput(w2.get());
}

TEST_F(TextInputLifetime, GuardIsEmptyAfterQuit) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    TextInput t(w);
    SDL_Quit();
    EXPECT_FALSE(t);
    SDL_SetError("unchanged");
    t.end();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
