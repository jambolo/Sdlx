// Tests for Renderer. These run headless: most use a software renderer that draws to an in-memory surface, and the
// tests of window renderers use SDL's dummy video driver, which creates windows without a display. If the driver isn't
// available, those tests are skipped.
//
// A test can tell whether a renderer was destroyed by asking for its name: SDL checks the pointer against its live
// renderers without dereferencing it, and returns nullptr for a destroyed one.

#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::Renderer;
using Sdlx::Surface;
using Sdlx::Texture;
using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<Renderer>, "Renderer must not be copyable");
static_assert(!std::is_copy_assignable_v<Renderer>, "Renderer must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<Renderer>, "Renderer must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Renderer>, "Renderer must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Renderer>, "Renderer must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Renderer *, Renderer>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<Window const &, Renderer>, "Creating a renderer must be explicit");
static_assert(!std::is_convertible_v<Surface const &, Renderer>, "Creating a renderer must be explicit");
static_assert(!std::is_constructible_v<Renderer, SDL_PropertiesID>, "Creating a renderer must take Properties");
static_assert(!std::is_convertible_v<Sdlx::Properties const &, Renderer>, "Creating a renderer must be explicit");
static_assert(!std::is_convertible_v<Renderer, bool>, "operator bool must be explicit");
static_assert(noexcept(Renderer::borrow(nullptr)));

// These need no renderer.

TEST(RendererTest, DefaultOwnsNothing) {
    Renderer r;
    EXPECT_EQ(r.get(), nullptr);
    EXPECT_FALSE(r);
    EXPECT_EQ(r.release(), nullptr);
}

TEST(RendererTest, AccessorsFailWithoutARenderer) {
    Renderer r;
    int width = 0;
    int height = 0;
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = 0;
    EXPECT_EQ(r.getName(), nullptr);
    EXPECT_FALSE(r.getProperties());
    EXPECT_FALSE(r.getWindow());
    EXPECT_FALSE(r.getOutputSize(width, height));
    EXPECT_FALSE(r.setDrawColor(1, 2, 3, 4));
    EXPECT_FALSE(r.getDrawColor(red, green, blue, alpha));
    EXPECT_FALSE(r.clear());
    EXPECT_FALSE(r.drawPoint(0.0f, 0.0f));
    EXPECT_FALSE(r.drawLine(0.0f, 0.0f, 1.0f, 1.0f));
    EXPECT_FALSE(r.fillRect(nullptr));
    EXPECT_FALSE(r.present());
    EXPECT_FALSE(r.flush());
    EXPECT_FALSE(r.readPixels());
    EXPECT_FALSE(r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 1, 1));
}

TEST(RendererTest, DestroyingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        Renderer r;
        r.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

constexpr int SIZE = 8;

// Returns true if the renderer exists
bool exists(SDL_Renderer *renderer) { return SDL_GetRendererName(renderer) != nullptr; }

// Provides an in-memory RGBA32 surface to draw to
class RendererWithSurfaceTest : public ::testing::Test {
  protected:
    void SetUp() override { ASSERT_TRUE(target_) << SDL_GetError(); }

    // Returns a new software renderer that draws to the surface
    SDL_Renderer *newRenderer() const { return SDL_CreateSoftwareRenderer(target_.get()); }

    // Returns the color of a pixel of the surface
    SDL_Color pixel(int x, int y) const {
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(target_.readPixel(x, y, color.r, color.g, color.b, color.a));
        return color;
    }

    Surface target_{SIZE, SIZE, SDL_PIXELFORMAT_RGBA32};
};

void expectColor(SDL_Color actual, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    EXPECT_EQ(actual.r, r);
    EXPECT_EQ(actual.g, g);
    EXPECT_EQ(actual.b, b);
}

} // namespace

TEST_F(RendererWithSurfaceTest, CreatesASoftwareRenderer) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_STREQ(r.getName(), SDL_SOFTWARE_RENDERER);
    EXPECT_TRUE(r.getProperties());
    EXPECT_FALSE(r.getProperties().owns());
    EXPECT_EQ(r.getProperties().get(), SDL_GetRendererProperties(r.get()));
    EXPECT_FALSE(r.getWindow());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getOutputSize(width, height));
    EXPECT_EQ(width, SIZE);
    EXPECT_EQ(height, SIZE);
}

