// Tests for GLContext, the owning OpenGL context wrapper. These run headless. The tests of failures need no context.
// The tests that need one use SDL's offscreen video driver, which creates windows without a display and makes OpenGL
// contexts through EGL. Where it can't (for example, on Windows without an EGL library, or without the driver), those
// tests are skipped.

#include <Sdlx/GLContext.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <SDL3/SDL_opengl.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using Sdlx::GLContext;
using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<GLContext>, "GLContext must not be copyable");
static_assert(!std::is_copy_assignable_v<GLContext>, "GLContext must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GLContext>, "GLContext must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GLContext>, "GLContext must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GLContext>, "GLContext must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GLContext, GLContext>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<Window const &, GLContext>, "Creating a context must be explicit");
static_assert(!std::is_convertible_v<GLContext, bool>, "operator bool must be explicit");
static_assert(noexcept(GLContext::borrow(nullptr)));
static_assert(std::is_same_v<decltype(GLContext::getCurrent()), GLContext>);
static_assert(std::is_same_v<decltype(GLContext::getCurrentWindow()), Window>);

// These need no context.

TEST(GLContextTest, DefaultOwnsNothing)
{
    GLContext c;
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c);
    EXPECT_EQ(c.release(), nullptr);
    EXPECT_FALSE(c.isCurrent());
    EXPECT_FALSE(c.makeCurrent(Window()));
}

TEST(GLContextTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GLContext c;
        c.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(GLContextTest, NothingIsCurrentWithoutVideo)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(GLContext::getCurrent());
    EXPECT_FALSE(GLContext::getCurrentWindow());
    EXPECT_FALSE(GLContext::clearCurrent());
}

