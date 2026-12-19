// Tests for Window. These run headless: the tests that need a window use SDL's dummy video driver, which creates
// windows without a display. If the driver isn't available, those tests are skipped.
//
// A test can tell whether a window was destroyed by looking up its ID: SDL_GetWindowFromID returns nullptr for a
// destroyed window.

#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Window.h>

#include "Lifetime.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<Window>, "Window must not be copyable");
static_assert(noexcept(std::declval<Window const &>().getICCProfile()), "Window::getICCProfile must not throw");
static_assert(
    std::is_same_v<Window::HitTestCallback, std::function<Window::HitTestResult(Window &, SDL_Point const &)>>,
    "A hit-test callback takes the window and the point, and returns a Window::HitTestResult");
static_assert(noexcept(std::declval<Window &>().setHitTest(Window::HitTestCallback())),
              "Window::setHitTest must not throw");

namespace {

// True if T::setHitTest can be called with a raw SDL_HitTest and its userdata
template <typename T, typename = void> struct TakesRawHitTest : std::false_type {};
template <typename T>
struct TakesRawHitTest<T, std::void_t<decltype(std::declval<T &>().setHitTest(std::declval<SDL_HitTest>(), nullptr))>>
    : std::true_type {};

} // namespace

static_assert(!TakesRawHitTest<Window>::value, "Window::setHitTest must not take a raw SDL_HitTest");
static_assert(!std::is_copy_assignable_v<Window>, "Window must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<Window>, "Window must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Window>, "Window must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Window>, "Window must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Window *, Window>, "Taking ownership must be explicit");
static_assert(!std::is_constructible_v<Window, SDL_PropertiesID>, "Raw property IDs must not create a window");
static_assert(!std::is_convertible_v<Sdlx::Properties const &, Window>, "Creating from properties must be explicit");
static_assert(!std::is_convertible_v<Window, bool>, "operator bool must be explicit");
static_assert(noexcept(Window::borrow(nullptr)));

// These need no video subsystem.

TEST(WindowTest, DefaultOwnsNothing) {
    Window w;
    EXPECT_EQ(w.get(), nullptr);
    EXPECT_FALSE(w);
    EXPECT_EQ(w.release(), nullptr);
}

