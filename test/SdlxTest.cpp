// Tests for the helpers in Sdlx.h and for Sprite::draw. These run headless:
// they use in-memory surfaces and the SDL event queue, and never create a
// window.

#include <Sdlx/Sdlx.h>
#include <Sdlx/Sprite.h>
#include <Sdlx/Surface.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace
{

struct Pixel
{
    Uint8 r, g, b;
    bool operator==(Pixel const &o) const
    {
        return r == o.r && g == o.g && b == o.b;
    }
};

std::ostream &operator<<(std::ostream &os, Pixel const &p)
{
    return os << "(" << int(p.r) << "," << int(p.g) << "," << int(p.b) << ")";
}

constexpr Pixel BLACK = {0, 0, 0};
constexpr Pixel RED = {255, 0, 0};
constexpr Pixel GREEN = {0, 255, 0};
constexpr Pixel BLUE = {0, 0, 255};
constexpr Pixel MAGENTA = {255, 0, 255};

SDL_Surface *newSurface(int w, int h, Pixel fill)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (s != nullptr)
    {
        SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGB(s, fill.r, fill.g, fill.b));
    }
    return s;
}

void fill(SDL_Surface *s, SDL_Rect rect, Pixel p)
{
    SDL_FillSurfaceRect(s, &rect, SDL_MapSurfaceRGB(s, p.r, p.g, p.b));
}

Pixel at(SDL_Surface *s, int x, int y)
{
    Pixel p = {0, 0, 0};
    Uint8 a;
    EXPECT_TRUE(SDL_ReadSurfacePixel(s, x, y, &p.r, &p.g, &p.b, &a)) << SDL_GetError();
    return p;
}

// Owns a surface for the duration of a test
struct SurfacePtr
{
    explicit SurfacePtr(SDL_Surface *s = nullptr) : surface(s)
    {
    }
    ~SurfacePtr()
    {
        SDL_DestroySurface(surface);
    }
    SurfacePtr(SurfacePtr const &) = delete;
    SurfacePtr &operator=(SurfacePtr const &) = delete;
    SDL_Surface *get() const
    {
        return surface;
    }
    SDL_Surface *surface;
};

// A temporary file path that is removed when the object goes out of scope
struct TempFile
{
    explicit TempFile(std::string const &name) : path((std::filesystem::temp_directory_path() / name).string())
    {
    }
    ~TempFile()
    {
        std::remove(path.c_str());
    }
    std::string path;
};

// A 3x3 blue 8-bit RGB PNG file. It is embedded so that the tests need no PNG
// writer (SDL_SavePNG requires SDL 3.4).
unsigned char const BLUE_3X3_PNG[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
    0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x08, 0x02, 0x00, 0x00, 0x00, 0xd9, 0x4a, 0x22, 0xe8, 0x00, 0x00, 0x00,
    0x0f, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x60, 0x60, 0xf8, 0x0f, 0x43, 0x98, 0x2c, 0x00, 0x7d, 0xa0,
    0x08, 0xf8, 0xa6, 0x20, 0x7f, 0x64, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

bool writeFile(std::string const &path, unsigned char const *data, size_t size)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<char const *>(data), std::streamsize(size));
    return file.good();
}

// Saves an 8-bit paletted BMP that is one pixel high and has one pixel for each
// palette entry: pixel i has the color palette[i].
bool savePalettedBmp(std::string const &path, std::vector<SDL_Color> const &palette)
{
    SurfacePtr surface(SDL_CreateSurface(int(palette.size()), 1, SDL_PIXELFORMAT_INDEX8));
    if (surface.get() == nullptr)
    {
        return false;
    }

    SDL_Palette *p = SDL_CreateSurfacePalette(surface.get());
    if (p == nullptr || !SDL_SetPaletteColors(p, palette.data(), 0, int(palette.size())))
    {
        return false;
    }

    Uint8 *pixels = static_cast<Uint8 *>(surface.get()->pixels);
    for (size_t i = 0; i < palette.size(); ++i)
    {
        pixels[i] = Uint8(i);
    }

    return SDL_SaveBMP(surface.get(), path.c_str());
}

} // anonymous namespace

static_assert(std::is_same_v<decltype(Sdlx::loadSurface("")), Sdlx::Surface>);
static_assert(std::is_same_v<decltype(Sdlx::loadColorKeyedSurface("", SDL_Color{0, 0, 0, 255})), Sdlx::Surface>);

