// Tests for Renderer, the owning SDL_Renderer wrapper. These run headless: most use a software renderer that draws to
// an in-memory surface, and the tests of window renderers use SDL's dummy video driver, which creates windows without
// a display. If the driver isn't available, those tests are skipped.
//
// A test can tell whether a renderer was destroyed by asking for its name: SDL checks the pointer against its live
// renderers without dereferencing it, and returns nullptr for a destroyed one.

#include <Sdlx/Renderer.h>

#include <gtest/gtest.h>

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

// These need no renderer.

TEST(RendererTest, DefaultOwnsNothing)
{
    Renderer r;
    EXPECT_EQ(r.get(), nullptr);
    EXPECT_FALSE(r);
    EXPECT_EQ(r.release(), nullptr);
}

TEST(RendererTest, AccessorsFailWithoutARenderer)
{
    Renderer r;
    int width = 0;
    int height = 0;
    Uint8 red = 0;
    Uint8 green = 0;
    Uint8 blue = 0;
    Uint8 alpha = 0;
    EXPECT_EQ(r.getName(), nullptr);
    EXPECT_FALSE(r.getProperties());
    EXPECT_EQ(r.getWindow(), nullptr);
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
    EXPECT_FALSE(r.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 1, 1));
}

TEST(RendererTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        Renderer r;
        r.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

constexpr int SIZE = 8;

// Returns true if the renderer exists
bool exists(SDL_Renderer *renderer)
{
    return SDL_GetRendererName(renderer) != nullptr;
}

// Provides an in-memory RGBA32 surface to draw to
class RendererWithSurfaceTest : public ::testing::Test
{
  protected:
    void SetUp() override { ASSERT_TRUE(target_) << SDL_GetError(); }

    // Returns a new software renderer that draws to the surface
    SDL_Renderer *newRenderer() const { return SDL_CreateSoftwareRenderer(target_.get()); }

    // Returns the color of a pixel of the surface
    SDL_Color pixel(int x, int y) const
    {
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(target_.readPixel(x, y, color.r, color.g, color.b, color.a));
        return color;
    }

    Surface target_{SIZE, SIZE, SDL_PIXELFORMAT_RGBA32};
};

void expectColor(SDL_Color actual, Uint8 r, Uint8 g, Uint8 b)
{
    EXPECT_EQ(actual.r, r);
    EXPECT_EQ(actual.g, g);
    EXPECT_EQ(actual.b, b);
}

} // namespace

TEST_F(RendererWithSurfaceTest, CreatesASoftwareRenderer)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_STREQ(r.getName(), SDL_SOFTWARE_RENDERER);
    EXPECT_TRUE(r.getProperties());
    EXPECT_FALSE(r.getProperties().owns());
    EXPECT_EQ(r.getProperties().get(), SDL_GetRendererProperties(r.get()));
    EXPECT_EQ(r.getWindow(), nullptr);
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getOutputSize(width, height));
    EXPECT_EQ(width, SIZE);
    EXPECT_EQ(height, SIZE);
}