TEST(WindowTest, AccessorsFailWithoutAWindow) {
    Window w;
    int width = 0;
    int height = 0;
    EXPECT_EQ(w.getID(), 0u);
    EXPECT_EQ(w.getFlags(), Sdlx::Window::Flags{});
    EXPECT_FALSE(w.getProperties());
    EXPECT_FALSE(w.getParent());
    EXPECT_FALSE(w.setTitle("title"));
    EXPECT_FALSE(w.setSize(10, 10));
    EXPECT_FALSE(w.getSize(width, height));
    EXPECT_FALSE(w.show());
    EXPECT_FALSE(w.getSurface());
    EXPECT_FALSE(w.hasSurface());
    EXPECT_TRUE(w.getICCProfile().empty());
    EXPECT_FALSE(w.createPopup(0, 0, 10, 10, Sdlx::Window::Flags::TOOLTIP));

    // SDL_CreatePopupWindow would initialize the video subsystem
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST(WindowTest, DestroyingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        Window w;
        w.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

// Initializes the video subsystem with the dummy driver for each test
class WindowWithVideoTest : public ::testing::Test {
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

    // Returns a new hidden window
    static SDL_Window *newWindow() { return SDL_CreateWindow("test", 64, 48, SDL_WINDOW_HIDDEN); }

    // Returns true if the window with the ID exists
    static bool exists(SDL_WindowID id) { return id != 0 && SDL_GetWindowFromID(id) != nullptr; }

  private:
    bool initialized_ = false;
};

} // namespace

TEST_F(WindowWithVideoTest, CreatesAWindow) {
    Window w("title", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    EXPECT_STREQ(w.getTitle(), "title");
    int width = 0;
    int height = 0;
    EXPECT_TRUE(w.getSize(width, height));
    EXPECT_EQ(width, 64);
    EXPECT_EQ(height, 48);
    EXPECT_TRUE(Sdlx::hasAny(w.getFlags(), Sdlx::Window::Flags::HIDDEN));
}

TEST_F(WindowWithVideoTest, CreatesAWindowWithProperties) {
    Sdlx::Properties props = Sdlx::Properties::create();
    ASSERT_TRUE(props);
    props.setString(SDL_PROP_WINDOW_CREATE_TITLE_STRING, "props");
    props.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 32);
    props.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
    props.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    Window w(props);
    ASSERT_TRUE(w);
    EXPECT_STREQ(w.getTitle(), "props");
    int width = 0;
    int height = 0;
    EXPECT_TRUE(w.getSize(width, height));
    EXPECT_EQ(width, 32);
    EXPECT_EQ(height, 16);
}

TEST_F(WindowWithVideoTest, DestructorDestroysTheWindow) {
    SDL_WindowID id = 0;
    {
        Window w(newWindow());
        ASSERT_TRUE(w);
        id = w.getID();
        EXPECT_TRUE(exists(id));
    }
    EXPECT_FALSE(exists(id));
}

TEST_F(WindowWithVideoTest, MoveConstructionTransfersOwnership) {
    SDL_Window *raw = newWindow();
    ASSERT_NE(raw, nullptr);
    SDL_WindowID id = SDL_GetWindowID(raw);
    {
        Window a(raw);
        Window b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        EXPECT_TRUE(exists(id));
    }
    EXPECT_FALSE(exists(id));
}

TEST_F(WindowWithVideoTest, MoveAssignmentDestroysTheOldWindow) {
    SDL_Window *first = newWindow();
    SDL_Window *second = newWindow();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    SDL_WindowID firstID = SDL_GetWindowID(first);
    SDL_WindowID secondID = SDL_GetWindowID(second);
    {
        Window a(first);
        Window b(second);
        a = std::move(b);
        EXPECT_FALSE(exists(firstID));
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_TRUE(exists(secondID));
    }
    EXPECT_FALSE(exists(secondID));
}

TEST_F(WindowWithVideoTest, SelfMoveAssignmentKeepsTheWindow) {
    SDL_Window *raw = newWindow();
    ASSERT_NE(raw, nullptr);
    SDL_WindowID id = SDL_GetWindowID(raw);
    Window w(raw);
    Window &alias = w;
    w = std::move(alias);
    EXPECT_EQ(w.get(), raw);
    EXPECT_TRUE(exists(id));
}

TEST_F(WindowWithVideoTest, ReleaseGivesUpOwnership) {
    SDL_Window *raw = newWindow();
    ASSERT_NE(raw, nullptr);
    SDL_WindowID id = SDL_GetWindowID(raw);
    {
        Window w(raw);
        EXPECT_EQ(w.release(), raw);
        EXPECT_EQ(w.get(), nullptr);
    }
    EXPECT_TRUE(exists(id));
    SDL_DestroyWindow(raw);
}

TEST_F(WindowWithVideoTest, ResetDestroysTheOldWindow) {
    SDL_Window *first = newWindow();
    SDL_Window *second = newWindow();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    SDL_WindowID firstID = SDL_GetWindowID(first);
    SDL_WindowID secondID = SDL_GetWindowID(second);
    Window w(first);
    w.reset(second);
    EXPECT_FALSE(exists(firstID));
    EXPECT_EQ(w.get(), second);
    w.reset();
    EXPECT_FALSE(exists(secondID));
    EXPECT_EQ(w.get(), nullptr);
}

TEST_F(WindowWithVideoTest, ResetToTheSameWindowKeepsIt) {
    SDL_Window *raw = newWindow();
    ASSERT_NE(raw, nullptr);
    SDL_WindowID id = SDL_GetWindowID(raw);
    Window w(raw);
    w.reset(raw);
    EXPECT_EQ(w.get(), raw);
    EXPECT_TRUE(exists(id));
}

TEST_F(WindowWithVideoTest, SwapExchangesWindows) {
    SDL_Window *first = newWindow();
    SDL_Window *second = newWindow();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Window a(first);
    Window b(second);
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(b.get(), second);
}

TEST_F(WindowWithVideoTest, Title) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.setTitle("new title"));
    EXPECT_STREQ(w.getTitle(), "new title");
}

TEST_F(WindowWithVideoTest, Size) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.setSize(100, 80));
    EXPECT_TRUE(w.sync());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(w.getSize(width, height));
    EXPECT_EQ(width, 100);
    EXPECT_EQ(height, 80);
    EXPECT_TRUE(w.getSizeInPixels(width, height));
    EXPECT_GT(width, 0);
    EXPECT_GT(height, 0);
}

