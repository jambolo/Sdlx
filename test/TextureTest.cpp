// Tests for Texture. These run headless: the textures belong to a software renderer that draws to an in-memory surface,
// so they need no video subsystem.
//
// A texture has a reference count. A test holds an extra reference to the texture its Texture owns, so that it can tell
// whether the Texture released its own reference: the count drops back to 1.

#include <Sdlx/Properties.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::Renderer;
using Sdlx::Surface;
using Sdlx::Texture;
using Sdlx::Window;

static_assert(std::is_nothrow_copy_constructible_v<Texture>, "Texture must be nothrow copyable");
static_assert(std::is_nothrow_copy_assignable_v<Texture>, "Texture must be nothrow copyable");
static_assert(std::is_nothrow_move_constructible_v<Texture>, "Texture must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Texture>, "Texture must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Texture>, "Texture must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Texture *, Texture>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<Texture, bool>, "operator bool must be explicit");
static_assert(!std::is_copy_constructible_v<Texture::Lock>, "Lock must not be copyable");
static_assert(!std::is_move_constructible_v<Texture::Lock>, "Lock must not be movable");
static_assert(!std::is_constructible_v<Texture, SDL_Renderer *, SDL_PixelFormat, SDL_TextureAccess, int, int>);
static_assert(
    std::is_constructible_v<Texture, Sdlx::Renderer const &, SDL_PixelFormat, Sdlx::Texture::Access, int, int>);
static_assert(noexcept(Texture::share(nullptr)));
static_assert(!std::is_constructible_v<Texture::Lock, Texture &>, "Locking must go through lock or lockToSurface");

namespace {

// True if lock can be called on a T: Texture & for a named Texture, Texture for a temporary
template <typename T, typename = void> struct CanLock : std::false_type {};

template <typename T> struct CanLock<T, std::void_t<decltype(std::declval<T>().lock())>> : std::true_type {};

// True if lockToSurface can be called on a T
template <typename T, typename = void> struct CanLockToSurface : std::false_type {};

template <typename T>
struct CanLockToSurface<T, std::void_t<decltype(std::declval<T>().lockToSurface())>> : std::true_type {};

} // anonymous namespace

static_assert(CanLock<Texture &>::value, "A named Texture must be lockable");
static_assert(!CanLock<Texture>::value, "Locking a temporary Texture would leave the Lock dangling");
static_assert(CanLockToSurface<Texture &>::value, "A named Texture must be lockable to a surface");
static_assert(!CanLockToSurface<Texture>::value, "Locking a temporary Texture would leave the Lock dangling");

// These need no renderer.

TEST(TextureTest, DefaultOwnsNothing) {
    Texture t;
    EXPECT_EQ(t.get(), nullptr);
    EXPECT_FALSE(t);
    EXPECT_EQ(t.release(), nullptr);
}

TEST(TextureTest, AccessorsFailWithoutATexture) {
    Texture t;
    float width = 1.0f;
    float height = 1.0f;
    std::uint8_t alpha = 0;
    Sdlx::BlendMode blendMode = Sdlx::BlendMode::NONE;
    std::uint32_t pixel = 0;
    EXPECT_FALSE(t.getProperties());
    EXPECT_FALSE(t.getRenderer());
    EXPECT_FALSE(t.getSize(width, height));
    EXPECT_EQ(width, 0.0f);
    EXPECT_EQ(height, 0.0f);
    EXPECT_FALSE(t.setColorMod(1, 2, 3));
    EXPECT_FALSE(t.setAlphaMod(0));
    EXPECT_FALSE(t.getAlphaMod(alpha));
    EXPECT_FALSE(t.getBlendMode(blendMode));
    EXPECT_FALSE(t.getPalette());
    EXPECT_FALSE(t.update(nullptr, &pixel, 4));
    auto lock = t.lock();
    EXPECT_FALSE(lock);
    EXPECT_EQ(lock.pixels(), nullptr);
    EXPECT_EQ(lock.pitch(), 0);
    auto surfaceLock = t.lockToSurface();
    EXPECT_FALSE(surfaceLock);
    EXPECT_FALSE(surfaceLock.surface());
}

TEST(TextureTest, DestroyingNothingKeepsTheError) {
    SDL_SetError("unchanged");
    {
        Texture t;
        t.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace {

constexpr int SIZE = 4;

// Provides a software renderer that draws to an in-memory RGBA32 surface
class TextureWithRendererTest : public ::testing::Test {
  protected:
    void SetUp() override {
        target_ = SDL_CreateSurface(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
        ASSERT_NE(target_, nullptr) << SDL_GetError();
        renderer_ = SDL_CreateSoftwareRenderer(target_);
        ASSERT_NE(renderer_, nullptr) << SDL_GetError();
    }

    void TearDown() override {
        if (renderer_ != nullptr) {
            SDL_DestroyRenderer(renderer_);
        }
        SDL_DestroySurface(target_);
    }

    // Returns a new static texture
    SDL_Texture *newTexture() const {
        return SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, SIZE, SIZE);
    }

    // Returns a new texture with an extra reference, so that it survives the Texture that owns it
    SDL_Texture *newTrackedTexture() const {
        SDL_Texture *t = newTexture();
        if (t != nullptr) {
            ++t->refcount;
        }
        return t;
    }

    // Draws a texture over the whole target and returns the target's top-left pixel
    SDL_Color render(Texture const &texture) const {
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255));
        EXPECT_TRUE(SDL_RenderClear(renderer_));
        EXPECT_TRUE(SDL_RenderTexture(renderer_, texture.get(), nullptr, nullptr));
        EXPECT_TRUE(SDL_FlushRenderer(renderer_));
        EXPECT_TRUE(SDL_ReadSurfacePixel(target_, 0, 0, &color.r, &color.g, &color.b, &color.a));
        return color;
    }

    SDL_Surface *target_ = nullptr;
    SDL_Renderer *renderer_ = nullptr;
};

void expectColor(SDL_Color actual, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    EXPECT_EQ(actual.r, r);
    EXPECT_EQ(actual.g, g);
    EXPECT_EQ(actual.b, b);
}

} // namespace

TEST_F(TextureWithRendererTest, CreatesATexture) {
    Texture t(Sdlx::Renderer::borrow(renderer_), SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 3, 2);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->format, SDL_PIXELFORMAT_RGBA32);
    EXPECT_EQ(t->w, 3);
    EXPECT_EQ(t->h, 2);
    EXPECT_EQ(t->refcount, 1);
    float width = 0.0f;
    float height = 0.0f;
    EXPECT_TRUE(t.getSize(width, height));
    EXPECT_EQ(width, 3.0f);
    EXPECT_EQ(height, 2.0f);
    EXPECT_EQ(t.getRenderer().get(), renderer_);
}