TEST_F(RendererWithSurfaceTest, PropertiesOutliveABorrowedHandle)
{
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

TEST_F(RendererWithSurfaceTest, CreatingFromAnEmptySurfaceFails)
{
    Renderer r{Surface()};
    EXPECT_FALSE(r);
}

TEST_F(RendererWithSurfaceTest, DestructorDestroysTheRenderer)
{
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    {
        Renderer r(raw);
        EXPECT_TRUE(exists(raw));
    }
    EXPECT_FALSE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, MoveConstructionTransfersOwnership)
{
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

TEST_F(RendererWithSurfaceTest, MoveAssignmentDestroysTheOldRenderer)
{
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

TEST_F(RendererWithSurfaceTest, SelfMoveAssignmentKeepsTheRenderer)
{
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    Renderer r(raw);
    Renderer &alias = r;
    r = std::move(alias);
    EXPECT_EQ(r.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, ReleaseGivesUpOwnership)
{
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

TEST_F(RendererWithSurfaceTest, ResetDestroysTheOldRenderer)
{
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

TEST_F(RendererWithSurfaceTest, ResetToTheSameRendererKeepsIt)
{
    SDL_Renderer *raw = newRenderer();
    ASSERT_NE(raw, nullptr);
    Renderer r(raw);
    r.reset(raw);
    EXPECT_EQ(r.get(), raw);
    EXPECT_TRUE(exists(raw));
}

TEST_F(RendererWithSurfaceTest, SwapExchangesRenderers)
{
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

TEST_F(RendererWithSurfaceTest, DrawColor)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    Uint8 red = 0;
    Uint8 green = 0;
    Uint8 blue = 0;
    Uint8 alpha = 0;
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

TEST_F(RendererWithSurfaceTest, DrawBlendModeAndColorScale)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    SDL_BlendMode blendMode = SDL_BLENDMODE_NONE;
    EXPECT_TRUE(r.setDrawBlendMode(SDL_BLENDMODE_BLEND));
    EXPECT_TRUE(r.getDrawBlendMode(blendMode));
    EXPECT_EQ(blendMode, SDL_BLENDMODE_BLEND);
    float scale = 0.0f;
    EXPECT_TRUE(r.setColorScale(2.0f));
    EXPECT_TRUE(r.getColorScale(scale));
    EXPECT_FLOAT_EQ(scale, 2.0f);
}

TEST_F(RendererWithSurfaceTest, ViewportClipAndScale)
{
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

TEST_F(RendererWithSurfaceTest, LogicalPresentation)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.setLogicalPresentation(4, 4, SDL_LOGICAL_PRESENTATION_STRETCH));
    int width = 0;
    int height = 0;
    SDL_RendererLogicalPresentation mode = SDL_LOGICAL_PRESENTATION_DISABLED;
    EXPECT_TRUE(r.getLogicalPresentation(width, height, mode));
    EXPECT_EQ(width, 4);
    EXPECT_EQ(height, 4);
    EXPECT_EQ(mode, SDL_LOGICAL_PRESENTATION_STRETCH);
    SDL_FRect rect{0.0f, 0.0f, 0.0f, 0.0f};
    EXPECT_TRUE(r.getLogicalPresentationRect(rect));
    EXPECT_FLOAT_EQ(rect.w, float(SIZE));
    EXPECT_FLOAT_EQ(rect.h, float(SIZE));
}

TEST_F(RendererWithSurfaceTest, ClearAndFillRect)
{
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

TEST_F(RendererWithSurfaceTest, PointsAndLines)
{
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

TEST_F(RendererWithSurfaceTest, DrawGeometry)
{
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

TEST_F(RendererWithSurfaceTest, DrawDebugText)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r.drawDebugText(0.0f, 0.0f, "A"));
    EXPECT_TRUE(r.flush());
}

TEST_F(RendererWithSurfaceTest, CreatesAndDrawsTextures)
{
    Renderer r(target_);
    ASSERT_TRUE(r);

    Texture empty = r.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, 2, 3);
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty.getRenderer(), r.get());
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

TEST_F(RendererWithSurfaceTest, DrawTextureRotatedAndTiled)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    Surface source(2, 2, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(source.clear(0.0f, 1.0f, 1.0f, 1.0f));
    Texture texture = r.createTexture(source);
    ASSERT_TRUE(texture);
    EXPECT_TRUE(r.drawTextureRotated(texture, nullptr, nullptr, 90.0, nullptr, SDL_FLIP_HORIZONTAL));
    EXPECT_TRUE(r.drawTextureTiled(texture, nullptr, 1.0f, nullptr));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(7, 7), 0, 255, 255);
}

TEST_F(RendererWithSurfaceTest, RenderTarget)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    Texture target = r.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 2, 2);
    ASSERT_TRUE(target);
    EXPECT_EQ(r.getTarget(), nullptr);
    EXPECT_TRUE(r.setTarget(target));
    EXPECT_EQ(r.getTarget(), target.get());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getCurrentOutputSize(width, height));
    EXPECT_EQ(width, 2);
    EXPECT_EQ(height, 2);
    EXPECT_TRUE(r.setDrawColor(255, 255, 0, 255));
    EXPECT_TRUE(r.clear());

    EXPECT_TRUE(r.setTarget(Texture()));
    EXPECT_EQ(r.getTarget(), nullptr);
    EXPECT_TRUE(r.setDrawColor(0, 0, 0, 255));
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.drawTexture(target, nullptr, nullptr));
    EXPECT_TRUE(r.flush());
    expectColor(pixel(0, 0), 255, 255, 0);
}