/********************************************************************************************************************/
/* Image loading */
/********************************************************************************************************************/

TEST(LoadSurfaceTest, LoadsBmp)
{
    SurfacePtr source(newSurface(4, 2, RED));
    fill(source.get(), SDL_Rect{2, 0, 2, 2}, GREEN);
    TempFile file("sdlx_test_load.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_EQ(image.get()->w, 4);
    EXPECT_EQ(image.get()->h, 2);
    EXPECT_EQ(at(image.get(), 0, 0), RED);
    EXPECT_EQ(at(image.get(), 3, 1), GREEN);
}

TEST(LoadSurfaceTest, LoadsPng)
{
    TempFile file("sdlx_test_load.png");
    ASSERT_TRUE(writeFile(file.path, BLUE_3X3_PNG, sizeof(BLUE_3X3_PNG)));

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_EQ(image.get()->w, 3);
    EXPECT_EQ(image.get()->h, 3);
    EXPECT_EQ(at(image.get(), 1, 1), BLUE);
}

TEST(LoadSurfaceTest, MissingFileReturnsNull)
{
    SDL_ClearError();
    Sdlx::Surface image = Sdlx::loadSurface("this/file/does/not/exist.png");

    EXPECT_FALSE(image);
    EXPECT_EQ(image.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadSurfaceTest, ReturnsAnOwner)
{
    SurfacePtr source(newSurface(2, 1, RED));
    TempFile file("sdlx_test_load_owner.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_TRUE(image) << SDL_GetError();
    EXPECT_TRUE(image.owns());
    EXPECT_EQ(image->refcount, 1);
}

TEST(LoadColorKeyedSurfaceTest, SetsColorKey)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    TempFile file("sdlx_test_key.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_TRUE(SDL_SurfaceHasColorKey(image.get()));

    Uint32 key = 0;
    ASSERT_TRUE(SDL_GetSurfaceColorKey(image.get(), &key));
    EXPECT_EQ(key, SDL_MapSurfaceRGB(image.get(), 255, 0, 255));
}

TEST(LoadColorKeyedSurfaceTest, KeyedPixelsAreNotBlitted)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    fill(source.get(), SDL_Rect{1, 0, 1, 1}, RED);
    TempFile file("sdlx_test_keyblit.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(2, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), BLUE); // the key color is transparent
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
}

TEST(LoadColorKeyedSurfaceTest, PalettedImageIsConvertedToTrueColor)
{
    TempFile file("sdlx_test_palette.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path, {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}})) << SDL_GetError();

    // Check that the file really is loaded as a paletted surface, or the other
    // paletted tests would prove nothing.
    Sdlx::Surface plain = Sdlx::loadSurface(file.path.c_str());
    ASSERT_NE(plain.get(), nullptr) << SDL_GetError();
    ASSERT_TRUE(SDL_ISPIXELFORMAT_INDEXED(plain.get()->format));

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_FALSE(SDL_ISPIXELFORMAT_INDEXED(image.get()->format));
    EXPECT_TRUE(SDL_SurfaceHasColorKey(image.get()));
    EXPECT_EQ(image.get()->w, 2);
    EXPECT_EQ(image.get()->h, 1);
}

TEST(LoadColorKeyedSurfaceTest, PalettedImageWithoutTheKeyColorHasNoTransparentPixels)
{
    // Pink is the palette entry nearest to the magenta key, but it is not the key
    constexpr Pixel PINK = {255, 0, 200};
    TempFile file("sdlx_test_palette_nokey.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path, {SDL_Color{255, 0, 200, 255}, SDL_Color{255, 0, 0, 255}})) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(2, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), PINK);
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
}

TEST(LoadColorKeyedSurfaceTest, EveryPaletteEntryOfTheKeyColorIsTransparent)
{
    TempFile file("sdlx_test_palette_twice.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path,
                                {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}, SDL_Color{255, 0, 255, 255}}))
        << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(3, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), BLUE);
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
    EXPECT_EQ(at(dst.get(), 2, 0), BLUE);
}

TEST(LoadColorKeyedSurfaceTest, MissingFileReturnsNull)
{
    SDL_ClearError();
    Sdlx::Surface image = Sdlx::loadColorKeyedSurface("this/file/does/not/exist.png", SDL_Color{0, 0, 0, 255});

    EXPECT_FALSE(image);
    EXPECT_EQ(image.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadColorKeyedSurfaceTest, ReturnsAnOwner)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    TempFile trueColorFile("sdlx_test_key_owner.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), trueColorFile.path.c_str())) << SDL_GetError();
    TempFile palettedFile("sdlx_test_key_owner_palette.bmp");
    ASSERT_TRUE(savePalettedBmp(palettedFile.path, {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}}))
        << SDL_GetError();

    Sdlx::Surface trueColor = Sdlx::loadColorKeyedSurface(trueColorFile.path.c_str(), SDL_Color{255, 0, 255, 255});
    Sdlx::Surface paletted = Sdlx::loadColorKeyedSurface(palettedFile.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_TRUE(trueColor) << SDL_GetError();
    EXPECT_TRUE(trueColor.owns());
    EXPECT_EQ(trueColor->refcount, 1);
    EXPECT_TRUE(trueColor.hasColorKey());

    ASSERT_TRUE(paletted) << SDL_GetError();
    EXPECT_TRUE(paletted.owns());
    EXPECT_EQ(paletted->refcount, 1);
    EXPECT_TRUE(paletted.hasColorKey());
}

/********************************************************************************************************************/
/* Sprite::draw */
/********************************************************************************************************************/

namespace
{

// An 8x8 sheet: the left half is red and the right half is green
class SpriteDrawTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        sheet = Sdlx::Surface(newSurface(8, 8, RED));
        ASSERT_TRUE(sheet);
        fill(sheet.get(), SDL_Rect{4, 0, 4, 8}, GREEN);
        dst = Sdlx::Surface(newSurface(32, 32, BLACK));
        ASSERT_TRUE(dst);
    }

    Sdlx::Surface sheet;
    Sdlx::Surface dst;
};

} // anonymous namespace

TEST_F(SpriteDrawTest, DrawsSubRegionAtPositionMinusOffset)
{
    Sdlx::Sprite sprite(sheet, SDL_Rect{4, 0, 4, 8}, 1, 1, 10.0f, 10.0f);
    EXPECT_TRUE(sprite.draw(dst));

    // Drawn at (9, 9), size 4x8
    EXPECT_EQ(at(dst.get(), 9, 9), GREEN);
    EXPECT_EQ(at(dst.get(), 12, 16), GREEN);
    EXPECT_EQ(at(dst.get(), 8, 9), BLACK);
    EXPECT_EQ(at(dst.get(), 13, 9), BLACK);
    EXPECT_EQ(at(dst.get(), 9, 8), BLACK);
    EXPECT_EQ(at(dst.get(), 9, 17), BLACK);
}

TEST_F(SpriteDrawTest, EmptyRectDrawsWholeSheet)
{
    Sdlx::Sprite sprite(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, 2.0f, 3.0f);
    EXPECT_TRUE(sprite.draw(dst));

    EXPECT_EQ(at(dst.get(), 2, 3), RED);
    EXPECT_EQ(at(dst.get(), 5, 3), RED);
    EXPECT_EQ(at(dst.get(), 6, 3), GREEN);
    EXPECT_EQ(at(dst.get(), 9, 10), GREEN);
    EXPECT_EQ(at(dst.get(), 10, 10), BLACK);
}

TEST_F(SpriteDrawTest, PositionIsRoundedToNearestPixel)
{
    Sdlx::Sprite down(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, 10.4f, 10.4f);
    EXPECT_TRUE(down.draw(dst));
    EXPECT_EQ(at(dst.get(), 10, 10), RED);
    EXPECT_EQ(at(dst.get(), 9, 10), BLACK);

    Sdlx::Surface other(newSurface(32, 32, BLACK));
    Sdlx::Sprite up(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, 10.6f, 10.6f);
    EXPECT_TRUE(up.draw(other));
    EXPECT_EQ(at(other.get(), 11, 11), RED);
    EXPECT_EQ(at(other.get(), 10, 10), BLACK);
}

TEST_F(SpriteDrawTest, NegativePositionIsRoundedToNearestPixel)
{
    // -1.2 rounds to -1, so the first column and row of the sheet are clipped
    Sdlx::Sprite up(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, -1.2f, -1.2f);
    EXPECT_TRUE(up.draw(dst));
    EXPECT_EQ(at(dst.get(), 2, 0), RED);
    EXPECT_EQ(at(dst.get(), 3, 0), GREEN);
    EXPECT_EQ(at(dst.get(), 6, 6), GREEN);
    EXPECT_EQ(at(dst.get(), 7, 0), BLACK);
    EXPECT_EQ(at(dst.get(), 0, 7), BLACK);

    // -1.6 rounds to -2
    Sdlx::Surface other(newSurface(32, 32, BLACK));
    Sdlx::Sprite down(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, -1.6f, -1.6f);
    EXPECT_TRUE(down.draw(other));
    EXPECT_EQ(at(other.get(), 1, 0), RED);
    EXPECT_EQ(at(other.get(), 2, 0), GREEN);
    EXPECT_EQ(at(other.get(), 5, 5), GREEN);
    EXPECT_EQ(at(other.get(), 6, 0), BLACK);
    EXPECT_EQ(at(other.get(), 0, 6), BLACK);
}

TEST_F(SpriteDrawTest, NewAnimatedSpriteDrawsItsFirstFrameNotTheWholeSheet)
{
    auto group = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();
    group->images.push_back({SDL_Rect{0, 0, 4, 8}, 0, 0}); // red
    group->images.push_back({SDL_Rect{4, 0, 4, 8}, 0, 0}); // green
    Sdlx::AnimatedSprite::Animation animation;
    animation.frames = {{0, 1.0f}, {1, 1.0f}};
    group->animations.push_back(animation);

    // Drawn without calling playAnimation
    Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);
    EXPECT_TRUE(sprite.draw(dst));

    EXPECT_EQ(at(dst.get(), 4, 4), RED);
    EXPECT_EQ(at(dst.get(), 7, 4), RED);
    EXPECT_EQ(at(dst.get(), 8, 4), BLACK); // the green half of the sheet is not drawn
}

