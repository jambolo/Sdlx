// Tests for Palette, the owning SDL_Palette wrapper. These run headless: they use in-memory palettes and surfaces, and
// a software renderer that draws to a surface.
//
// An SDL_Palette has a reference count. A test holds an extra reference to the palette it wraps, so that it can tell
// whether the wrapper released its own reference: the count drops back to 1.

#include <Sdlx/Palette.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using Sdlx::Palette;
using Sdlx::Surface;
using Sdlx::Texture;

static_assert(std::is_nothrow_copy_constructible_v<Palette>, "Palette must be nothrow copyable");
static_assert(std::is_nothrow_copy_assignable_v<Palette>, "Palette must be nothrow copyable");
static_assert(std::is_nothrow_move_constructible_v<Palette>, "Palette must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<Palette>, "Palette must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<Palette>, "Palette must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_Palette *, Palette>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<int, Palette>, "Creating a palette must be explicit");
static_assert(!std::is_convertible_v<Palette, bool>, "operator bool must be explicit");

namespace
{

SDL_Color const RED{255, 0, 0, 255};
SDL_Color const GREEN{0, 255, 0, 255};
SDL_Color const BLUE{0, 0, 255, 255};
SDL_Color const WHITE{255, 255, 255, 255};

bool operator==(SDL_Color a, SDL_Color b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

// Returns a new palette with an extra reference, so that it survives the wrapper that owns it
SDL_Palette *newTrackedPalette()
{
    SDL_Palette *p = SDL_CreatePalette(4);
    if (p != nullptr)
    {
        ++p->refcount;
    }
    return p;
}

} // namespace

TEST(PaletteTest, DefaultOwnsNothing)
{
    Palette p;
    EXPECT_EQ(p.get(), nullptr);
    EXPECT_FALSE(p);
    EXPECT_EQ(p.size(), 0);
    EXPECT_EQ(p.colors(), nullptr);
}

TEST(PaletteTest, CreatesAWhitePalette)
{
    Palette p(3);
    ASSERT_TRUE(p);
    EXPECT_EQ(p.size(), 3);
    EXPECT_EQ(p->ncolors, 3);
    EXPECT_EQ(p->refcount, 1);
    ASSERT_NE(p.colors(), nullptr);
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_TRUE(p.colors()[i] == WHITE);
    }
}

TEST(PaletteTest, CreatingAnEmptyPaletteFails)
{
    Palette p(0);
    EXPECT_FALSE(p);
}

TEST(PaletteTest, CreatesAPaletteFromColors)
{
    SDL_Color const colors[] = {RED, GREEN, BLUE};
    Palette p(colors, 3);
    ASSERT_TRUE(p);
    EXPECT_EQ(p.size(), 3);
    SDL_Color color{};
    EXPECT_TRUE(p.getColor(0, color));
    EXPECT_TRUE(color == RED);
    EXPECT_TRUE(p.getColor(2, color));
    EXPECT_TRUE(color == BLUE);
}

TEST(PaletteTest, CreatingFromNoColorsFails)
{
    Palette p(nullptr, 3);
    EXPECT_FALSE(p);
}

TEST(PaletteTest, DestructorReleasesThePalette)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette p(raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, CopyConstructionSharesThePalette)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette a(raw);
        Palette b(a);
        EXPECT_EQ(b.get(), raw);
        EXPECT_EQ(raw->refcount, 3);
        EXPECT_TRUE(a.setColor(1, GREEN));
        SDL_Color color{};
        EXPECT_TRUE(b.getColor(1, color));
        EXPECT_TRUE(color == GREEN);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, CopyAssignmentReleasesTheOldPalette)
{
    SDL_Palette *first = newTrackedPalette();
    SDL_Palette *second = newTrackedPalette();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Palette a(first);
        Palette b(second);
        a = b;
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(second->refcount, 3);
    }
    EXPECT_EQ(second->refcount, 1);
    SDL_DestroyPalette(first);
    SDL_DestroyPalette(second);
}

TEST(PaletteTest, CopyAssignmentBetweenSharersKeepsTheCount)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette a(raw);
        Palette b(a);
        a = b;
        Palette &alias = a;
        a = alias;
        EXPECT_EQ(raw->refcount, 3);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, MoveConstructionTransfersOwnership)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette a(raw);
        Palette b(std::move(a));
        EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(b.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, MoveAssignmentReleasesTheOldPalette)
{
    SDL_Palette *first = newTrackedPalette();
    SDL_Palette *second = newTrackedPalette();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Palette a(first);
        Palette b(second);
        a = std::move(b);
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(a.get(), second);
        EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
        EXPECT_EQ(second->refcount, 2);
    }
    EXPECT_EQ(second->refcount, 1);
    SDL_DestroyPalette(first);
    SDL_DestroyPalette(second);
}

