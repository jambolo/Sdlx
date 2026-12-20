// Tests Mouse and the Window mouse functions; runs headless (dummy video driver where video is needed).
#include <Sdlx/Mouse.h>
#include <Sdlx/Window.h>

#include "Callbacks.h"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <vector>

using Sdlx::Mouse;

static_assert(!std::is_default_constructible_v<Sdlx::Mouse>);
static_assert(
    std::is_same_v<Sdlx::Mouse::TransformFunction,
                   std::function<void(std::chrono::nanoseconds, SDL_Window *, SDL_MouseID, float *, float *)>>);

namespace {

// A transform that keeps a token alive, so a test can see when the callable is released
Sdlx::Mouse::TransformFunction holding(std::shared_ptr<int> token) {
    return [token](std::chrono::nanoseconds, SDL_Window *, SDL_MouseID, float *, float *) {};
}

// Initializes the video subsystem with the dummy driver for each test
class MouseWithVideoTest : public ::testing::Test {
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

// Initializes video like MouseWithVideoTest, but tolerates a test that quits video itself
class MouseLifetime : public ::testing::Test {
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

TEST(MouseTest, DevicesWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(Mouse::isConnected());
    EXPECT_TRUE(Mouse::getAll().empty());
    EXPECT_EQ(Mouse::getName(0), "Mouse");
    SDL_SetError("unchanged");
    EXPECT_EQ(Mouse::getName(12345), "");
    EXPECT_STREQ(SDL_GetError(), "Mouse 12345 not found");
    EXPECT_FALSE(Mouse::getFocus());
}

TEST(MouseTest, StateWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    float x = 7.0f;
    float y = 7.0f;
    EXPECT_EQ(Mouse::getState(x, y), Sdlx::Mouse::ButtonFlags{});
    EXPECT_EQ(x, 0.0f);
    EXPECT_EQ(y, 0.0f);
    x = 7.0f;
    y = 7.0f;
    EXPECT_EQ(Mouse::getGlobalState(x, y), Sdlx::Mouse::ButtonFlags{});
    EXPECT_EQ(x, 0.0f);
    EXPECT_EQ(y, 0.0f);
    x = 7.0f;
    y = 7.0f;
    EXPECT_EQ(Mouse::getRelativeState(x, y), Sdlx::Mouse::ButtonFlags{});
    EXPECT_EQ(x, 0.0f);
    EXPECT_EQ(y, 0.0f);
}

TEST(MouseTest, WarpAndCaptureAreUnsupportedWithoutVideo) {
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::warpGlobal(1.0f, 1.0f));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::capture(true));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::capture(false));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
}

TEST(MouseTest, RelativeTransformCanBeSetAndCleared) {
    SDL_MouseMotionTransformCallback cb = Sdlx::detail::CallbackRegistration<void(
        std::uint64_t, SDL_Window *, SDL_MouseID, float *, float *)>::trampoline;
    EXPECT_NE(cb, nullptr);

    auto t1 = std::make_shared<int>(1);
    std::weak_ptr<int> w1 = t1;
    EXPECT_TRUE(Mouse::setRelativeTransform(holding(t1)));
    t1.reset();
    EXPECT_FALSE(w1.expired());

    auto t2 = std::make_shared<int>(2);
    std::weak_ptr<int> w2 = t2;
    EXPECT_TRUE(Mouse::setRelativeTransform(holding(t2)));
    t2.reset();
    EXPECT_TRUE(w1.expired());
    EXPECT_FALSE(w2.expired());

    EXPECT_TRUE(Mouse::setRelativeTransform(Sdlx::Mouse::TransformFunction()));
    EXPECT_TRUE(w2.expired());
}

TEST_F(MouseWithVideoTest, DevicesAreConsistent) {
    std::vector<SDL_MouseID> ids = Mouse::getAll();
    EXPECT_EQ(Mouse::isConnected(), !ids.empty());
    for (SDL_MouseID id : ids) {
        EXPECT_FALSE(Mouse::getName(id).empty());
    }
    EXPECT_EQ(Mouse::getName(0), "Mouse");
    SDL_SetError("unchanged");
    EXPECT_EQ(Mouse::getName(12345), "");
    EXPECT_STREQ(SDL_GetError(), "Mouse 12345 not found");
}

TEST_F(MouseWithVideoTest, FocusFollowsAShownWindow) {
    EXPECT_FALSE(Mouse::getFocus());
    Sdlx::Window w("test", 64, 48, {});
    ASSERT_TRUE(w);
    Sdlx::Window f = Mouse::getFocus();
    EXPECT_EQ(f.get(), w.get());
    EXPECT_FALSE(f.owns());
    w.reset();
    EXPECT_FALSE(f);
    EXPECT_FALSE(Mouse::getFocus());
}