TEST_F(WindowWithVideoTest, MinimumAndMaximumSize) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    int width = 0;
    int height = 0;
    EXPECT_TRUE(w.setMinimumSize(20, 10));
    EXPECT_TRUE(w.getMinimumSize(width, height));
    EXPECT_EQ(width, 20);
    EXPECT_EQ(height, 10);
    EXPECT_TRUE(w.setMaximumSize(200, 100));
    EXPECT_TRUE(w.getMaximumSize(width, height));
    EXPECT_EQ(width, 200);
    EXPECT_EQ(height, 100);
}

TEST_F(WindowWithVideoTest, AspectRatio) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    float minAspect = 0.0f;
    float maxAspect = 0.0f;
    EXPECT_TRUE(w.setAspectRatio(1.0f, 2.0f));
    EXPECT_TRUE(w.getAspectRatio(minAspect, maxAspect));
    EXPECT_FLOAT_EQ(minAspect, 1.0f);
    EXPECT_FLOAT_EQ(maxAspect, 2.0f);
}

TEST_F(WindowWithVideoTest, ShowAndHide) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.show());
    EXPECT_FALSE(Sdlx::hasAny(w.getFlags(), Sdlx::Window::Flags::HIDDEN));
    EXPECT_TRUE(w.hide());
    EXPECT_TRUE(Sdlx::hasAny(w.getFlags(), Sdlx::Window::Flags::HIDDEN));
}

TEST_F(WindowWithVideoTest, Properties) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.getProperties());
    EXPECT_FALSE(w.getProperties().owns());
    EXPECT_EQ(w.getProperties().get(), SDL_GetWindowProperties(w.get()));
}

TEST_F(WindowWithVideoTest, PropertiesOutliveABorrowedHandle) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    {
        Sdlx::Properties a = w.getProperties();
        EXPECT_TRUE(a.setNumber("sdlx.test", 42));
    }
    Sdlx::Properties b = w.getProperties();
    EXPECT_EQ(b.getNumber("sdlx.test"), 42);
    EXPECT_FALSE(b.owns());
}

TEST(WindowTest, HitTestFailsWithoutAWindow) {
    Window w;
    int calls = 0;
    SDL_ClearError();
    EXPECT_FALSE(w.setHitTest([&calls](Window &, SDL_Point const &) {
        ++calls;
        return Window::HitTestResult::DRAGGABLE;
    }));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(w.setHitTest({}));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'window' is invalid");
    EXPECT_EQ(calls, 0);
}

// The dummy driver has no hit testing, so only the refusal can be tested here: the callable must not stay with the
// window when SDL turns it down.
TEST_F(WindowWithVideoTest, HitTestRefusedByTheDriverKeepsNothing) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    auto marker = std::make_shared<int>(0);
    SDL_ClearError();
    EXPECT_FALSE(w.setHitTest([marker](Window &, SDL_Point const &) {
        ++*marker;
        return Window::HitTestResult::DRAGGABLE;
    }));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    EXPECT_EQ(marker.use_count(), 1);
    EXPECT_EQ(*marker, 0);
    SDL_ClearError();
    EXPECT_FALSE(w.setHitTest({}));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    EXPECT_TRUE(w);
}

TEST_F(WindowWithVideoTest, Surface) {
    Window w(newWindow());
    ASSERT_TRUE(w);
    EXPECT_FALSE(w.hasSurface());
    Sdlx::Surface surface = w.getSurface();
    ASSERT_TRUE(surface);
    EXPECT_FALSE(surface.owns());
    EXPECT_TRUE(w.hasSurface());
    EXPECT_EQ(surface->w, 64);
    EXPECT_EQ(surface->h, 48);
    EXPECT_TRUE(SDL_FillSurfaceRect(surface.get(), nullptr, SDL_MapSurfaceRGB(surface.get(), 255, 0, 0)));
    EXPECT_TRUE(w.updateSurface());
    SDL_Rect rect{0, 0, 8, 8};
    EXPECT_TRUE(w.updateSurfaceRects(&rect, 1));
    EXPECT_TRUE(w.destroySurface());
    EXPECT_FALSE(w.hasSurface());
}

namespace {

// Brings video up with the dummy driver, held by a Subsystem, for each test
class WindowLifetime : public ::testing::Test {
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