TEST(PaletteTest, MoveAssignmentBetweenSharersReleasesOneReference)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette a(raw);
        Palette b(a);
        a = std::move(b);
        EXPECT_EQ(a.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, SelfMoveAssignmentKeepsThePalette)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette p(raw);
        Palette &alias = p;
        p = std::move(alias);
        EXPECT_EQ(p.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, ReleaseGivesUpOwnership)
{
    SDL_Palette *raw = SDL_CreatePalette(4);
    ASSERT_NE(raw, nullptr);
    {
        Palette p(raw);
        EXPECT_EQ(p.release(), raw);
        EXPECT_EQ(p.get(), nullptr);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, ResetReleasesTheOldPalette)
{
    SDL_Palette *first = newTrackedPalette();
    SDL_Palette *second = newTrackedPalette();
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    {
        Palette p(first);
        p.reset(second);
        EXPECT_EQ(first->refcount, 1);
        EXPECT_EQ(p.get(), second);
        p.reset();
        EXPECT_EQ(second->refcount, 1);
        EXPECT_EQ(p.get(), nullptr);
    }
    SDL_DestroyPalette(first);
    SDL_DestroyPalette(second);
}

TEST(PaletteTest, ResetToTheSamePaletteKeepsIt)
{
    SDL_Palette *raw = newTrackedPalette();
    ASSERT_NE(raw, nullptr);
    {
        Palette p(raw);
        p.reset(raw);
        EXPECT_EQ(p.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, SwapExchangesPalettes)
{
    Palette a(2);
    Palette b(3);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_Palette *first = a.get();
    SDL_Palette *second = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), second);
    EXPECT_EQ(b.get(), first);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), first);
    EXPECT_EQ(b.get(), second);
}

TEST(PaletteTest, SetColors)
{
    Palette p(4);
    ASSERT_TRUE(p);
    Uint32 const oldVersion = p->version;
    SDL_Color const colors[] = {RED, GREEN};
    EXPECT_TRUE(p.setColors(colors, 1, 2));
    EXPECT_NE(p->version, oldVersion);
    EXPECT_TRUE(p.colors()[0] == WHITE);
    EXPECT_TRUE(p.colors()[1] == RED);
    EXPECT_TRUE(p.colors()[2] == GREEN);
    EXPECT_TRUE(p.colors()[3] == WHITE);
    EXPECT_TRUE(p.setColor(3, BLUE));
    EXPECT_TRUE(p.colors()[3] == BLUE);
}

TEST(PaletteTest, SetColorsPastTheEndSetsWhatFits)
{
    Palette p(3);
    ASSERT_TRUE(p);
    SDL_Color const colors[] = {RED, GREEN};
    EXPECT_FALSE(p.setColors(colors, 2, 2));
    EXPECT_TRUE(p.colors()[2] == RED);
    EXPECT_TRUE(p.colors()[1] == WHITE);
}

TEST(PaletteTest, InvalidArgumentsChangeNothing)
{
    Palette p(3);
    ASSERT_TRUE(p);
    SDL_Color const colors[] = {RED, GREEN};
    EXPECT_FALSE(p.setColors(nullptr, 0, 1));
    EXPECT_FALSE(p.setColors(colors, -1, 2));
    EXPECT_FALSE(p.setColors(colors, 4, 1));
    EXPECT_FALSE(p.setColors(colors, 0, -1));
    EXPECT_FALSE(p.setColor(3, RED));
    EXPECT_FALSE(p.setColor(-1, RED));
    for (int i = 0; i < 3; ++i)
    {
        EXPECT_TRUE(p.colors()[i] == WHITE);
    }
    SDL_Color color{};
    EXPECT_FALSE(p.getColor(3, color));
    EXPECT_FALSE(p.getColor(-1, color));
}

TEST(PaletteTest, AccessorsFailWithoutAPalette)
{
    Palette p;
    SDL_Color color{};
    EXPECT_FALSE(p.getColor(0, color));
    EXPECT_FALSE(p.setColor(0, RED));
    EXPECT_FALSE(p.clone());
}

TEST(PaletteTest, CloneIsIndependent)
{
    SDL_Color const colors[] = {RED, GREEN};
    Palette p(colors, 2);
    ASSERT_TRUE(p);
    Palette copy = p.clone();
    ASSERT_TRUE(copy);
    EXPECT_NE(copy.get(), p.get());
    EXPECT_EQ(copy.size(), 2);
    EXPECT_TRUE(copy.colors()[1] == GREEN);
    EXPECT_TRUE(copy.setColor(1, BLUE));
    EXPECT_TRUE(p.colors()[1] == GREEN);
}