TEST_F(MouseWithVideoTest, WarpInWindowMovesTheMouse) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.warpMouse(10.0f, 20.0f));
    float x = 0.0f;
    float y = 0.0f;
    EXPECT_EQ(Mouse::getState(x, y), Sdlx::Mouse::ButtonFlags{});
    EXPECT_EQ(x, 10.0f);
    EXPECT_EQ(y, 20.0f);
    x = 0.0f;
    y = 0.0f;
    EXPECT_EQ(Mouse::getGlobalState(x, y), Sdlx::Mouse::ButtonFlags{});
    EXPECT_EQ(x, 10.0f);
    EXPECT_EQ(y, 20.0f);
    EXPECT_EQ(Mouse::getRelativeState(x, y), Sdlx::Mouse::ButtonFlags{});
}

TEST_F(MouseWithVideoTest, WarpRefusesAnEmptyWindow) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.warpMouse(5.0f, 6.0f));
    SDL_SetError("unchanged");
    EXPECT_FALSE(Sdlx::Window().warpMouse(1.0f, 1.0f));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
    float x = 0.0f;
    float y = 0.0f;
    Mouse::getState(x, y);
    EXPECT_EQ(x, 5.0f);
    EXPECT_EQ(y, 6.0f);
}

TEST_F(MouseWithVideoTest, WarpGlobalAndCaptureAreUnsupportedOnTheDummyDriver) {
    Sdlx::Window w("test", 64, 48, {});
    ASSERT_TRUE(w);
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::warpGlobal(1.0f, 1.0f));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::capture(true));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::capture(false));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
}

TEST_F(MouseWithVideoTest, RelativeModeOnAShownWindow) {
    Sdlx::Window w("test", 64, 48, {});
    ASSERT_TRUE(w);
    EXPECT_FALSE(w.getRelativeMouseMode());
    EXPECT_TRUE(w.setRelativeMouseMode(true));
    EXPECT_TRUE(w.getRelativeMouseMode());

    auto t = std::make_shared<int>(1);
    std::weak_ptr<int> wt = t;
    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::setRelativeTransform(holding(t)));
    EXPECT_STREQ(SDL_GetError(), "Can't set mouse transform while relative mode is active");
    t.reset();
    EXPECT_TRUE(wt.expired());

    SDL_SetError("unchanged");
    EXPECT_FALSE(Mouse::setRelativeTransform(Sdlx::Mouse::TransformFunction()));
    EXPECT_STREQ(SDL_GetError(), "Can't set mouse transform while relative mode is active");

    EXPECT_TRUE(w.setRelativeMouseMode(false));
    EXPECT_FALSE(w.getRelativeMouseMode());

    auto t2 = std::make_shared<int>(2);
    EXPECT_TRUE(Mouse::setRelativeTransform(holding(t2)));
    EXPECT_TRUE(Mouse::setRelativeTransform(Sdlx::Mouse::TransformFunction()));
}

TEST_F(MouseWithVideoTest, RelativeModeOnAHiddenWindow) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.setRelativeMouseMode(true));
    EXPECT_TRUE(w.getRelativeMouseMode());

    auto t = std::make_shared<int>(1);
    EXPECT_TRUE(Mouse::setRelativeTransform(holding(t)));
    EXPECT_TRUE(Mouse::setRelativeTransform(Sdlx::Mouse::TransformFunction()));
    EXPECT_TRUE(w.setRelativeMouseMode(false));
}

TEST_F(MouseWithVideoTest, EmptyWindowRelativeModeFails) {
    Sdlx::Window empty;
    SDL_SetError("unchanged");
    EXPECT_FALSE(empty.setRelativeMouseMode(true));
    EXPECT_STREQ(SDL_GetError(), "Invalid window");
    EXPECT_FALSE(empty.getRelativeMouseMode());
}

TEST_F(MouseLifetime, FocusHandleEmptiesWhenVideoQuits) {
    SDL_Window *raw = SDL_CreateWindow("test", 64, 48, 0);
    ASSERT_NE(raw, nullptr);
    Sdlx::Window f = Mouse::getFocus();
    EXPECT_EQ(f.get(), raw);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_FALSE(f);
    EXPECT_EQ(f.get(), nullptr);
}

TEST_F(MouseLifetime, TransformCallableIsReleasedAfterQuit) {
    auto t = std::make_shared<int>(1);
    std::weak_ptr<int> wt = t;
    EXPECT_TRUE(Mouse::setRelativeTransform(holding(t)));
    t.reset();
    SDL_Quit();
    EXPECT_FALSE(wt.expired());
    EXPECT_TRUE(Mouse::setRelativeTransform(Sdlx::Mouse::TransformFunction()));
    EXPECT_TRUE(wt.expired());
}

TEST_F(MouseLifetime, WarpRefusesADestroyedWindow) {
    Sdlx::Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Sdlx::Window b = Sdlx::Window::borrow(w.get());
    w.reset();
    SDL_SetError("unchanged");
    EXPECT_FALSE(b.warpMouse(1.0f, 1.0f));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
}