    // Returns a hidden 16x16 child of the parent
    static Window newChild(Window const &parent) {
        Sdlx::Properties p = Sdlx::Properties::create();
        p.setPointer(SDL_PROP_WINDOW_CREATE_PARENT_POINTER, parent.get());
        p.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
        p.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16);
        p.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
        return Window(p);
    }

    static Window newTopLevel() { return Window("test", 64, 48, Sdlx::Window::Flags::HIDDEN); }

    Sdlx::Subsystem video_;
};

} // namespace

TEST_F(WindowLifetime, ChildCascade) {
    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    Window g = newChild(c);
    ASSERT_TRUE(g);
    EXPECT_EQ(c.getParent().get(), p.get());
    p.reset();
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_EQ(g.get(), nullptr);
    EXPECT_FALSE(c);
    EXPECT_FALSE(c.owns());
    EXPECT_EQ(c.getID(), 0u);
    SDL_SetError("unchanged");
    c.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    g.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(WindowLifetime, DeadOwnerFailsLikeEmpty) {
    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    p.reset();
    EXPECT_FALSE(c.setTitle("x"));
    EXPECT_FALSE(c.getParent());
    EXPECT_FALSE(c.getSurface());
    EXPECT_TRUE(c.getICCProfile().empty());
    Window popup = c.createPopup(0, 0, 8, 8, Sdlx::Window::Flags::TOOLTIP);
    EXPECT_FALSE(popup);
}

TEST_F(WindowLifetime, BorrowObservesWithoutOwning) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    SDL_Window *raw = w.get();
    SDL_WindowID id = w.getID();
    Window b = Window::borrow(raw);
    EXPECT_EQ(b.get(), raw);
    EXPECT_TRUE(b);
    EXPECT_FALSE(b.owns());
    EXPECT_TRUE(w.owns());

    Window m(std::move(b));
    EXPECT_TRUE(m);
    EXPECT_FALSE(m.owns());

    swap(w, m);
    EXPECT_FALSE(w.owns());
    EXPECT_TRUE(m.owns());
    swap(w, m);
    EXPECT_TRUE(w.owns());
    EXPECT_FALSE(m.owns());

    {
        Window other = Window::borrow(raw);
        EXPECT_TRUE(other);
    }
    EXPECT_EQ(SDL_GetWindowFromID(id), raw);

    Window r = Window::borrow(raw);
    EXPECT_EQ(r.release(), raw);
    EXPECT_FALSE(r);
    EXPECT_EQ(SDL_GetWindowFromID(id), raw);

    Window none = Window::borrow(nullptr);
    EXPECT_FALSE(none);
}

TEST_F(WindowLifetime, BorrowedHandleEmptiesWhenOwnerDestroys) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Window b = Window::borrow(w.get());
    ASSERT_TRUE(b);
    w.reset();
    EXPECT_FALSE(b);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    Window b2 = Window::borrow(nullptr);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(WindowLifetime, BorrowedHandleEmptiesAfterQuit) {
    SDL_Window *raw = SDL_CreateWindow("test", 64, 48, SDL_WINDOW_HIDDEN);
    ASSERT_NE(raw, nullptr);
    Window b = Window::borrow(raw);
    ASSERT_TRUE(b);
    SDL_Quit();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
}

TEST_F(WindowLifetime, GetParentIsBorrowed) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    EXPECT_FALSE(w.getParent());

    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    Window parent = c.getParent();
    EXPECT_EQ(parent.get(), p.get());
    EXPECT_FALSE(parent.owns());
    p.reset();
    EXPECT_FALSE(parent);
}

TEST_F(WindowLifetime, OwnerAfterQuitIsEmpty) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Window w2 = newTopLevel();
    ASSERT_TRUE(w2);
    SDL_Quit();
    EXPECT_FALSE(w);
    EXPECT_FALSE(w.owns());
    EXPECT_EQ(w.get(), nullptr);
    w.reset();
}