TEST_F(SpriteDrawTest, AnimatedSpriteWithoutAnImageDrawsNothing)
{
    // A plain Sprite with an empty rectangle draws the whole sheet. An animated
    // sprite with no current image must not.
    auto empty = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();
    Sdlx::AnimatedSprite sprite(sheet, empty, 4.0f, 4.0f);
    EXPECT_TRUE(sprite.draw(dst));

    EXPECT_EQ(at(dst.get(), 4, 4), BLACK);
    EXPECT_EQ(at(dst.get(), 8, 4), BLACK);

    // The same through a pointer to the base class
    Sdlx::Sprite const &base = sprite;
    EXPECT_TRUE(base.draw(dst));

    EXPECT_EQ(at(dst.get(), 4, 4), BLACK);
}

TEST_F(SpriteDrawTest, AnimatedSpriteDrawsCurrentFrame)
{
    auto group = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();
    group->images.push_back({SDL_Rect{0, 0, 4, 8}, 0, 0}); // red
    group->images.push_back({SDL_Rect{4, 0, 4, 8}, 0, 0}); // green
    Sdlx::AnimatedSprite::Animation animation;
    animation.mode = Sdlx::AnimatedSprite::Animation::MODE_LOOP;
    animation.frames = {{0, 1.0f}, {1, 1.0f}};
    group->animations.push_back(animation);

    Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);
    sprite.playAnimation(0);
    EXPECT_TRUE(sprite.draw(dst));
    EXPECT_EQ(at(dst.get(), 4, 4), RED);

    sprite.advanceTime(1.0f);
    EXPECT_TRUE(sprite.draw(dst));
    EXPECT_EQ(at(dst.get(), 4, 4), GREEN);
}