TEST_F(TextureWithRendererTest, CreatesATextureFromASurface) {
    Surface s(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(s);
    ASSERT_TRUE(s.clear(0.0f, 1.0f, 0.0f, 1.0f));
    Texture t(Sdlx::Renderer::borrow(renderer_), s);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->w, SIZE);
    EXPECT_EQ(t->h, SIZE);
    expectColor(render(t), 0, 255, 0);
}

TEST_F(TextureWithRendererTest, CreatingFromAnEmptySurfaceFails) {
    Texture t(Sdlx::Renderer::borrow(renderer_), Surface());
    EXPECT_FALSE(t);
}

TEST_F(TextureWithRendererTest, CreatesATextureWithProperties) {
    Sdlx::Properties props = Sdlx::Properties::create();
    ASSERT_TRUE(props);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, 5);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, 6);
    Texture t(Sdlx::Renderer::borrow(renderer_), props);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->w, 5);
    EXPECT_EQ(t->h, 6);
}

TEST_F(TextureWithRendererTest, DestructorReleasesTheTexture) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture t(raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, CopyConstructionSharesTheTexture) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture a(raw);
        Texture b(a);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(b.get(), raw);
        EXPECT_EQ(raw->refcount, 3);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, CopyAssignmentReleasesTheOldTexture) {
    SDL_Texture *first = newTrackedTexture();
    SDL_Texture *second = newTrackedTexture();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Texture a(first);
        Texture b(second);
        a = b;
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), second);
        EXPECT_EQ(second->refcount, 3);
    }
    EXPECT_EQ(second->refcount, 1);
    SDL_DestroyTexture(first);
    SDL_DestroyTexture(second);
}

