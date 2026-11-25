// Tests for Texture, the owning SDL_Texture wrapper. These run headless: the textures belong to a software renderer
// that draws to an in-memory surface, so they need no video subsystem.
//
// An SDL_Texture has a reference count. A test holds an extra reference to the texture it wraps, so that it can tell
// whether the wrapper released its own reference: the count drops back to 1.

#include <Sdlx/Texture.h>

#include <gtest/gtest.h>

#include <cstring>
#include <type_traits>
#include <utility>

using Sdlx::Surface;
using Sdlx::Texture;

static_assert(std::is_nothrow_copy_constructible_v<Texture>, "Texture must be nothrow copyable");
static_assert(std::is_nothrow_copy_assignable_v<Texture>, "Texture must be nothrow copyable");
static_assert(std::is_nothrow_move_constructible_v<Texture>, "Texture must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Texture>, "Texture must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Texture>, "Texture must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Texture *, Texture>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<Texture, bool>, "operator bool must be explicit");
static_assert(!std::is_copy_constructible_v<Texture::Lock>, "Lock must not be copyable");
static_assert(!std::is_move_constructible_v<Texture::Lock>, "Lock must not be movable");
static_assert(!std::is_constructible_v<Texture::Lock, Texture &>, "Locking must go through lock or lockToSurface");

namespace
{

// True if lock can be called on a T: Texture & for a named Texture, Texture for a temporary
template <typename T, typename = void>
struct CanLock : std::false_type
{
};

template <typename T>
struct CanLock<T, std::void_t<decltype(std::declval<T>().lock())>> : std::true_type
{
};

// True if lockToSurface can be called on a T
template <typename T, typename = void>
struct CanLockToSurface : std::false_type
{
};

template <typename T>
struct CanLockToSurface<T, std::void_t<decltype(std::declval<T>().lockToSurface())>> : std::true_type
{
};

} // anonymous namespace

static_assert(CanLock<Texture &>::value, "A named Texture must be lockable");
static_assert(!CanLock<Texture>::value, "Locking a temporary Texture would leave the Lock dangling");
static_assert(CanLockToSurface<Texture &>::value, "A named Texture must be lockable to a surface");
static_assert(!CanLockToSurface<Texture>::value, "Locking a temporary Texture would leave the Lock dangling");

// These need no renderer.

TEST(TextureTest, DefaultOwnsNothing)
{
    Texture t;
    EXPECT_EQ(t.get(), nullptr);
    EXPECT_FALSE(t);
    EXPECT_EQ(t.release(), nullptr);
}

TEST(TextureTest, AccessorsFailWithoutATexture)
{
    Texture t;
    float width = 1.0f;
    float height = 1.0f;
    Uint8 alpha = 0;
    SDL_BlendMode blendMode = SDL_BLENDMODE_NONE;
    Uint32 pixel = 0;
    EXPECT_FALSE(t.getProperties());
    EXPECT_EQ(t.getRenderer(), nullptr);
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
    EXPECT_EQ(surfaceLock.surface(), nullptr);
}

TEST(TextureTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        Texture t;
        t.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

namespace
{

constexpr int SIZE = 4;

// Provides a software renderer that draws to an in-memory RGBA32 surface
class TextureWithRendererTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        target_ = SDL_CreateSurface(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
        ASSERT_NE(target_, nullptr) << SDL_GetError();
        renderer_ = SDL_CreateSoftwareRenderer(target_);
        ASSERT_NE(renderer_, nullptr) << SDL_GetError();
    }

    void TearDown() override
    {
        if (renderer_ != nullptr)
        {
            SDL_DestroyRenderer(renderer_);
        }
        SDL_DestroySurface(target_);
    }

    // Returns a new static texture
    SDL_Texture *newTexture() const
    {
        return SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, SIZE, SIZE);
    }

    // Returns a new texture with an extra reference, so that it survives the wrapper that owns it
    SDL_Texture *newTrackedTexture() const
    {
        SDL_Texture *t = newTexture();
        if (t != nullptr)
        {
            ++t->refcount;
        }
        return t;
    }

    // Draws a texture over the whole target and returns the target's top-left pixel
    SDL_Color render(Texture const &texture) const
    {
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

void expectColor(SDL_Color actual, Uint8 r, Uint8 g, Uint8 b)
{
    EXPECT_EQ(actual.r, r);
    EXPECT_EQ(actual.g, g);
    EXPECT_EQ(actual.b, b);
}

} // namespace

TEST_F(TextureWithRendererTest, CreatesATexture)
{
    Texture t(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, 3, 2);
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
    EXPECT_EQ(t.getRenderer(), renderer_);
}

TEST_F(TextureWithRendererTest, CreatesATextureFromASurface)
{
    Surface s(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(s);
    ASSERT_TRUE(s.clear(0.0f, 1.0f, 0.0f, 1.0f));
    Texture t(renderer_, s);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->w, SIZE);
    EXPECT_EQ(t->h, SIZE);
    expectColor(render(t), 0, 255, 0);
}

TEST_F(TextureWithRendererTest, CreatingFromAnEmptySurfaceFails)
{
    Texture t(renderer_, Surface());
    EXPECT_FALSE(t);
}

TEST_F(TextureWithRendererTest, CreatesATextureWithProperties)
{
    Sdlx::Properties props = Sdlx::Properties::create();
    ASSERT_TRUE(props);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, 5);
    props.setNumber(SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, 6);
    Texture t(renderer_, props);
    ASSERT_TRUE(t);
    EXPECT_EQ(t->w, 5);
    EXPECT_EQ(t->h, 6);
}

TEST_F(TextureWithRendererTest, DestructorReleasesTheTexture)
{
    SDL_Texture *raw = newTrackedTexture();
    ASSERT_NE(raw, nullptr);
    {
        Texture t(raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyTexture(raw);
}

TEST_F(TextureWithRendererTest, CopyConstructionSharesTheTexture)
{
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

TEST_F(TextureWithRendererTest, CopyAssignmentReleasesTheOldTexture)
{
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

TEST_F(TextureWithRendererTest, CopyAssignmentBetweenSharersKeepsTheCount)
{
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

TEST_F(TextureWithRendererTest, MoveConstructionTransfersOwnership)
{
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

TEST_F(TextureWithRendererTest, MoveAssignmentReleasesTheOldTexture)
{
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

TEST_F(TextureWithRendererTest, MoveAssignmentBetweenSharersReleasesOneReference)
{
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

TEST_F(TextureWithRendererTest, SelfMoveAssignmentKeepsTheTexture)
{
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

TEST_F(TextureWithRendererTest, ReleaseGivesUpOwnership)
{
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

TEST_F(TextureWithRendererTest, ResetReleasesTheOldTexture)
{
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

TEST_F(TextureWithRendererTest, ResetToTheSameTextureKeepsIt)
{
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

TEST_F(TextureWithRendererTest, SwapExchangesTextures)
{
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

TEST_F(TextureWithRendererTest, ColorMod)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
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

TEST_F(TextureWithRendererTest, AlphaMod)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    Uint8 alpha = 0;
    EXPECT_TRUE(t.setAlphaMod(128));
    EXPECT_TRUE(t.getAlphaMod(alpha));
    EXPECT_EQ(alpha, 128);
    float alphaf = 0.0f;
    EXPECT_TRUE(t.setAlphaModFloat(0.25f));
    EXPECT_TRUE(t.getAlphaModFloat(alphaf));
    EXPECT_FLOAT_EQ(alphaf, 0.25f);
}

TEST_F(TextureWithRendererTest, BlendAndScaleModes)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    SDL_BlendMode blendMode = SDL_BLENDMODE_NONE;
    EXPECT_TRUE(t.setBlendMode(SDL_BLENDMODE_ADD));
    EXPECT_TRUE(t.getBlendMode(blendMode));
    EXPECT_EQ(blendMode, SDL_BLENDMODE_ADD);
    SDL_ScaleMode scaleMode = SDL_SCALEMODE_LINEAR;
    EXPECT_TRUE(t.setScaleMode(SDL_SCALEMODE_NEAREST));
    EXPECT_TRUE(t.getScaleMode(scaleMode));
    EXPECT_EQ(scaleMode, SDL_SCALEMODE_NEAREST);
}

TEST_F(TextureWithRendererTest, Properties)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    EXPECT_TRUE(t.getProperties());
    EXPECT_FALSE(t.getProperties().owns());
    EXPECT_EQ(t.getProperties().get(), SDL_GetTextureProperties(t.get()));
}

TEST_F(TextureWithRendererTest, PropertiesOutliveABorrowedHandle)
{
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

TEST_F(TextureWithRendererTest, ChangesAreSharedByCopies)
{
    Texture a(newTexture());
    ASSERT_TRUE(a);
    Texture b(a);
    EXPECT_TRUE(a.setAlphaMod(7));
    Uint8 alpha = 0;
    EXPECT_TRUE(b.getAlphaMod(alpha));
    EXPECT_EQ(alpha, 7);
}

TEST_F(TextureWithRendererTest, Update)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    Uint8 pixels[SIZE * SIZE * 4];
    for (int i = 0; i < SIZE * SIZE; ++i)
    {
        pixels[i * 4 + 0] = 255;
        pixels[i * 4 + 1] = 0;
        pixels[i * 4 + 2] = 255;
        pixels[i * 4 + 3] = 255;
    }
    EXPECT_TRUE(t.update(nullptr, pixels, SIZE * 4));
    expectColor(render(t), 255, 0, 255);
}

TEST_F(TextureWithRendererTest, LockWritesPixels)
{
    Texture t(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, SIZE, SIZE);
    ASSERT_TRUE(t);
    {
        auto lock = t.lock();
        ASSERT_TRUE(lock);
        ASSERT_NE(lock.pixels(), nullptr);
        EXPECT_GE(lock.pitch(), SIZE * 4);
        EXPECT_EQ(lock.surface(), nullptr);
        for (int y = 0; y < SIZE; ++y)
        {
            Uint8 *row = static_cast<Uint8 *>(lock.pixels()) + y * lock.pitch();
            for (int x = 0; x < SIZE; ++x)
            {
                row[x * 4 + 0] = 0;
                row[x * 4 + 1] = 0;
                row[x * 4 + 2] = 255;
                row[x * 4 + 3] = 255;
            }
        }
    }
    expectColor(render(t), 0, 0, 255);
}

TEST_F(TextureWithRendererTest, LockToSurfaceWritesPixels)
{
    Texture t(renderer_, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, SIZE, SIZE);
    ASSERT_TRUE(t);
    {
        auto lock = t.lockToSurface();
        ASSERT_TRUE(lock);
        ASSERT_NE(lock.surface(), nullptr);
        EXPECT_EQ(lock.pixels(), lock.surface()->pixels);
        EXPECT_EQ(lock.pitch(), lock.surface()->pitch);
        EXPECT_TRUE(SDL_ClearSurface(lock.surface(), 1.0f, 1.0f, 0.0f, 1.0f));
    }
    expectColor(render(t), 255, 255, 0);
}

TEST_F(TextureWithRendererTest, LockAStaticTextureFails)
{
    Texture t(newTexture());
    ASSERT_TRUE(t);
    auto lock = t.lock();
    EXPECT_FALSE(lock);
    EXPECT_EQ(lock.pixels(), nullptr);
    EXPECT_EQ(lock.pitch(), 0);
}