/********************************************************************************************************************/
/* Sprite lifetimes */
/********************************************************************************************************************/

namespace
{

class SpriteLifetime : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }
};

// An owner 8x8 sheet: the left half is red and the right half is green
Sdlx::Surface newSheet()
{
    Sdlx::Surface sheet(newSurface(8, 8, RED));
    fill(sheet.get(), SDL_Rect{4, 0, 4, 8}, GREEN);
    return sheet;
}

// Two images (red, green) and one looping animation over both
std::shared_ptr<Sdlx::AnimatedSprite::AnimationGroup> newGroup()
{
    auto group = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();
    group->images.push_back({SDL_Rect{0, 0, 4, 8}, 0, 0});
    group->images.push_back({SDL_Rect{4, 0, 4, 8}, 0, 0});
    Sdlx::AnimatedSprite::Animation animation;
    animation.mode = Sdlx::AnimatedSprite::Animation::MODE_LOOP;
    animation.frames = {{0, 1.0f}, {1, 1.0f}};
    group->animations.push_back(animation);
    return group;
}

} // anonymous namespace

TEST_F(SpriteLifetime, SpriteKeepsItsSheetAlive)
{
    Sdlx::Surface sheet = newSheet();
    SDL_Surface *raw = sheet.get();
    Sdlx::Surface watch = Sdlx::Surface::borrow(raw);
    {
        Sdlx::Sprite sprite(sheet);
        EXPECT_EQ(raw->refcount, 2);
        sheet.reset();
        EXPECT_EQ(raw->refcount, 1);
        EXPECT_TRUE(watch);

        Sdlx::Surface dst(newSurface(16, 16, BLACK));
        EXPECT_TRUE(sprite.draw(dst));
        EXPECT_EQ(at(dst.get(), 0, 0), RED);
    }
    EXPECT_FALSE(watch);
}