TEST_F(RendererWithSurfaceTest, PropertiesOutliveABorrowedHandle) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    {
        Sdlx::Properties a = r.getProperties();
        EXPECT_TRUE(a.setNumber("sdlx.test", 42));
    }
    Sdlx::Properties b = r.getProperties();
    EXPECT_EQ(b.getNumber("sdlx.test"), 42);
    EXPECT_FALSE(b.owns());
}

TEST_F(RendererWithSurfaceTest, CreatingFromAnEmptySurfaceFails) {
    Renderer r{Surface()};
    EXPECT_FALSE(r);
}

TEST_F(RendererWithSurfaceTest, DestructorDestroysTheRenderer) {
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    {
        Renderer r(raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, MoveConstructionTransfersOwnership) {
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    {
        Renderer a(raw);
        Renderer b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, MoveAssignmentDestroysTheOldRenderer) {
    SDL_Renderer *first = newRenderer();
    SDL_Renderer *second = newRenderer();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Renderer a(first);
        Renderer b(second);
        a = std::move(b);
        EXPECT_FALSE(exists(first));
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_TRUE(exists(second));
    }
    EXPECT_FALSE(exists(second));
}

TEST_F(RendererWithSurfaceTest, SelfMoveAssignmentKeepsTheRenderer) {
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    Renderer r(raw);
    Renderer &alias = r;
    r = std::move(alias);
    EXPECT_EQ(r.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, ReleaseGivesUpOwnership) {
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    {
        Renderer r(raw);
        EXPECT_EQ(r.release(), raw);
        EXPECT_EQ(r.get(), nullptr);
    }
    EXPECT_TRUE(exists(raw));
    SDL_DestroyRenderer(raw);
}

TEST_F(RendererWithSurfaceTest, ResetDestroysTheOldRenderer) {
    SDL_Renderer *first = newRenderer();
    SDL_Renderer *second = newRenderer();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Renderer r(first);
    r.reset(second);
    EXPECT_FALSE(exists(first));
    EXPECT_EQ(r.get(), second);
    r.reset();
    EXPECT_FALSE(exists(second));
    EXPECT_EQ(r.get(), nullptr);
}

TEST_F(RendererWithSurfaceTest, ResetToTheSameRendererKeepsIt) {
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    Renderer r(raw);
    r.reset(raw);
    EXPECT_EQ(r.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, SwapExchangesRenderers) {
    SDL_Renderer *first = newRenderer();
    SDL_Renderer *second = newRenderer();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Renderer a(first);
    Renderer b(second);
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(b.get(), second);
}

TEST_F(RendererWithSurfaceTest, DrawColor) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
    std::uint8_t alpha = 0;
    EXPECT_TRUE(r.setDrawColor(10, 20, 30, 40));
    EXPECT_TRUE(r.getDrawColor(red, green, blue, alpha));
    EXPECT_EQ(red, 10);
    EXPECT_EQ(green, 20);
    EXPECT_EQ(blue, 30);
    EXPECT_EQ(alpha, 40);
    float redf = 0.0f;
    float greenf = 0.0f;
    float bluef = 0.0f;
    float alphaf = 0.0f;
    EXPECT_TRUE(r.setDrawColorFloat(1.0f, 0.5f, 0.0f, 1.0f));
    EXPECT_TRUE(r.getDrawColorFloat(redf, greenf, bluef, alphaf));
    EXPECT_FLOAT_EQ(redf, 1.0f);
    EXPECT_FLOAT_EQ(greenf, 0.5f);
    EXPECT_FLOAT_EQ(bluef, 0.0f);
    EXPECT_FLOAT_EQ(alphaf, 1.0f);
}

TEST_F(RendererWithSurfaceTest, DrawBlendModeAndColorScale) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    Sdlx::BlendMode blendMode = Sdlx::BlendMode::NONE;
    EXPECT_TRUE(r.setDrawBlendMode(Sdlx::BlendMode::BLEND));
    EXPECT_TRUE(r.getDrawBlendMode(blendMode));
    EXPECT_EQ(blendMode, Sdlx::BlendMode::BLEND);
    float scale = 0.0f;
    EXPECT_TRUE(r.setColorScale(2.0f));
    EXPECT_TRUE(r.getColorScale(scale));
    EXPECT_FLOAT_EQ(scale, 2.0f);
}

TEST_F(RendererWithSurfaceTest, ViewportClipAndScale) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    SDL_Rect rect{0, 0, 0, 0};
    EXPECT_FALSE(r.isViewportSet());
    SDL_Rect const viewport{1, 2, 3, 4};
    EXPECT_TRUE(r.setViewport(&viewport));
    EXPECT_TRUE(r.isViewportSet());
    EXPECT_TRUE(r.getViewport(rect));
    EXPECT_EQ(rect.x, 1);
    EXPECT_EQ(rect.y, 2);
    EXPECT_EQ(rect.w, 3);
    EXPECT_EQ(rect.h, 4);
    EXPECT_TRUE(r.setViewport(nullptr));
    EXPECT_FALSE(r.isViewportSet());

    EXPECT_FALSE(r.isClipEnabled());
    SDL_Rect const clip{0, 0, 2, 2};
    EXPECT_TRUE(r.setClipRect(&clip));
    EXPECT_TRUE(r.isClipEnabled());
    EXPECT_TRUE(r.getClipRect(rect));
    EXPECT_EQ(rect.w, 2);
    EXPECT_EQ(rect.h, 2);
    EXPECT_TRUE(r.setClipRect(nullptr));
    EXPECT_FALSE(r.isClipEnabled());

    float scaleX = 0.0f;
    float scaleY = 0.0f;
    EXPECT_TRUE(r.setScale(2.0f, 3.0f));
    EXPECT_TRUE(r.getScale(scaleX, scaleY));
    EXPECT_FLOAT_EQ(scaleX, 2.0f);
    EXPECT_FLOAT_EQ(scaleY, 3.0f);
}

TEST_F(RendererWithSurfaceTest, LogicalPresentation) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setLogicalPresentation(4, 4, Sdlx::Renderer::LogicalPresentation::STRETCH));
    int width = 0;
    int height = 0;
    Sdlx::Renderer::LogicalPresentation mode = Sdlx::Renderer::LogicalPresentation::DISABLED;
    EXPECT_TRUE(r.getLogicalPresentation(width, height, mode));
    EXPECT_EQ(width, 4);
    EXPECT_EQ(height, 4);
    EXPECT_EQ(mode, Sdlx::Renderer::LogicalPresentation::STRETCH);
    SDL_FRect rect{0.0f, 0.0f, 0.0f, 0.0f};
    EXPECT_TRUE(r.getLogicalPresentationRect(rect));
    EXPECT_FLOAT_EQ(rect.w, float(SIZE));
    EXPECT_FLOAT_EQ(rect.h, float(SIZE));
}