TEST_F(TextureWithRendererTest, CopyAssignmentBetweenSharersKeepsTheCount) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture a(raw);
        Texture b(a);
        a = b;
        Texture &alias = a;
        a = alias;
        EXPECT_EQ(raw->refcount, 3);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, MoveConstructionTransfersOwnership) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture a(raw);
        Texture b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, MoveAssignmentReleasesTheOldTexture) {
    SDL_Texture *first = newTrackedTexture();
    SDL_Texture *second = newTrackedTexture();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Texture a(first);
        Texture b(second);
        a = std::move(b);
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(second->refcount, 2);
    }
    EXPECT_EQ(second->refcount, 1);
    SDL_DestroyTexture(first);
    SDL_DestroyTexture(second);
}

TEST_F(TextureWithRendererTest, MoveAssignmentBetweenSharersReleasesOneReference) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture a(raw);
        Texture b(a);
        a = std::move(b);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, SelfMoveAssignmentKeepsTheTexture) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture t(raw);
        Texture &alias = t;
        t = std::move(alias);
        EXPECT_EQ(t.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, ReleaseGivesUpOwnership) {
    SDL_Texture *raw = newTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture t(raw);
        EXPECT_EQ(t.release(), raw);
        EXPECT_EQ(t.get(), nullptr);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, ResetReleasesTheOldTexture) {
    SDL_Texture *first = newTrackedTexture();
    SDL_Texture *second = newTrackedTexture();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Texture t(first);
        t.reset(second);
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(t.get(), second);
        t.reset();
        EXPECT_EQ(second->refcount, 1);
        EXPECT_EQ(t.get(), nullptr);
    }
    SDL_DestroyTexture(first);
    SDL_DestroyTexture(second);
}

TEST_F(TextureWithRendererTest, ResetToTheSameTextureKeepsIt) {
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture t(raw);
        t.reset(raw);
        EXPECT_EQ(t.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, SwapExchangesTextures) {
    SDL_Texture *first = newTexture();
    SDL_Texture *second = newTexture();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    Texture a(first);
    Texture b(second);
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(b.get(), second);
}

TEST_F(TextureWithRendererTest, ColorMod) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    EXPECT_TRUE(t.setColorMod(10, 20, 30));
    EXPECT_TRUE(t.getColorMod(r, g, b));
    EXPECT_EQ(r, 10);
    EXPECT_EQ(g, 20);
    EXPECT_EQ(b, 30);
    float rf = 0.0f;
    float gf = 0.0f;
    float bf = 0.0f;
    EXPECT_TRUE(t.setColorModFloat(1.0f, 0.5f, 0.0f));
    EXPECT_TRUE(t.getColorModFloat(rf, gf, bf));
    EXPECT_FLOAT_EQ(rf, 1.0f);
    EXPECT_FLOAT_EQ(gf, 0.5f);
    EXPECT_FLOAT_EQ(bf, 0.0f);
}