TEST_F(SpriteLifetime, CopiesOfASpriteShareTheSheet)
{
    Sdlx::Surface sheet = newSheet();
    Sdlx::Sprite a(sheet);
    EXPECT_EQ(sheet->refcount, 2);
    {
        Sdlx::Sprite b = a;
        EXPECT_EQ(sheet->refcount, 3);
        Sdlx::Sprite c;
        c = a;
        EXPECT_EQ(sheet->refcount, 4);
    }
    EXPECT_EQ(sheet->refcount, 2);
}

TEST_F(SpriteLifetime, SpriteFromABorrowedSheetDoesNotKeepItAlive)
{
    Sdlx::Surface sheet = newSheet();
    Sdlx::Surface borrowed = Sdlx::Surface::borrow(sheet.get());
    Sdlx::Sprite sprite(borrowed);
    EXPECT_EQ(sheet->refcount, 1);

    Sdlx::Surface dst1(newSurface(16, 16, BLACK));
    EXPECT_TRUE(sprite.draw(dst1));
    EXPECT_EQ(at(dst1.get(), 0, 0), RED);

    sheet.reset();
    Sdlx::Surface dst2(newSurface(16, 16, BLACK));
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(dst2));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");
    EXPECT_EQ(at(dst2.get(), 0, 0), BLACK);
}

TEST_F(SpriteLifetime, SpriteDrawsNothingAfterQuit)
{
    Sdlx::Surface sheet = newSheet();
    Sdlx::Sprite sprite(sheet, SDL_Rect{0, 0, 4, 8});
    sheet.reset();
    SDL_Quit();

    Sdlx::Surface dst(newSurface(16, 16, BLACK));
    ASSERT_TRUE(dst) << SDL_GetError();
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(dst));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");
    EXPECT_EQ(at(dst.get(), 0, 0), BLACK);
}

TEST_F(SpriteLifetime, EmptySurfacesFailToDraw)
{
    Sdlx::Surface dst(newSurface(16, 16, BLACK));
    Sdlx::Sprite empty;
    SDL_ClearError();
    EXPECT_FALSE(empty.draw(dst));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");

    Sdlx::Surface sheet = newSheet();
    Sdlx::Sprite sprite(sheet);
    Sdlx::Surface none;
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'dst' is invalid");
}

TEST_F(SpriteLifetime, AnimatedSpriteKeepsItsGroupAlive)
{
    Sdlx::Surface sheet = newSheet();
    auto group = newGroup();
    std::weak_ptr<Sdlx::AnimatedSprite::AnimationGroup const> watch = group;
    {
        Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);
        group.reset();
        EXPECT_FALSE(watch.expired());
        sprite.advanceTime(1.0f);
        EXPECT_EQ(sprite.getFrame(), 1);

        Sdlx::Surface dst(newSurface(32, 32, BLACK));
        EXPECT_TRUE(sprite.draw(dst));
        EXPECT_EQ(at(dst.get(), 4, 4), GREEN);
    }
    EXPECT_TRUE(watch.expired());
}