TEST_F(RendererWithSurfaceTest, ClearAndFillRect) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setDrawColor(255, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.setDrawColor(0, 0, 255, 255));
    SDL_FRect const rect{0.0f, 0.0f, 2.0f, 2.0f};
    EXPECT_TRUE(r.fillRect(&rect));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(0, 0), 0, 0, 255);
    expectColor(pixel(1, 1), 0, 0, 255);
    expectColor(pixel(3, 3), 255, 0, 0);
}

TEST_F(RendererWithSurfaceTest, PointsAndLines) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setDrawColor(0, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.setDrawColor(0, 255, 0, 255));
    EXPECT_TRUE(r.drawPoint(5.0f, 6.0f));
    EXPECT_TRUE(r.drawLine(0.0f, 3.0f, 7.0f, 3.0f));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(5, 6), 0, 255, 0);
    expectColor(pixel(0, 3), 0, 255, 0);
    expectColor(pixel(7, 3), 0, 255, 0);
    expectColor(pixel(0, 0), 0, 0, 0);
}

TEST_F(RendererWithSurfaceTest, DrawGeometry) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setDrawColor(0, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    SDL_FColor const white{1.0f, 1.0f, 1.0f, 1.0f};
    SDL_Vertex const vertices[] = {
        {{0.0f, 0.0f}, white, {0.0f, 0.0f}},
        {{float(SIZE), 0.0f}, white, {0.0f, 0.0f}},
        {{0.0f, float(SIZE)}, white, {0.0f, 0.0f}},
    };
    EXPECT_TRUE(r.drawGeometry(Texture(), vertices, 3, nullptr, 0));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(1, 1), 255, 255, 255);
    expectColor(pixel(SIZE - 1, SIZE - 1), 0, 0, 0);
}

TEST_F(RendererWithSurfaceTest, DrawDebugText) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.drawDebugText(0.0f, 0.0f, "A"));
    EXPECT_TRUE(r.flush());
}