namespace {

// Adds a pre-destroy step to a raw window
void addStep(SDL_Window *raw, std::function<void()> step) {
    auto state = Sdlx::detail::getObjectState(SDL_GetWindowProperties(raw));
    ASSERT_NE(state, nullptr);
    state->addPreDestroyStep(std::move(step));
}

// What a step saw while it ran
struct StepProbe {
    int counter = 0;
    bool idResolved = false;
    bool borrowNonEmpty = false;
};

void addProbe(SDL_Window *raw, StepProbe &probe) {
    SDL_WindowID id = SDL_GetWindowID(raw);
    addStep(raw, [&probe, raw, id] {
        ++probe.counter;
        probe.idResolved = SDL_GetWindowFromID(id) != nullptr;
        Window b = Window::borrow(raw);
        probe.borrowNonEmpty = static_cast<bool>(b);
    });
}

int indexOf(std::vector<std::string> const &order, std::string const &name) {
    for (std::size_t i = 0; i < order.size(); ++i) {
        if (order[i] == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

} // namespace

TEST_F(WindowLifetime, PreDestroyStepRunsOnDestructor) {
    StepProbe probe;
    SDL_WindowID id = 0;
    {
        Window w = newTopLevel();
        ASSERT_TRUE(w);
        id = SDL_GetWindowID(w.get());
        addProbe(w.get(), probe);
    }
    EXPECT_EQ(probe.counter, 1);
    EXPECT_TRUE(probe.idResolved);
    EXPECT_TRUE(probe.borrowNonEmpty);
    EXPECT_EQ(SDL_GetWindowFromID(id), nullptr);
}

TEST_F(WindowLifetime, PreDestroyStepRunsOnReset) {
    StepProbe probe;
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    SDL_WindowID id = SDL_GetWindowID(w.get());
    addProbe(w.get(), probe);
    w.reset();
    EXPECT_EQ(probe.counter, 1);
    EXPECT_TRUE(probe.idResolved);
    EXPECT_TRUE(probe.borrowNonEmpty);
    EXPECT_EQ(SDL_GetWindowFromID(id), nullptr);
}

TEST_F(WindowLifetime, PreDestroyStepRunsOnResetToOther) {
    StepProbe probe;
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    SDL_WindowID id = SDL_GetWindowID(w.get());
    addProbe(w.get(), probe);
    w.reset(SDL_CreateWindow("other", 16, 16, SDL_WINDOW_HIDDEN));
    EXPECT_EQ(probe.counter, 1);
    EXPECT_TRUE(probe.idResolved);
    EXPECT_TRUE(probe.borrowNonEmpty);
    EXPECT_EQ(SDL_GetWindowFromID(id), nullptr);
}

TEST_F(WindowLifetime, PreDestroyStepRunsOnMoveAssignment) {
    StepProbe probe;
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    SDL_WindowID id = SDL_GetWindowID(w.get());
    addProbe(w.get(), probe);
    w = Window("o", 16, 16, Sdlx::Window::Flags::HIDDEN);
    EXPECT_EQ(probe.counter, 1);
    EXPECT_TRUE(probe.idResolved);
    EXPECT_TRUE(probe.borrowNonEmpty);
    EXPECT_EQ(SDL_GetWindowFromID(id), nullptr);
}

TEST_F(WindowLifetime, DescendantStepsRunFirst) {
    std::vector<std::string> order;
    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    Window g = newChild(c);
    ASSERT_TRUE(g);

    Sdlx::Properties props = Sdlx::Properties::create();
    props.setPointer(SDL_PROP_WINDOW_CREATE_PARENT_POINTER, p.get());
    props.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    props.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16);
    props.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
    SDL_Window *d = SDL_CreateWindowWithProperties(props.get());
    ASSERT_NE(d, nullptr);

    addStep(p.get(), [&order] { order.push_back("P"); });
    addStep(c.get(), [&order] { order.push_back("C"); });
    addStep(g.get(), [&order] { order.push_back("G"); });
    addStep(d, [&order] { order.push_back("D"); });

    p.reset();
    ASSERT_EQ(order.size(), 4u);
    EXPECT_EQ(std::count(order.begin(), order.end(), "P"), 1);
    EXPECT_EQ(std::count(order.begin(), order.end(), "C"), 1);
    EXPECT_EQ(std::count(order.begin(), order.end(), "G"), 1);
    EXPECT_EQ(std::count(order.begin(), order.end(), "D"), 1);
    EXPECT_LT(indexOf(order, "G"), indexOf(order, "C"));
    EXPECT_LT(indexOf(order, "C"), indexOf(order, "P"));
    EXPECT_LT(indexOf(order, "D"), indexOf(order, "P"));
    EXPECT_EQ(order.back(), "P");
    EXPECT_FALSE(c);
    EXPECT_FALSE(g);
    c.reset();
    g.reset();
    EXPECT_EQ(order.size(), 4u);
}

TEST_F(WindowLifetime, DestroyingAChildRunsItsSubtreeOnly) {
    std::vector<std::string> order;
    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    Window g = newChild(c);
    ASSERT_TRUE(g);
    addStep(p.get(), [&order] { order.push_back("P"); });
    addStep(c.get(), [&order] { order.push_back("C"); });
    addStep(g.get(), [&order] { order.push_back("G"); });

    c.reset();
    EXPECT_EQ(order, (std::vector<std::string>{"G", "C"}));
    EXPECT_TRUE(p);
    p.reset();
    EXPECT_EQ(order, (std::vector<std::string>{"G", "C", "P"}));
}

TEST_F(WindowLifetime, ReleaseKeepsStepsUnrun) {
    int counter = 0;
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    addStep(w.get(), [&counter] { ++counter; });
    SDL_Window *raw = w.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_EQ(counter, 0);
    SDL_DestroyWindow(raw);
    EXPECT_EQ(counter, 0);
}

TEST_F(WindowLifetime, SurfaceIsBorrowed) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    int rc = 0;
    {
        Sdlx::Surface s = w.getSurface();
        if (!s) {
            GTEST_SKIP() << SDL_GetError();
        }
        EXPECT_FALSE(s.owns());
        EXPECT_EQ(s.get(), SDL_GetWindowSurface(w.get()));
        rc = s.get()->refcount;
        {
            Sdlx::Surface c = s;
            EXPECT_EQ(s.get()->refcount, rc);
        }
    }
    EXPECT_EQ(SDL_GetWindowSurface(w.get())->refcount, rc);
}

TEST_F(WindowLifetime, SurfaceEmptiesWhenReplacedAfterResize) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Sdlx::Surface s = w.getSurface();
    if (!s) {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_TRUE(w.setSize(80, 60));
    EXPECT_TRUE(s);
    Sdlx::Surface t = w.getSurface();
    EXPECT_FALSE(s);
    ASSERT_TRUE(t);
    int pw = 0;
    int ph = 0;
    ASSERT_TRUE(SDL_GetWindowSizeInPixels(w.get(), &pw, &ph));
    EXPECT_EQ(t.get()->w, pw);
}

TEST_F(WindowLifetime, SurfaceEmptiesOnDestroySurface) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Sdlx::Surface s = w.getSurface();
    if (!s) {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_TRUE(w.destroySurface());
    EXPECT_FALSE(s);
}

TEST_F(WindowLifetime, SurfaceEmptiesWithWindow) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Sdlx::Surface s = w.getSurface();
    if (!s) {
        GTEST_SKIP() << SDL_GetError();
    }
    w.reset();
    EXPECT_FALSE(s);
}