TEST_F(SpriteLifetime, CopiesOfAnAnimatedSpriteShareTheGroup)
{
    Sdlx::Surface sheet = newSheet();
    auto group = newGroup();
    std::weak_ptr<Sdlx::AnimatedSprite::AnimationGroup const> watch = group;
    Sdlx::AnimatedSprite a(sheet, group);
    EXPECT_EQ(watch.use_count(), 2);
    Sdlx::AnimatedSprite b = a;
    EXPECT_EQ(watch.use_count(), 3);

    a.advanceTime(1.0f);
    EXPECT_EQ(a.getFrame(), 1);
    EXPECT_EQ(b.getFrame(), 0);
    EXPECT_EQ(sheet->refcount, 3);
}

TEST_F(SpriteLifetime, AnimatedSpriteKeepsItsSheetAlive)
{
    Sdlx::Surface sheet = newSheet();
    auto group = newGroup();
    Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);
    EXPECT_EQ(sheet->refcount, 2);
    sheet.reset();

    Sdlx::Surface dst(newSurface(32, 32, BLACK));
    EXPECT_TRUE(sprite.draw(dst));
    EXPECT_EQ(at(dst.get(), 4, 4), RED);
}

TEST_F(SpriteLifetime, AnimatedSpriteDrawsNothingAfterQuit)
{
    Sdlx::Surface sheet = newSheet();
    auto group = newGroup();
    Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);
    sheet.reset();
    SDL_Quit();

    Sdlx::Surface dst(newSurface(32, 32, BLACK));
    ASSERT_TRUE(dst) << SDL_GetError();
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(dst));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");
    EXPECT_EQ(at(dst.get(), 4, 4), BLACK);

    sprite.advanceTime(1.0f);
    EXPECT_EQ(sprite.getFrame(), 1);
}

TEST_F(SpriteLifetime, AnimatedSpriteWithoutAnImageMakesNoSdlCall)
{
    auto noAnimations = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();
    Sdlx::AnimatedSprite sprite(Sdlx::Surface{}, noAnimations);
    Sdlx::Surface dst(newSurface(16, 16, BLACK));
    SDL_SetError("unchanged");
    EXPECT_TRUE(sprite.draw(dst));
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(SpriteLifetime, LoadedSheetLivesWithItsSprite)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    fill(source.get(), SDL_Rect{1, 0, 1, 1}, RED);
    TempFile file("sdlx_test_sprite_sheet.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_TRUE(image) << SDL_GetError();
    Sdlx::Sprite sprite(image);
    image.reset();

    Sdlx::Surface dst(newSurface(2, 1, BLUE));
    EXPECT_TRUE(sprite.draw(dst));
    EXPECT_EQ(at(dst.get(), 0, 0), BLUE);
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
}

/********************************************************************************************************************/
/* eventLoop */
/********************************************************************************************************************/

namespace
{

int g_events;
int g_idleCalls;
int g_stopAfter; // handler returns false after this many events (0 = until
                 // quit)

void pushEvent(Uint32 type)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    ASSERT_TRUE(SDL_PushEvent(&e)) << SDL_GetError();
}

bool countingHandler(Sdlx::Event const &event)
{
    ++g_events;
    if (g_stopAfter > 0 && g_events >= g_stopAfter)
    {
        return false;
    }
    return event.type() != SDL_EVENT_QUIT;
}

bool idleThenQuit()
{
    ++g_idleCalls;
    if (g_idleCalls == 3)
    {
        pushEvent(SDL_EVENT_QUIT);
    }
    return true;
}

std::thread g_pusher; // pushes an event from another thread, after a delay

// Always asks not to be called again until after the next event. The first call
// arranges for an event to arrive later, and the first call after that event
// has been handled ends the loop.
bool idleUntilAnEventIsHandled()
{
    ++g_idleCalls;
    if (g_idleCalls == 1)
    {
        g_pusher = std::thread([] {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            SDL_Event e;
            SDL_zero(e);
            e.type = SDL_EVENT_USER;
            SDL_PushEvent(&e);
        });
    }
    if (g_events > 0)
    {
        pushEvent(SDL_EVENT_QUIT);
    }
    return false;
}

class EventLoopTest : public ::testing::Test
{
  protected:
    static void SetUpTestSuite()
    {
        ASSERT_TRUE(SDL_Init(SDL_INIT_EVENTS)) << SDL_GetError();
    }
    static void TearDownTestSuite()
    {
        SDL_Quit();
    }

    void SetUp() override
    {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        g_events = 0;
        g_idleCalls = 0;
        g_stopAfter = 0;
    }
};

} // anonymous namespace