TEST_F(TextureWithRendererTest, AlphaMod) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    std::uint8_t alpha = 0;
    EXPECT_TRUE(t.setAlphaMod(128));
    EXPECT_TRUE(t.getAlphaMod(alpha));
    EXPECT_EQ(alpha, 128);
    float alphaf = 0.0f;
    EXPECT_TRUE(t.setAlphaModFloat(0.25f));
    EXPECT_TRUE(t.getAlphaModFloat(alphaf));
    EXPECT_FLOAT_EQ(alphaf, 0.25f);
}

TEST_F(TextureWithRendererTest, BlendAndScaleModes) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    Sdlx::BlendMode blendMode = Sdlx::BlendMode::NONE;
    EXPECT_TRUE(t.setBlendMode(Sdlx::BlendMode::ADD));
    EXPECT_TRUE(t.getBlendMode(blendMode));
    EXPECT_EQ(blendMode, Sdlx::BlendMode::ADD);
    Sdlx::ScaleMode scaleMode = Sdlx::ScaleMode::LINEAR;
    EXPECT_TRUE(t.setScaleMode(Sdlx::ScaleMode::NEAREST));
    EXPECT_TRUE(t.getScaleMode(scaleMode));
    EXPECT_EQ(scaleMode, Sdlx::ScaleMode::NEAREST);
}

TEST_F(TextureWithRendererTest, Properties) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    EXPECT_TRUE(t.getProperties());
    EXPECT_FALSE(t.getProperties().owns());
    EXPECT_EQ(t.getProperties().get(), SDL_GetTextureProperties(t.get()));
}

TEST_F(TextureWithRendererTest, PropertiesOutliveABorrowedHandle) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    {
        Sdlx::Properties a = t.getProperties();
        EXPECT_TRUE(a.setNumber("sdlx.test", 42));
    }
    Sdlx::Properties b = t.getProperties();
    EXPECT_EQ(b.getNumber("sdlx.test"), 42);
    EXPECT_FALSE(b.owns());
}

TEST_F(TextureWithRendererTest, ChangesAreSharedByCopies) {
    Texture a(newTexture());
    ASSERT_TRUE(a);
    Texture b(a);
    EXPECT_TRUE(a.setAlphaMod(7));
    std::uint8_t alpha = 0;
    EXPECT_TRUE(b.getAlphaMod(alpha));
    EXPECT_EQ(alpha, 7);
}

TEST_F(TextureWithRendererTest, Update) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    std::uint8_t pixels[SIZE * SIZE * 4];
    for (int i = 0; i < SIZE * SIZE; ++i) {
        pixels[i * 4 + 0] = 255;
        pixels[i * 4 + 1] = 0;
        pixels[i * 4 + 2] = 255;
        pixels[i * 4 + 3] = 255;
    }
    EXPECT_TRUE(t.update(nullptr, pixels, SIZE * 4));
    expectColor(render(t), 255, 0, 255);
}

TEST_F(TextureWithRendererTest, LockWritesPixels) {
    Texture t(Sdlx::Renderer::borrow(renderer_), SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, SIZE, SIZE);
    ASSERT_TRUE(t);
    {
        auto lock = t.lock();
        ASSERT_TRUE(lock);
        ASSERT_NE(lock.pixels(), nullptr);
        EXPECT_GE(lock.pitch(), SIZE * 4);
        EXPECT_FALSE(lock.surface());
        for (int y = 0; y < SIZE; ++y) {
            std::uint8_t *row = static_cast<std::uint8_t *>(lock.pixels()) + y * lock.pitch();
            for (int x = 0; x < SIZE; ++x) {
                row[x * 4 + 0] = 0;
                row[x * 4 + 1] = 0;
                row[x * 4 + 2] = 255;
                row[x * 4 + 3] = 255;
            }
        }
    }
    expectColor(render(t), 0, 0, 255);
}