TEST_F(WindowLifetime, ChildSurfaceEmptiesWithParent) {
    Window p = newTopLevel();
    ASSERT_TRUE(p);
    Window c = newChild(p);
    ASSERT_TRUE(c);
    Sdlx::Surface s = c.getSurface();
    if (!s) {
        GTEST_SKIP() << SDL_GetError();
    }
    p.reset();
    EXPECT_FALSE(s);
    EXPECT_FALSE(c);
}

TEST_F(WindowLifetime, SurfaceEmptiesAfterQuit) {
    Window w = newTopLevel();
    ASSERT_TRUE(w);
    Sdlx::Surface s = w.getSurface();
    if (!s) {
        GTEST_SKIP() << SDL_GetError();
    }
    SDL_Quit();
    EXPECT_FALSE(s);
}

namespace {

class WindowLifetimeHold : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    }

    void TearDown() override { SDL_Quit(); }
};

} // namespace

TEST_F(WindowLifetimeHold, CreatingConstructorHoldsVideo) {
    Window a("a", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!a) {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    Window b("b", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(b);
    a.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    b.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, PropertiesConstructorHoldsVideo) {
    Sdlx::Properties props = Sdlx::Properties::create();
    props.setString(SDL_PROP_WINDOW_CREATE_TITLE_STRING, "p");
    props.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    props.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16);
    props.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
    Window w(props);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    w.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, AdoptingConstructorHoldsVideo) {
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    if (!video) {
        GTEST_SKIP() << SDL_GetError();
    }
    Window w(SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN));
    ASSERT_TRUE(w);
    video.reset();
    EXPECT_TRUE(w);
    EXPECT_TRUE(w.owns());
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    w.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, RawInitQuitPairKeepsWindow) {
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_TRUE(w);
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    w.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, BorrowTakesNoHold) {
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    if (!video) {
        GTEST_SKIP() << SDL_GetError();
    }
    SDL_Window *raw = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_NE(raw, nullptr);
    Window b = Window::borrow(raw);
    EXPECT_TRUE(b);
    EXPECT_FALSE(b.owns());
    video.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(b);
}