TEST_F(RendererWithSurfaceTest, ReadPixels)
{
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

TEST_F(RendererWithSurfaceTest, TextureSettings)
{
    Renderer r(target_);
    ASSERT_TRUE(r);
    SDL_TextureAddressMode uMode = SDL_TEXTURE_ADDRESS_INVALID;
    SDL_TextureAddressMode vMode = SDL_TEXTURE_ADDRESS_INVALID;
    EXPECT_TRUE(r.setTextureAddressMode(SDL_TEXTURE_ADDRESS_CLAMP, SDL_TEXTURE_ADDRESS_WRAP));
    EXPECT_TRUE(r.getTextureAddressMode(uMode, vMode));
    EXPECT_EQ(uMode, SDL_TEXTURE_ADDRESS_CLAMP);
    EXPECT_EQ(vMode, SDL_TEXTURE_ADDRESS_WRAP);
    SDL_ScaleMode scaleMode = SDL_SCALEMODE_LINEAR;
    EXPECT_TRUE(r.setDefaultTextureScaleMode(SDL_SCALEMODE_NEAREST));
    EXPECT_TRUE(r.getDefaultTextureScaleMode(scaleMode));
    EXPECT_EQ(scaleMode, SDL_SCALEMODE_NEAREST);
}

namespace
{

// Initializes the video subsystem with the dummy driver for each test
class RendererWithWindowTest : public ::testing::Test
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

TEST_F(RendererWithWindowTest, CreatesARendererForAWindow)
{
    Window window("test", 16, 12, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(window);
    Renderer r(window);
    ASSERT_TRUE(r) << SDL_GetError();
    EXPECT_EQ(r.getWindow(), window.get());
    int width = 0;
    int height = 0;
    EXPECT_TRUE(r.getOutputSize(width, height));
    EXPECT_EQ(width, 16);
    EXPECT_EQ(height, 12);
    EXPECT_TRUE(r.clear());
    EXPECT_TRUE(r.present());
}

TEST_F(RendererWithWindowTest, CreatesAWindowAndRenderer)
{
    Window window;
    Renderer r;
    ASSERT_TRUE(Renderer::createWithWindow("test", 16, 12, SDL_WINDOW_HIDDEN, window, r)) << SDL_GetError();
    ASSERT_TRUE(window);
    ASSERT_TRUE(r);
    EXPECT_EQ(r.getWindow(), window.get());
}

TEST_F(RendererWithWindowTest, CreateWithWindowReplacesTheOldOnes)
{
    Window window;
    Renderer r;
    ASSERT_TRUE(Renderer::createWithWindow("first", 16, 12, SDL_WINDOW_HIDDEN, window, r)) << SDL_GetError();
    SDL_WindowID oldWindowID = window.getID();
    ASSERT_TRUE(Renderer::createWithWindow("second", 16, 12, SDL_WINDOW_HIDDEN, window, r)) << SDL_GetError();
    EXPECT_EQ(SDL_GetWindowFromID(oldWindowID), nullptr);
    EXPECT_STREQ(window.getTitle(), "second");
    EXPECT_EQ(r.getWindow(), window.get());
}

TEST_F(RendererWithWindowTest, WindowCanBeDestroyedFirst)
{
    Window window("test", 16, 12, SDL_WINDOW_HIDDEN);
    ASSERT_TRUE(window);
    Renderer r(window);
    ASSERT_TRUE(r) << SDL_GetError();
    window.reset();
    r.reset(); // SDL frees the renderer, which the window's destruction already shut down
    EXPECT_EQ(r.get(), nullptr);
}