TEST(PaletteTest, SurfaceKeepsItsOwnReference)
{
    Surface s(2, 2, SDL_PIXELFORMAT_INDEX8);
    ASSERT_TRUE(s);
    SDL_Palette *raw = nullptr;
    {
        SDL_Color const colors[] = {RED, GREEN};
        Palette p(colors, 2);
        ASSERT_TRUE(p);
        raw = p.get();
        EXPECT_TRUE(s.setPalette(p));
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(s.getPalette().get(), raw);
    EXPECT_EQ(raw->refcount, 1);
    ASSERT_TRUE(s.writePixel(0, 0, 0, 255, 0, 255));
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;
    Uint8 a = 0;
    EXPECT_TRUE(s.readPixel(0, 0, r, g, b, a));
    EXPECT_EQ(r, 0);
    EXPECT_EQ(g, 255);
    EXPECT_TRUE(s.setPalette(Palette()));
    EXPECT_FALSE(s.getPalette());
}

TEST(PaletteTest, TextureKeepsItsOwnReference)
{
    Surface target(2, 2, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(target);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(target.get());
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    {
        Texture t(renderer, SDL_PIXELFORMAT_INDEX8, SDL_TEXTUREACCESS_STATIC, 2, 2);
        if (!t)
        {
            SDL_DestroyRenderer(renderer);
            GTEST_SKIP() << "The software renderer doesn't support indexed textures: " << SDL_GetError();
        }
        Palette p(2);
        ASSERT_TRUE(p);
        EXPECT_TRUE(t.setPalette(p));
        EXPECT_EQ(t.getPalette().get(), p.get());
        EXPECT_GE(p->refcount, 2);
    }
    SDL_DestroyRenderer(renderer);
}

TEST(PaletteTest, ShareAddsAReference)
{
    SDL_Palette *raw = SDL_CreatePalette(4);
    ASSERT_NE(raw, nullptr);
    {
        Palette p = Palette::share(raw);
        EXPECT_EQ(p.get(), raw);
        EXPECT_EQ(raw->refcount, 2);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST(PaletteTest, ShareNothingOwnsNothing)
{
    Palette p = Palette::share(nullptr);
    EXPECT_FALSE(p);
}

TEST(PaletteTest, TexturePaletteOutlivesItsTexture)
{
    Surface target(2, 2, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(target);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(target.get());
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    Palette fromTexture;
    {
        Texture t(renderer, SDL_PIXELFORMAT_INDEX8, SDL_TEXTUREACCESS_STATIC, 2, 2);
        ASSERT_TRUE(t) << SDL_GetError();
        ASSERT_TRUE(t.setPalette(Palette(3)));
        fromTexture = t.getPalette();
        ASSERT_TRUE(fromTexture);
    }
    EXPECT_EQ(fromTexture->refcount, 1);
    EXPECT_EQ(fromTexture.size(), 3);
    SDL_DestroyRenderer(renderer);
}

class PaletteLifetime : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PaletteLifetime, UsableAfterQuit)
{
    SDL_Color const colors[2] = {{10, 20, 30, 255}, {40, 50, 60, 255}};
    Palette p(colors, 2);
    ASSERT_TRUE(p);
    SDL_Quit();
    EXPECT_TRUE(p);
    EXPECT_EQ(p.size(), 2);
    SDL_Color c{};
    ASSERT_TRUE(p.getColor(0, c));
    EXPECT_EQ(c.r, 10);
    EXPECT_EQ(c.g, 20);
    EXPECT_EQ(c.b, 30);
    ASSERT_TRUE(p.getColor(1, c));
    EXPECT_EQ(c.r, 40);
    EXPECT_EQ(c.g, 50);
    EXPECT_EQ(c.b, 60);
    EXPECT_TRUE(p.setColor(1, SDL_Color{1, 2, 3, 255}));
    ASSERT_TRUE(p.getColor(1, c));
    EXPECT_EQ(c.r, 1);
    EXPECT_EQ(c.g, 2);
    EXPECT_EQ(c.b, 3);
    Palette cl = p.clone();
    ASSERT_TRUE(cl);
    EXPECT_EQ(cl.size(), 2);
    EXPECT_TRUE(cl.setColor(0, SDL_Color{7, 8, 9, 255}));
    ASSERT_TRUE(p.getColor(0, c));
    EXPECT_EQ(c.r, 10);
}

TEST_F(PaletteLifetime, DestroyedAfterQuitDropsItsReference)
{
    SDL_Palette *raw = SDL_CreatePalette(4);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    ++raw->refcount;
    {
        Palette p(raw);
        SDL_Quit();
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}

TEST_F(PaletteLifetime, ShareSurvivesQuit)
{
    SDL_Palette *raw = SDL_CreatePalette(2);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    SDL_Color const colors[2] = {{11, 12, 13, 255}, {21, 22, 23, 255}};
    ASSERT_TRUE(SDL_SetPaletteColors(raw, colors, 0, 2));
    {
        Palette s = Palette::share(raw);
        EXPECT_EQ(raw->refcount, 2);
        SDL_Quit();
        EXPECT_TRUE(s);
        EXPECT_EQ(s.size(), 2);
        SDL_Color c{};
        ASSERT_TRUE(s.getColor(0, c));
        EXPECT_EQ(c.r, 11);
        ASSERT_TRUE(s.getColor(1, c));
        EXPECT_EQ(c.r, 21);
    }
    EXPECT_EQ(raw->refcount, 1);
    SDL_DestroyPalette(raw);
}