TEST_F(EventLoopTest, DefaultHandlerReturnsOnQuit)
{
    pushEvent(SDL_EVENT_QUIT);

    // This would hang if the quit event were not recognized
    EXPECT_TRUE(Sdlx::eventLoop());
}

// This test is not in the EventLoopTest suite, because it needs the SDL events
// subsystem to be shut down.
TEST(EventLoopWithoutEventsTest, ReturnsFalseWhenWaitingFails)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    // Waiting for an event fails when the events subsystem is not initialized.
    // The loop must report that instead of waiting forever.
    EXPECT_FALSE(Sdlx::eventLoop());
}

TEST(EventLoopWithoutEventsTest, ReturnsFalseWithAnIdleCallbackThatAlwaysWantsToBeCalled)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    // With an idle callback, the loop polls instead of waiting. No event can
    // arrive, so it must return instead of calling the callback forever.
    g_idleCalls = 0;
    EXPECT_FALSE(Sdlx::eventLoop(nullptr, [] {
        ++g_idleCalls;
        return true;
    }));
    EXPECT_EQ(g_idleCalls, 0);
}

TEST_F(EventLoopTest, HandlerSeesEveryEventUntilQuit)
{
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_QUIT);

    Sdlx::eventLoop(countingHandler);

    EXPECT_EQ(g_events, 4);
}

TEST_F(EventLoopTest, HandlerReturningFalseStopsTheLoop)
{
    g_stopAfter = 2;
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);

    Sdlx::eventLoop(countingHandler);

    EXPECT_EQ(g_events, 2);
}

TEST_F(EventLoopTest, IdleCallbackRunsWhenThereAreNoEvents)
{
    Sdlx::eventLoop(nullptr, idleThenQuit);

    EXPECT_EQ(g_idleCalls, 3);
}

TEST_F(EventLoopTest, IdleCallbackReturningFalseIsNotCalledAgainUntilNextEvent)
{
    // After the first idle call returns false, the loop must block until the
    // event from the other thread arrives. If it kept calling the idle callback
    // instead, the callback would be called many times during the delay.
    Sdlx::eventLoop(countingHandler, idleUntilAnEventIsHandled);
    g_pusher.join();

    EXPECT_EQ(g_idleCalls, 2);
    EXPECT_EQ(g_events, 2); // the delayed event and the quit event
}

static_assert(std::is_same_v<Sdlx::EventLoopEventHandler, std::function<bool(Sdlx::Event const &)>>);
static_assert(std::is_same_v<Sdlx::EventLoopIdleCallback, std::function<bool()>>);

TEST_F(EventLoopTest, HandlerCanBeACapturingLambda)
{
    int handled = 0;
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_QUIT);

    EXPECT_TRUE(Sdlx::eventLoop([&handled](Sdlx::Event const &event) {
        ++handled;
        return event.type() != SDL_EVENT_QUIT;
    }));

    EXPECT_EQ(handled, 3);
}

TEST_F(EventLoopTest, IdleCallbackCanBeACapturingLambda)
{
    int idleCalls = 0;

    EXPECT_TRUE(Sdlx::eventLoop({}, [&idleCalls] {
        if (++idleCalls == 2)
        {
            pushEvent(SDL_EVENT_QUIT);
        }
        return true;
    }));

    EXPECT_EQ(idleCalls, 2);
}

TEST_F(EventLoopTest, EmptyFunctionsUseTheDefaults)
{
    Sdlx::EventLoopEventHandler handler;
    Sdlx::EventLoopIdleCallback idle;
    pushEvent(SDL_EVENT_QUIT);

    EXPECT_TRUE(Sdlx::eventLoop(handler, idle));
}

TEST(EventLoopWithoutEventsTest, ReturnsFalseWithCapturingCallbacks)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    int calls = 0;

    EXPECT_FALSE(Sdlx::eventLoop([&calls](Sdlx::Event const &) {
        ++calls;
        return true;
    }, [&calls] {
        ++calls;
        return true;
    }));

    EXPECT_EQ(calls, 0);
}