TEST_F(RendererWithSurfaceTest, CreatesAndDrawsTextures) {
    Renderer r(target_);
    ASSERT_TRUE(r);

    Texture empty = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 2, 3);
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty.getRenderer().get(), r.get());
    EXPECT_EQ(empty->w, 2);
    EXPECT_EQ(empty->h, 3);

    Surface source(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(source.clear(1.0f, 0.0f, 1.0f, 1.0f));
    Texture texture = r.createTexture(source);
    ASSERT_TRUE(texture);
    EXPECT_TRUE(r.drawTexture(texture, nullptr, nullptr));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(4, 4), 255, 0, 255);

    Sdlx::Properties props = Sdlx::Properties::create();
    ASSERT_TRUE(props);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, 5);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, 6);
    Texture withProps = r.createTexture(props);
    ASSERT_TRUE(withProps);
    EXPECT_EQ(withProps->w, 5);
}

TEST_F(RendererWithSurfaceTest, DrawTextureRotatedAndTiled) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    Surface source(2, 2, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(source.clear(0.0f, 1.0f, 1.0f, 1.0f));
    Texture texture = r.createTexture(source);
    ASSERT_TRUE(texture);
    EXPECT_TRUE(r.drawTextureRotated(texture, nullptr, nullptr, 90.0, nullptr, Sdlx::FlipMode::HORIZONTAL));
    EXPECT_TRUE(r.drawTextureTiled(texture, nullptr, 1.0f, nullptr));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(7, 7), 0, 255, 255);
}

TEST_F(RendererWithSurfaceTest, RenderTarget) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    Texture target = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::TARGET, 2, 2);
    ASSERT_TRUE(target);
    EXPECT_FALSE(r.getTarget());
    EXPECT_TRUE(r.setTarget(target));
    EXPECT_EQ(r.getTarget().get(), target.get());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getCurrentOutputSize(width, height));
    EXPECT_EQ(width, 2);
    EXPECT_EQ(height, 2);
    EXPECT_TRUE(r.setDrawColor(255, 255, 0, 255));
    EXPECT_TRUE(r.clear());

    EXPECT_TRUE(r.setTarget(Texture()));
    EXPECT_FALSE(r.getTarget());
    EXPECT_TRUE(r.setDrawColor(0, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.drawTexture(target, nullptr, nullptr));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(0, 0), 255, 255, 0);
}

TEST_F(RendererWithSurfaceTest, ReadPixels) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setDrawColor(0, 128, 255, 255));
    EXPECT_TRUE(r.clear());
    SDL_Rect const rect{1, 1, 2, 3};
    Surface pixels = r.readPixels(&rect);
    ASSERT_TRUE(pixels);
    EXPECT_EQ(pixels->w, 2);
    EXPECT_EQ(pixels->h, 3);
    SDL_Color color{0, 0, 0, 0};
    EXPECT_TRUE(pixels.readPixel(0, 0, color.r, color.g, color.b, color.a));
    expectColor(color, 0, 128, 255);
}

TEST_F(RendererWithSurfaceTest, TextureSettings) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    Sdlx::Renderer::TextureAddressMode uMode = Sdlx::Renderer::TextureAddressMode::INVALID;
    Sdlx::Renderer::TextureAddressMode vMode = Sdlx::Renderer::TextureAddressMode::INVALID;
    EXPECT_TRUE(
        r.setTextureAddressMode(Sdlx::Renderer::TextureAddressMode::CLAMP, Sdlx::Renderer::TextureAddressMode::WRAP));
    EXPECT_TRUE(r.getTextureAddressMode(uMode, vMode));
    EXPECT_EQ(uMode, Sdlx::Renderer::TextureAddressMode::CLAMP);
    EXPECT_EQ(vMode, Sdlx::Renderer::TextureAddressMode::WRAP);
    Sdlx::ScaleMode scaleMode = Sdlx::ScaleMode::LINEAR;
    EXPECT_TRUE(r.setDefaultTextureScaleMode(Sdlx::ScaleMode::NEAREST));
    EXPECT_TRUE(r.getDefaultTextureScaleMode(scaleMode));
    EXPECT_EQ(scaleMode, Sdlx::ScaleMode::NEAREST);
}