TEST_F(TextureWithRendererTest, LockToSurfaceWritesPixels) {
    Texture t(Sdlx::Renderer::borrow(renderer_), SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, SIZE, SIZE);
    ASSERT_TRUE(t);
    {
        auto lock = t.lockToSurface();
        ASSERT_TRUE(lock);
        Sdlx::Surface s = lock.surface();
        ASSERT_TRUE(s);
        EXPECT_FALSE(s.owns());
        EXPECT_EQ(lock.pixels(), s->pixels);
        EXPECT_EQ(lock.pitch(), s->pitch);
        EXPECT_TRUE(SDL_ClearSurface(s.get(), 1.0f, 1.0f, 0.0f, 1.0f));
    }
    expectColor(render(t), 255, 255, 0);
}

TEST_F(TextureWithRendererTest, LockAStaticTextureFails) {
    Texture t(newTexture());
    ASSERT_TRUE(t);
    auto lock = t.lock();
    EXPECT_FALSE(lock);
    EXPECT_EQ(lock.pixels(), nullptr);
    EXPECT_EQ(lock.pitch(), 0);
}

namespace {

// Software renderers on an in-memory surface; video is never initialized
class TextureLifetime : public ::testing::Test {
  protected:
    void SetUp() override { ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u); }
    void TearDown() override { SDL_Quit(); }
    Surface target_{8, 8, SDL_PIXELFORMAT_RGBA32};
};

// Window renderers on the dummy video driver
class TextureLifetimeWindow : public ::testing::Test {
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

TEST_F(TextureLifetime, EmptiesWhenItsRendererIsDestroyed) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    {
        Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
        Texture copy = t;
        r.reset();
        EXPECT_FALSE(t);
        EXPECT_FALSE(copy);
        EXPECT_EQ(t.get(), nullptr);
        SDL_SetError("unchanged");
        EXPECT_EQ(t.release(), nullptr);
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextureLifetime, EmptyAfterQuit) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    Sdlx::Subsystem video(Sdlx::InitFlags::VIDEO);
    if (!video) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    SDL_Quit();
    EXPECT_FALSE(t);
    EXPECT_FALSE(r);
    SDL_SetError("unchanged");
    t.reset();
    r.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextureLifetime, ShareAddsAReference) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    ASSERT_TRUE(t);
    SDL_Texture *raw = t.get();
    {
        Texture s = Texture::share(raw);
        EXPECT_EQ(s.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_SetError("unchanged");
    Texture n = Texture::share(nullptr);
    EXPECT_FALSE(n);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    Texture s2 = Texture::share(raw);
    ASSERT_TRUE(s2);
    r.reset();
    EXPECT_FALSE(s2);
    EXPECT_FALSE(t);
}

TEST_F(TextureLifetime, AdoptedTextureObservesItsRenderer) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture a(SDL_CreateTexture(r.get(), SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 2, 2));
    ASSERT_TRUE(a);
    r.reset();
    EXPECT_FALSE(a);
    Texture c(a);
    EXPECT_FALSE(c);
    EXPECT_EQ(c.get(), nullptr);
}

TEST_F(TextureLifetime, GetRendererIsBorrowed) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    ASSERT_TRUE(t);
    Renderer got = t.getRenderer();
    EXPECT_EQ(got.get(), r.get());
    EXPECT_TRUE(got);
    EXPECT_FALSE(got.owns());
    EXPECT_TRUE(r.owns());
    Renderer early = Renderer::borrow(r.get());
    r.reset();
    Renderer after = t.getRenderer();
    EXPECT_FALSE(after);
    EXPECT_FALSE(got);
    EXPECT_FALSE(early);
}