namespace
{

// Initializes the video subsystem with a headless driver for each test, or skips the test if the driver isn't
// available
class GLContextWithVideoTest : public ::testing::Test
{
  protected:
    void initialize(char const *driver)
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, driver);
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << "The " << driver << " video driver is not available: " << SDL_GetError();
        }
        videoInitialized_ = true;
    }

    // The window and context are destroyed before the video subsystem quits
    void TearDown() override
    {
        context_.reset();
        window_.reset();
        if (videoInitialized_)
        {
            GLContext::resetAttributes();
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    Window window_;
    GLContext context_;

  private:
    bool videoInitialized_ = false;
};

// Also creates an OpenGL window and a context with the offscreen driver, or skips the test if it can't
class GLContextWithContextTest : public GLContextWithVideoTest
{
  protected:
    void SetUp() override
    {
        initialize("offscreen");
        if (IsSkipped())
        {
            return;
        }
        window_ = Window("test", 8, 8, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (!window_)
        {
            GTEST_SKIP() << "The offscreen driver can't create an OpenGL window: " << SDL_GetError();
        }
        context_ = GLContext(window_);
        if (!context_)
        {
            GTEST_SKIP() << "The offscreen driver can't create an OpenGL context: " << SDL_GetError();
        }
    }
};

} // namespace

TEST_F(GLContextWithVideoTest, ContextNeedsAnOpenGLWindow)
{
    initialize("dummy");
    if (IsSkipped())
    {
        return;
    }
    window_ = Window("test", 8, 8, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(window_) << SDL_GetError();
    GLContext c(window_);
    EXPECT_FALSE(c);
}

TEST_F(GLContextWithVideoTest, Attributes)
{
    initialize("dummy");
    if (IsSkipped())
    {
        return;
    }
    EXPECT_TRUE(GLContext::setAttribute(SDL_GL_DOUBLEBUFFER, 1));
    GLContext::resetAttributes();
}

TEST_F(GLContextWithContextTest, CreatesACurrentContext)
{
    EXPECT_TRUE(context_.isCurrent());
    EXPECT_EQ(GLContext::getCurrent().get(), context_.get());
    EXPECT_EQ(GLContext::getCurrentWindow().get(), window_.get());
}

TEST_F(GLContextWithContextTest, MakeCurrentAndClearCurrent)
{
    EXPECT_TRUE(GLContext::clearCurrent());
    EXPECT_FALSE(context_.isCurrent());
    EXPECT_FALSE(GLContext::getCurrent());
    EXPECT_TRUE(context_.makeCurrent(window_)) << SDL_GetError();
    EXPECT_TRUE(context_.isCurrent());
}

TEST_F(GLContextWithContextTest, DestroyingTheCurrentContextClearsIt)
{
    ASSERT_TRUE(context_.isCurrent());
    context_.reset();
    EXPECT_FALSE(GLContext::getCurrent());
}

TEST_F(GLContextWithContextTest, Draws)
{
    using ClearColor = void(APIENTRY *)(GLfloat, GLfloat, GLfloat, GLfloat);
    using Clear = void(APIENTRY *)(GLbitfield);
    using ReadPixels = void(APIENTRY *)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    auto clearColor = reinterpret_cast<ClearColor>(GLContext::getProcAddress("glClearColor"));
    auto clear = reinterpret_cast<Clear>(GLContext::getProcAddress("glClear"));
    auto readPixels = reinterpret_cast<ReadPixels>(GLContext::getProcAddress("glReadPixels"));
    ASSERT_NE(clearColor, nullptr);
    ASSERT_NE(clear, nullptr);
    ASSERT_NE(readPixels, nullptr);

    clearColor(0.0f, 1.0f, 0.0f, 1.0f);
    clear(GL_COLOR_BUFFER_BIT);
    Uint8 pixel[4] = {};
    readPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    EXPECT_EQ(pixel[0], 0);
    EXPECT_EQ(pixel[1], 255);
    EXPECT_EQ(pixel[2], 0);
    EXPECT_TRUE(GLContext::swapWindow(window_)) << SDL_GetError();
}

TEST_F(GLContextWithContextTest, CurrentContextAttributes)
{
    int doubleBuffer = -1;
    EXPECT_TRUE(GLContext::getAttribute(SDL_GL_DOUBLEBUFFER, doubleBuffer)) << SDL_GetError();
    EXPECT_GE(doubleBuffer, 0);
    int interval = -2;
    if (GLContext::getSwapInterval(interval))
    {
        EXPECT_GE(interval, -1);
    }
    EXPECT_FALSE(GLContext::extensionSupported("GL_SDLX_not_an_extension"));
}

TEST_F(GLContextWithContextTest, MoveConstructionTransfersOwnership)
{
    SDL_GLContext raw = context_.get();
    GLContext moved(std::move(context_));
    EXPECT_EQ(context_.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(moved.get(), raw);
    EXPECT_TRUE(moved.isCurrent());
}

TEST_F(GLContextWithContextTest, MoveAssignmentDestroysTheOldContext)
{
    GLContext other(window_);
    ASSERT_TRUE(other) << SDL_GetError(); // now current
    SDL_GLContext raw = other.get();
    context_ = std::move(other);
    EXPECT_EQ(context_.get(), raw);
    EXPECT_EQ(other.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_TRUE(context_.isCurrent());
}

TEST_F(GLContextWithContextTest, SelfMoveAssignmentKeepsTheContext)
{
    SDL_GLContext raw = context_.get();
    GLContext &alias = context_;
    context_ = std::move(alias);
    EXPECT_EQ(context_.get(), raw);
}

TEST_F(GLContextWithContextTest, ReleaseGivesUpOwnership)
{
    SDL_GLContext raw = context_.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(context_);
    EXPECT_EQ(GLContext::getCurrent().get(), raw); // still current: it wasn't destroyed
    EXPECT_TRUE(SDL_GL_DestroyContext(raw));
}

TEST_F(GLContextWithContextTest, ResetToTheSameContextKeepsIt)
{
    SDL_GLContext raw = context_.get();
    context_.reset(raw);
    EXPECT_EQ(context_.get(), raw);
    EXPECT_TRUE(context_.isCurrent());
}

TEST_F(GLContextWithContextTest, SwapExchangesContexts)
{
    SDL_GLContext raw = context_.get();
    GLContext other;
    context_.swap(other);
    EXPECT_EQ(context_.get(), nullptr);
    EXPECT_EQ(other.get(), raw);
    using std::swap;
    swap(context_, other);
    EXPECT_EQ(context_.get(), raw);
    EXPECT_EQ(other.get(), nullptr);
}

namespace
{

// Uses the dummy video driver, and leaves SDL fully quit
class GLContextLifetimeHold : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    }

    void TearDown() override { SDL_Quit(); }
};

} // namespace

TEST_F(GLContextLifetimeHold, EmptyWindowTakesNoHold)
{
    GLContext c{Window()};
    EXPECT_FALSE(c);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(GLContextLifetimeHold, FailedContextLetsGoOfTheHold)
{
    Window w("w", 8, 8, SDL_WINDOW_HIDDEN);
    if (!w)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    GLContext c(w);
    EXPECT_FALSE(c);
    EXPECT_STREQ(SDL_GetError(), "The specified window isn't an OpenGL window");
    w.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(GLContextLifetimeHold, NothingIsCurrentWithoutVideo)
{
    GLContext cur = GLContext::getCurrent();
    EXPECT_FALSE(cur);
    EXPECT_FALSE(cur.owns());
    Window w = GLContext::getCurrentWindow();
    EXPECT_FALSE(w);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(GLContextLifetimeHold, NullHandlesMakeNoSdlCall)
{
    SDL_SetError("unchanged");
    GLContext b = GLContext::borrow(nullptr);
    GLContext n(nullptr);
    EXPECT_FALSE(b);
    EXPECT_FALSE(n);
    b.reset();
    n.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

namespace
{

class GLContextLifetime : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_)
        {
            GTEST_SKIP() << SDL_GetError();
        }
        window_ = Window("test", 8, 8, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        if (!window_)
        {
            GTEST_SKIP() << SDL_GetError();
        }
        context_ = GLContext(window_);
        if (!context_)
        {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override
    {
        context_.reset();
        window_.reset();
        video_.reset();
        SDL_Quit();
    }

    Sdlx::Subsystem video_;
    Window window_;
    GLContext context_;
};

} // namespace

TEST_F(GLContextLifetime, EmptyAfterQuit)
{
    SDL_Quit();
    EXPECT_FALSE(context_);
    EXPECT_EQ(context_.get(), nullptr);
    EXPECT_FALSE(context_.owns());
    EXPECT_FALSE(context_.isCurrent());
    EXPECT_FALSE(context_.makeCurrent(window_));
    SDL_SetError("unchanged");
    context_.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GLContextLifetime, OldSessionLeavesTheNewSessionAlone)
{
    GLContext old = std::move(context_);
    SDL_Quit();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    Sdlx::Subsystem video(SDL_INIT_VIDEO);
    if (!video)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    Window w("test", 8, 8, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!w)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    GLContext fresh(w);
    if (!fresh)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    SDL_SetError("unchanged");
    old.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_TRUE(fresh.isCurrent());
    fresh.reset();
    w.reset();
    video.reset();
}

TEST_F(GLContextLifetime, ContextHoldsVideo)
{
    video_.reset();
    window_.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(context_.owns());
    context_.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(GLContextLifetime, WindowDestroyedFirst)
{
    window_.reset();
    GLContext cur = GLContext::getCurrent();
    EXPECT_FALSE(cur);
    Window cw = GLContext::getCurrentWindow();
    EXPECT_FALSE(cw);
    EXPECT_TRUE(context_.owns());
    context_.reset();
    EXPECT_FALSE(context_);
}

TEST_F(GLContextLifetime, BorrowDoesNotOwn)
{
    SDL_GLContext raw = context_.get();
    {
        GLContext b = GLContext::borrow(raw);
        EXPECT_EQ(b.get(), raw);
        EXPECT_TRUE(b);
        EXPECT_FALSE(b.owns());
        EXPECT_TRUE(context_.owns());
    }
    EXPECT_TRUE(context_.isCurrent());
    GLContext b2 = GLContext::borrow(raw);
    GLContext m(std::move(b2));
    EXPECT_EQ(m.get(), raw);
    EXPECT_FALSE(m.owns());
    context_.swap(m);
    EXPECT_TRUE(m.owns());
    EXPECT_FALSE(context_.owns());
    context_.swap(m);
    EXPECT_TRUE(context_.owns());
    GLContext b3 = GLContext::borrow(raw);
    EXPECT_EQ(b3.release(), raw);
    EXPECT_FALSE(b3);
    EXPECT_TRUE(context_.isCurrent());
    SDL_SetError("unchanged");
    GLContext n = GLContext::borrow(nullptr);
    EXPECT_FALSE(n);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GLContextLifetime, BorrowedHandleEmptiesAfterQuit)
{
    GLContext b = GLContext::borrow(context_.get());
    SDL_Quit();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(GLContextLifetime, GetCurrentIsBorrowed)
{
    GLContext cur = GLContext::getCurrent();
    EXPECT_EQ(cur.get(), context_.get());
    EXPECT_FALSE(cur.owns());
    EXPECT_TRUE(cur.isCurrent());
    cur.reset();
    EXPECT_TRUE(context_.isCurrent());
    EXPECT_TRUE(GLContext::clearCurrent());
    GLContext none = GLContext::getCurrent();
    EXPECT_FALSE(none);
}

TEST_F(GLContextLifetime, GetCurrentWindowIsBorrowed)
{
    Window w = GLContext::getCurrentWindow();
    EXPECT_EQ(w.get(), window_.get());
    EXPECT_FALSE(w.owns());
    window_.reset();
    EXPECT_FALSE(w);
}

TEST_F(GLContextLifetime, StaleHoldQuitsNothing)
{
    SDL_Quit();
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        GTEST_SKIP() << SDL_GetError();
    }
    SDL_SetError("unchanged");
    context_.reset();
    window_.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