namespace {

// Initializes the video subsystem with the dummy driver for each test
class RendererWithWindowTest : public ::testing::Test {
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

TEST_F(RendererWithWindowTest, CreatesARendererForAWindow) {
    Window window("test", 16, 12, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(window);
    Renderer r(window);
    ASSERT_TRUE(r) << SDL_GetError();
    EXPECT_EQ(r.getWindow().get(), window.get());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getOutputSize(width, height));
    EXPECT_EQ(width, 16);
    EXPECT_EQ(height, 12);
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.present());
}

TEST_F(RendererWithWindowTest, CreatesAWindowAndRenderer) {
    Window window;
    Renderer r;
    ASSERT_TRUE(Renderer::createWithWindow("test", 16, 12, Sdlx::Window::Flags::HIDDEN, window, r)) << SDL_GetError();
    ASSERT_TRUE(window);
    ASSERT_TRUE(r);
    EXPECT_EQ(r.getWindow().get(), window.get());
}

TEST_F(RendererWithWindowTest, CreateWithWindowReplacesTheOldOnes) {
    Window window;
    Renderer r;
    ASSERT_TRUE(Renderer::createWithWindow("first", 16, 12, Sdlx::Window::Flags::HIDDEN, window, r)) << SDL_GetError();
    SDL_WindowID oldWindowID = window.getID();
    ASSERT_TRUE(Renderer::createWithWindow("second", 16, 12, Sdlx::Window::Flags::HIDDEN, window, r)) << SDL_GetError();
    EXPECT_EQ(SDL_GetWindowFromID(oldWindowID), nullptr);
    EXPECT_STREQ(window.getTitle(), "second");
    EXPECT_EQ(r.getWindow().get(), window.get());
}

TEST_F(RendererWithWindowTest, WindowCanBeDestroyedFirst) {
    Window window("test", 16, 12, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(window);
    Renderer r(window);
    ASSERT_TRUE(r) << SDL_GetError();
    window.reset();
    r.reset(); // SDL frees the renderer, which the window's destruction already shut down
    EXPECT_EQ(r.get(), nullptr);
}

namespace {

// Initializes the video subsystem with the dummy driver for each test, and shuts SDL down after it
class RendererLifetime : public ::testing::Test {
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

    void expectFreed(SDL_Renderer *raw) {
        EXPECT_EQ(SDL_GetRendererName(raw), nullptr);
        EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
    }

    void expectHalfDestroyed(SDL_Renderer *raw) {
        EXPECT_EQ(SDL_GetRendererName(raw), nullptr);
        EXPECT_STREQ(SDL_GetError(), "Renderer's window has been destroyed, can't use further");
    }

    static Window makeChild(Window const &parent) {
        Sdlx::Properties p = Sdlx::Properties::create();
        p.setPointer(SDL_PROP_WINDOW_CREATE_PARENT_POINTER, parent.get());
        p.setBoolean(SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
        p.setNumber(SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16);
        p.setNumber(SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
        return Window(p);
    }

    Sdlx::Subsystem video_;
};

} // namespace

TEST_F(RendererLifetime, WindowDestroyedFirst) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Renderer *raw = r.get();
    w.reset();
    EXPECT_FALSE(r);
    EXPECT_EQ(r.get(), nullptr);
    EXPECT_FALSE(r.owns());
    EXPECT_EQ(r.getName(), nullptr);
    expectHalfDestroyed(raw);
    r.reset();
    expectFreed(raw);
}

TEST_F(RendererLifetime, ReleaseFreesTheLeftover) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Renderer *raw = r.get();
    w.reset();
    EXPECT_EQ(r.release(), nullptr);
    expectFreed(raw);
    EXPECT_FALSE(r);
}

TEST_F(RendererLifetime, MoveAssignmentFreesTheLeftover) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Renderer *raw = r.get();
    w.reset();
    r = Renderer{};
    expectFreed(raw);
}

TEST_F(RendererLifetime, DestructorFreesTheLeftover) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    SDL_Renderer *raw = nullptr;
    {
        Renderer r(w, SDL_SOFTWARE_RENDERER);
        ASSERT_TRUE(r) << SDL_GetError();
        raw = r.get();
        w.reset();
    }
    expectFreed(raw);
}