TEST_F(TextureLifetime, CreatingFromAnEmptyOrDeadRendererFails) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Renderer empty;
    Texture a(empty, SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    EXPECT_FALSE(a);
    Texture b(empty, target_);
    EXPECT_FALSE(b);
    Renderer dead = Renderer::borrow(r.get());
    ASSERT_TRUE(dead);
    r.reset();
    ASSERT_FALSE(dead);
    Texture c(dead, SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    EXPECT_FALSE(c);
    Texture d = dead.createTexture(target_);
    EXPECT_FALSE(d);
    Texture e = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
    EXPECT_FALSE(e);
}

TEST_F(TextureLifetime, LockHoldsAShare) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 2, 2);
    ASSERT_TRUE(t);
    SDL_Texture *raw = t.get();
    ++raw->refcount;
    {
        auto lock = t.lock();
        ASSERT_TRUE(lock);
        EXPECT_EQ(raw->refcount, 3);
        t.reset();
        EXPECT_TRUE(lock);
        EXPECT_EQ(raw->refcount, 2);
        ASSERT_NE(lock.pixels(), nullptr);
        std::memset(lock.pixels(), 0xFF, 2 * 4);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureLifetime, LockEmptiesWithItsRenderer) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 2, 2);
    ASSERT_TRUE(t);
    {
        auto lock = t.lock();
        ASSERT_TRUE(lock);
        r.reset();
        EXPECT_FALSE(lock);
        EXPECT_EQ(lock.pixels(), nullptr);
        EXPECT_EQ(lock.pitch(), 0);
        EXPECT_FALSE(t);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextureLifetime, LockToSurfaceSurfaceIsBorrowed) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 2, 2);
    ASSERT_TRUE(t);
    Surface s;
    {
        auto lock = t.lockToSurface();
        ASSERT_TRUE(lock);
        s = lock.surface();
        EXPECT_TRUE(s);
        EXPECT_FALSE(s.owns());
        EXPECT_EQ(s->pixels, lock.pixels());
    }
    EXPECT_FALSE(s);
}

TEST_F(TextureLifetime, GetTargetSharesTheTarget) {
    Renderer r(target_);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture target = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::TARGET, 2, 2);
    ASSERT_TRUE(target);
    Texture output = r.getTarget();
    EXPECT_FALSE(output);
    ASSERT_TRUE(r.setTarget(target));
    {
        Texture got = r.getTarget();
        EXPECT_EQ(got.get(), target.get());
        EXPECT_EQ(target->refcount, 2);
    }
    EXPECT_EQ(target->refcount, 1);
    Texture got = r.getTarget();
    ASSERT_TRUE(got);
    r.reset();
    EXPECT_FALSE(got);
    EXPECT_FALSE(target);
}

TEST_F(TextureLifetimeWindow, EmptiesWhenTheWindowIsDestroyed) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    {
        Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
        ASSERT_TRUE(t);
        Texture copy = t;
        w.reset();
        EXPECT_FALSE(t);
        EXPECT_FALSE(copy);
        EXPECT_FALSE(r);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextureLifetimeWindow, EmptiesThroughAParentWindow) {
    Window P("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!P) {
        GTEST_SKIP() << SDL_GetError();
    }
    Window C = makeChild(P);
    if (!C) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer rc(C, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(rc) << SDL_GetError();
    {
        Texture t = rc.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STATIC, 2, 2);
        ASSERT_TRUE(t);
        Texture copy = t;
        P.reset();
        EXPECT_FALSE(C);
        EXPECT_FALSE(rc);
        EXPECT_FALSE(t);
        EXPECT_FALSE(copy);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(TextureLifetimeWindow, LockReadsFalseWhenTheWindowIsDestroyed) {
    Window w("w", 16, 16, Sdlx::Window::Flags::HIDDEN);
    if (!w) {
        GTEST_SKIP() << SDL_GetError();
    }
    Renderer r(w, SDL_SOFTWARE_RENDERER);
    ASSERT_TRUE(r) << SDL_GetError();
    Texture t = r.createTexture(SDL_PIXELFORMAT_RGBA32, Sdlx::Texture::Access::STREAMING, 2, 2);
    ASSERT_TRUE(t);
    {
        auto lock = t.lock();
        ASSERT_TRUE(lock);
        w.reset();
        EXPECT_FALSE(lock);
        EXPECT_EQ(lock.pixels(), nullptr);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