TEST_F(WindowLifetimeHold, FailedHoldCreatesNothing) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    EXPECT_FALSE(w);
    EXPECT_NE(SDL_GetError()[0], '\0');
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, FailedCreationKeepsError) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN | Sdlx::Window::Flags::MODAL);
    EXPECT_FALSE(w);
    EXPECT_NE(std::string(SDL_GetError()).find("Modal"), std::string::npos);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, StaleHoldQuitsNothing) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    SDL_Quit();
    EXPECT_FALSE(w);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    w.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(WindowLifetimeHold, SessionRunsStepsBeforeQuit) {
    int runs = 0;
    bool aliveInStep = false;
    Window w;
    {
        Sdlx::Session session(Sdlx::InitFlags::VIDEO);
        if (!session) {
            GTEST_SKIP() << SDL_GetError();
        }
        w = Window("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
        ASSERT_TRUE(w);
        SDL_WindowID id = w.getID();
        auto state = Sdlx::detail::getObjectState(SDL_GetWindowProperties(w.get()));
        ASSERT_NE(state, nullptr);
        state->addPreDestroyStep([&] {
            ++runs;
            aliveInStep = SDL_GetWindowFromID(id) != nullptr;
        });
    }
    EXPECT_EQ(runs, 1);
    EXPECT_TRUE(aliveInStep);
    EXPECT_FALSE(w);
    w.reset();
    EXPECT_EQ(runs, 1);
}

namespace {
class WindowLookup : public ::testing::Test {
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

TEST(WindowLookupWithoutVideo, FailsWithoutVideo) {
    // No earlier test in the process may leave video up; this suite runs after the file's other suites when the
    // executable runs as one process.
    SDL_Quit();
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(Window::getAll().empty());
    EXPECT_FALSE(Window::fromID(1));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_FALSE(Window::getGrabbed());
}

TEST_F(WindowLookup, GetAllReturnsBorrowedWindows) {
    Window a("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    Window b("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    std::vector<Window> all = Window::getAll();
    EXPECT_TRUE(std::any_of(all.begin(), all.end(), [&](Window const &w) { return w.get() == a.get(); }));
    EXPECT_TRUE(std::any_of(all.begin(), all.end(), [&](Window const &w) { return w.get() == b.get(); }));
    for (Window const &w : all) {
        EXPECT_FALSE(w.owns());
    }
    all.clear();
    EXPECT_TRUE(a);
    EXPECT_TRUE(b);
}

TEST_F(WindowLookup, FromIDFindsTheWindow) {
    Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Window f = Window::fromID(w.getID());
    EXPECT_EQ(f.get(), w.get());
    EXPECT_FALSE(f.owns());
    EXPECT_FALSE(Window::fromID(0));
    EXPECT_STREQ(SDL_GetError(), "Invalid window ID");
    SDL_WindowID id = w.getID();
    w.reset();
    EXPECT_FALSE(Window::fromID(id));
    EXPECT_STREQ(SDL_GetError(), "Invalid window ID");
}

TEST_F(WindowLookup, GetGrabbedReturnsTheGrabbingWindow) {
    EXPECT_FALSE(Window::getGrabbed());
    Window w("test", 64, 48, {});
    ASSERT_TRUE(w);
    EXPECT_TRUE(w.setKeyboardGrab(true));
    Window g = Window::getGrabbed();
    EXPECT_EQ(g.get(), w.get());
    EXPECT_FALSE(g.owns());
    EXPECT_TRUE(w.setKeyboardGrab(false));
    EXPECT_FALSE(Window::getGrabbed());
}

TEST_F(WindowLookup, BorrowedLookupsEmptyWhenTheWindowIsDestroyed) {
    Window w("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Window f = Window::fromID(w.getID());
    EXPECT_TRUE(f);
    w.reset();
    EXPECT_FALSE(f);
    EXPECT_EQ(f.get(), nullptr);
}