TEST_F(RendererLifetime, ChildCascade) {
    Window parent("p", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(parent);
    Window child = makeChild(parent);
    ASSERT_TRUE(child) << SDL_GetError();
    Renderer rc(child, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(rc) << SDL_GetError();
    SDL_Renderer *raw = rc.get();
    parent.reset();
    EXPECT_FALSE(rc);
    EXPECT_FALSE(child);
    rc.reset();
    expectFreed(raw);
}

TEST_F(RendererLifetime, RendererDestroyedFirst) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    r.reset();
    EXPECT_TRUE(w);
    EXPECT_EQ(SDL_GetRenderer(w.get()), nullptr);
    Renderer again(w, SDL_SOFTWARE_RENDERER);
    EXPECT_TRUE(again) << SDL_GetError();
}

TEST_F(RendererLifetime, DeadRendererFailsLikeEmpty) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    w.reset();
    EXPECT_FALSE(r.clear());
    EXPECT_FALSE(r.flush());
    Surface pixels = r.readPixels();
    EXPECT_FALSE(pixels);
    Texture texture = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 1, 1);
    EXPECT_FALSE(texture);
    EXPECT_FALSE(r.getProperties());
    EXPECT_FALSE(r.getWindow());
}

TEST_F(RendererLifetime, BorrowObservesWithoutOwning) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Renderer *raw = r.get();
    Renderer b = Renderer::borrow(raw);
    EXPECT_EQ(b.get(), raw);
    EXPECT_TRUE(b);
    EXPECT_FALSE(b.owns());
    EXPECT_TRUE(r.owns());
    {
        Renderer inner = Renderer::borrow(raw);
        EXPECT_TRUE(inner);
    }
    EXPECT_NE(SDL_GetRendererName(raw), nullptr);

    Renderer b2 = Renderer::borrow(raw);
    Renderer m(std::move(b2));
    EXPECT_TRUE(m);
    EXPECT_FALSE(m.owns());
    swap(r, m);
    EXPECT_TRUE(m.owns());
    EXPECT_FALSE(r.owns());
    swap(r, m);
    EXPECT_TRUE(r.owns());

    Renderer b3 = Renderer::borrow(raw);
    EXPECT_EQ(b3.release(), raw);
    EXPECT_FALSE(b3);
    EXPECT_NE(SDL_GetRendererName(raw), nullptr);

    SDL_SetError("unchanged");
    Renderer n = Renderer::borrow(nullptr);
    EXPECT_FALSE(n);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetime, BorrowedHandleEmptiesWhenOwnerDestroys) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    Renderer b = Renderer::borrow(r.get());
    ASSERT_TRUE(b);
    r.reset();
    EXPECT_FALSE(b);
    EXPECT_EQ(b.get(), nullptr);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetime, BorrowedHandleEmptiesWithWindow) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    Renderer b = Renderer::borrow(r.get());
    ASSERT_TRUE(b);
    w.reset();
    EXPECT_FALSE(b);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetime, BorrowOfHalfDestroyedIsEmpty) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Renderer *raw = r.get();
    w.reset();
    Renderer b = Renderer::borrow(raw);
    EXPECT_FALSE(b);
    EXPECT_FALSE(b.owns());
}

TEST_F(RendererLifetime, GetWindowIsBorrowed) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    Window got = r.getWindow();
    EXPECT_EQ(got.get(), w.get());
    EXPECT_FALSE(got.owns());
    w.reset();
    EXPECT_FALSE(got);

    Sdlx::Surface s(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(s);
    Renderer sr(s);
    ASSERT_TRUE(sr) << SDL_GetError();
    EXPECT_FALSE(sr.getWindow());
}

TEST_F(RendererLifetime, AdoptingHalfDestroyedFreesIt) {
    SDL_Window *rawWindow = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_NE(rawWindow, nullptr) << SDL_GetError();
    SDL_Renderer *rawRenderer = SDL_CreateRenderer(rawWindow, "software");
    ASSERT_NE(rawRenderer, nullptr) << SDL_GetError();
    SDL_DestroyWindow(rawWindow);
    Renderer r(rawRenderer);
    EXPECT_FALSE(r);
    expectFreed(rawRenderer);
}

TEST_F(RendererLifetime, SoftwareRendererDiesWithVideo) {
    Sdlx::Surface s(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(s);
    Renderer r(s);
    ASSERT_TRUE(r) << SDL_GetError();
    video_.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(r);
    SDL_SetError("unchanged");
    r.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetime, EmptyAfterQuit) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(w);
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    Sdlx::Surface s(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(s);
    Renderer sr(s);
    ASSERT_TRUE(sr) << SDL_GetError();
    {
        Renderer third(s);
        ASSERT_TRUE(third) << SDL_GetError();
        SDL_Quit();
        EXPECT_FALSE(r);
        EXPECT_FALSE(r.owns());
        EXPECT_FALSE(sr);
        EXPECT_FALSE(sr.owns());
        SDL_SetError("unchanged");
        r.reset();
        sr.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetime, SoftwareRendererHoldsItsSurface) {
    SDL_Surface *raw = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    Sdlx::Surface s(raw);
    ++raw->refcount; // the test's own reference
    Renderer r(s);
    ASSERT_TRUE(r) << SDL_GetError();
    EXPECT_EQ(raw->refcount, 3);
    s.reset();
    EXPECT_EQ(raw->refcount, 2);
    EXPECT_TRUE(r.setDrawColor(255, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.flush());
    std::uint8_t red = 0, green = 0, blue = 0, alpha = 0;
    EXPECT_TRUE(SDL_ReadSurfacePixel(raw, 0, 0, &red, &green, &blue, &alpha));
    EXPECT_EQ(red, 255);
    EXPECT_EQ(green, 0);
    EXPECT_EQ(blue, 0);
    r.reset();
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroySurface(raw);
}

TEST_F(RendererLifetime, SurfaceShareFollowsTheSurfaceKind) {
    SDL_Surface *raw = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    {
        Renderer a(SDL_CreateSoftwareRenderer(raw));
        ASSERT_TRUE(a) << SDL_GetError();
        EXPECT_EQ(raw->refcount, 2);
        a.reset();
        EXPECT_EQ(raw->refcount, 1);

        Sdlx::Surface b = Sdlx::Surface::borrow(raw);
        Renderer br(b);
        EXPECT_TRUE(br) << SDL_GetError();
        EXPECT_EQ(raw->refcount, 1);
        br.reset();
    }
    SDL_DestroySurface(raw);
}

namespace {
class RendererLifetimeHold : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    }

    void TearDown() override { SDL_Quit(); }
};
} // namespace

TEST_F(RendererLifetimeHold, WindowRendererHoldsVideo) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    w.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    r.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, SoftwareRendererTakesNoHold) {
    Sdlx::Surface s(8, 8, SDL_PIXELFORMAT_RGBA32);
    Renderer r(s);
    ASSERT_TRUE(r) << SDL_GetError();
    EXPECT_TRUE(r.clear());
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(r.flush());
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    r.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, CreateWithWindowIsBalanced) {
    Window window;
    Renderer r;
    if (!Renderer::createWithWindow("t", 16, 12, Sdlx::Window::Flags::HIDDEN, window, r)) {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_EQ(r.getWindow().get(), window.get());
    window.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    r.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, CreateWithWindowFailsWithoutVideo) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    Window window;
    Renderer r;
    EXPECT_FALSE(Renderer::createWithWindow("t", 16, 12, Sdlx::Window::Flags::HIDDEN, window, r));
    EXPECT_FALSE(window);
    EXPECT_FALSE(r);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, CreateWithWindowFailureKeepsTheError) {
    Window window;
    Renderer r;
    EXPECT_FALSE(
        Renderer::createWithWindow("t", 16, 12, Sdlx::Window::Flags::HIDDEN | Sdlx::Window::Flags::MODAL, window, r));
    EXPECT_NE(std::string(SDL_GetError()).find("Modal"), std::string::npos) << SDL_GetError();
    EXPECT_FALSE(window);
    EXPECT_FALSE(r);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, AdoptedWindowRendererHoldsVideo) {
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    ASSERT_TRUE(video) << SDL_GetError();
    SDL_Window *rawWindow = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_NE(rawWindow, nullptr) << SDL_GetError();
    Window w(rawWindow);
    Renderer r(SDL_CreateRenderer(w.get(), "software"));
    ASSERT_TRUE(r) << SDL_GetError();
    video.reset();
    w.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(r);
    r.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

TEST_F(RendererLifetimeHold, StaleHoldQuitsNothing) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    SDL_Quit();
    EXPECT_FALSE(r);
    EXPECT_FALSE(w);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    SDL_SetError("unchanged");
    r.reset();
    w.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererLifetimeHold, BorrowTakesNoHold) {
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    ASSERT_TRUE(video) << SDL_GetError();
    SDL_Window *rawWindow = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_NE(rawWindow, nullptr) << SDL_GetError();
    SDL_Renderer *rawRenderer = SDL_CreateRenderer(rawWindow, "software");
    ASSERT_NE(rawRenderer, nullptr) << SDL_GetError();
    Renderer b = Renderer::borrow(rawRenderer);
    EXPECT_TRUE(b);
    video.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_FALSE(b);
}

TEST(RendererDriverTest, ListsTheBuiltInDrivers) {
    int const n = Renderer::getNumDrivers();
    ASSERT_GT(n, 0);
    bool foundSoftware = false;
    for (int i = 0; i < n; ++i) {
        char const *name = Renderer::getDriverName(i);
        ASSERT_NE(name, nullptr);
        if (std::strcmp(name, "software") == 0) {
            foundSoftware = true;
        }
    }
    EXPECT_TRUE(foundSoftware);
    EXPECT_EQ(Renderer::getDriverName(-1), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'index' is invalid");
    EXPECT_EQ(Renderer::getDriverName(n), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'index' is invalid");
}

TEST_F(RendererWithSurfaceTest, DrawsFormattedDebugText) {
    Surface a(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    Surface b(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    Renderer ra(a);
    ASSERT_TRUE(ra);
    Renderer rb(b);
    ASSERT_TRUE(rb);
    for (Renderer *r : {&ra, &rb}) {
        EXPECT_TRUE(r->setDrawColor(0, 0, 0, 255));
        EXPECT_TRUE(r->clear());
        EXPECT_TRUE(r->setDrawColor(255, 255, 255, 255));
    }
    EXPECT_TRUE(ra.drawDebugTextFormat(0.0f, 0.0f, "%d", 7));
    EXPECT_TRUE(rb.drawDebugText(0.0f, 0.0f, "7"));
    EXPECT_TRUE(ra.flush());
    EXPECT_TRUE(rb.flush());
    bool anyLit = false;
    for (int y = 0; y < SIZE; ++y) {
        for (int x = 0; x < SIZE; ++x) {
            std::uint8_t ar = 0, ag = 0, ab = 0, aa = 0, br = 0, bg = 0, bb = 0, ba = 0;
            ASSERT_TRUE(a.readPixel(x, y, ar, ag, ab, aa));
            ASSERT_TRUE(b.readPixel(x, y, br, bg, bb, ba));
            EXPECT_EQ(ar, br);
            EXPECT_EQ(ag, bg);
            EXPECT_EQ(ab, bb);
            EXPECT_EQ(aa, ba);
            if (ar != 0 || ag != 0 || ab != 0) {
                anyLit = true;
            }
        }
    }
    EXPECT_TRUE(anyLit);
}

TEST_F(RendererWithSurfaceTest, FormattedDebugTextRefusesANullFormat) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_FALSE(r.drawDebugTextFormat(0.0f, 0.0f, nullptr));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'fmt' is invalid");
    EXPECT_FALSE(Renderer().drawDebugTextFormat(0.0f, 0.0f, "%d", 1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
}

TEST_F(RendererWithSurfaceTest, MetalAndVulkanPassThroughsFailOnSoftware) {
    Renderer r(target_);
    ASSERT_TRUE(r);
    SDL_SetError("unchanged");
    EXPECT_EQ(r.getMetalLayer(), nullptr);
    EXPECT_EQ(r.getMetalCommandEncoder(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_FALSE(r.addVulkanSemaphores(0, 0, 0));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    Renderer empty;
    EXPECT_EQ(empty.getMetalLayer(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
    EXPECT_FALSE(empty.addVulkanSemaphores(0, 0, 0));
}

TEST_F(RendererWithWindowTest, FromWindowFindsTheRenderer) {
    Window window("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(window);
    Renderer r(window);
    ASSERT_TRUE(r);
    Renderer f = Renderer::fromWindow(window);
    EXPECT_EQ(f.get(), r.get());
    EXPECT_FALSE(f.owns());
    r.reset();
    EXPECT_FALSE(f);
    EXPECT_FALSE(Renderer::fromWindow(window));
}

TEST_F(RendererWithWindowTest, FromWindowIsEmptyWithoutARenderer) {
    Window window("test", 64, 48, Sdlx::Window::Flags::HIDDEN);
    ASSERT_TRUE(window);
    EXPECT_FALSE(Renderer::fromWindow(window));
    EXPECT_FALSE(Renderer::fromWindow(Window()));
}
