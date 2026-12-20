#include <Sdlx/PixelFormat.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <type_traits>

using Sdlx::PixelFormat;

static_assert(std::is_trivially_copyable_v<PixelFormat>, "PixelFormat must be trivially copyable");
static_assert(!std::is_convertible_v<SDL_PixelFormat, PixelFormat>, "construction must be explicit");
static_assert(!std::is_convertible_v<PixelFormat, bool>, "bool conversion must be explicit");

namespace {

SDL_PixelFormat bogusFormat() {
    return static_cast<SDL_PixelFormat>(SDL_DEFINE_PIXELFORMAT(SDL_PIXELTYPE_ARRAYU8, SDL_ARRAYORDER_RGB, 0, 16, 2));
}

} // namespace

TEST(PixelFormatTest, DefaultIsUnknown) {
    PixelFormat f;
    EXPECT_EQ(f.get(), SDL_PIXELFORMAT_UNKNOWN);
    EXPECT_FALSE(f);
    EXPECT_STREQ(f.getName(), "SDL_PIXELFORMAT_UNKNOWN");
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_RGBA32));
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_RGBA32) == PixelFormat(SDL_PIXELFORMAT_RGBA32));
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_RGBA32) != PixelFormat());
}

TEST(PixelFormatTest, NamesFormats) {
    EXPECT_STREQ(PixelFormat(SDL_PIXELFORMAT_ARGB8888).getName(), "SDL_PIXELFORMAT_ARGB8888");
    EXPECT_STREQ(PixelFormat(bogusFormat()).getName(), "SDL_PIXELFORMAT_UNKNOWN");
}

TEST(PixelFormatTest, MasksOfPackedFormats) {
    int bpp = 0;
    std::uint32_t r = 0, g = 0, b = 0, a = 0;
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_ARGB8888).getMasks(bpp, r, g, b, a));
    EXPECT_EQ(bpp, 32);
    EXPECT_EQ(r, 0x00FF0000u);
    EXPECT_EQ(g, 0x0000FF00u);
    EXPECT_EQ(b, 0x000000FFu);
    EXPECT_EQ(a, 0xFF000000u);
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_RGB565).getMasks(bpp, r, g, b, a));
    EXPECT_EQ(bpp, 16);
    EXPECT_EQ(r, 0xF800u);
    EXPECT_EQ(g, 0x07E0u);
    EXPECT_EQ(b, 0x001Fu);
    EXPECT_EQ(a, 0u);
}

TEST(PixelFormatTest, MasksOfAnIndexedFormat) {
    int bpp = 0;
    std::uint32_t r = 1, g = 1, b = 1, a = 1;
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_INDEX8).getMasks(bpp, r, g, b, a));
    EXPECT_EQ(bpp, 8);
    EXPECT_EQ(r, 0u);
    EXPECT_EQ(g, 0u);
    EXPECT_EQ(b, 0u);
    EXPECT_EQ(a, 0u);
}

TEST(PixelFormatTest, MasksOfAnInvalidFormatFail) {
    int bpp = 0;
    std::uint32_t r = 0, g = 0, b = 0, a = 0;
    EXPECT_FALSE(PixelFormat(bogusFormat()).getMasks(bpp, r, g, b, a));
    EXPECT_STREQ(SDL_GetError(), "Unknown pixel format");
}

TEST(PixelFormatTest, FormatForMasks) {
    EXPECT_EQ(PixelFormat::forMasks(32, 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000).get(),
              SDL_PIXELFORMAT_ARGB8888);
    EXPECT_EQ(PixelFormat::forMasks(16, 0xF800, 0x07E0, 0x001F, 0).get(), SDL_PIXELFORMAT_RGB565);
    EXPECT_EQ(PixelFormat::forMasks(7, 0x1, 0x2, 0x4, 0).get(), SDL_PIXELFORMAT_UNKNOWN);
}

TEST(PixelFormatTest, DetailsDescribeTheFormat) {
    SDL_PixelFormatDetails d{};
    EXPECT_TRUE(PixelFormat(SDL_PIXELFORMAT_ARGB8888).getDetails(d));
    EXPECT_EQ(d.format, SDL_PIXELFORMAT_ARGB8888);
    EXPECT_EQ(d.bits_per_pixel, 32);
    EXPECT_EQ(d.bytes_per_pixel, 4);
    EXPECT_EQ(d.Rmask, 0x00FF0000u);
    EXPECT_EQ(d.Rshift, 16);
    EXPECT_EQ(d.Rbits, 8);
    EXPECT_EQ(d.Ashift, 24);
    EXPECT_EQ(d.Abits, 8);
}

TEST(PixelFormatTest, DetailsOfAnInvalidFormatFail) {
    SDL_PixelFormatDetails d{};
    d.bits_per_pixel = 77;
    EXPECT_FALSE(PixelFormat(bogusFormat()).getDetails(d));
    EXPECT_STREQ(SDL_GetError(), "Unknown pixel format");
    EXPECT_EQ(d.bits_per_pixel, 77);
}

TEST(PixelFormatTest, MapsAndReadsRGB) {
    PixelFormat argb(SDL_PIXELFORMAT_ARGB8888);
    EXPECT_EQ(argb.mapRGB(0x12, 0x34, 0x56), 0xFF123456u);
    EXPECT_EQ(argb.mapRGBA(0x12, 0x34, 0x56, 0x78), 0x78123456u);
    std::uint8_t r = 0, g = 0, b = 0, a = 0;
    argb.getRGBA(0x78123456, r, g, b, a);
    EXPECT_EQ(r, 0x12u);
    EXPECT_EQ(g, 0x34u);
    EXPECT_EQ(b, 0x56u);
    EXPECT_EQ(a, 0x78u);
    r = g = b = 0;
    argb.getRGB(0x78123456, r, g, b);
    EXPECT_EQ(r, 0x12u);
    EXPECT_EQ(g, 0x34u);
    EXPECT_EQ(b, 0x56u);

    PixelFormat rgb565(SDL_PIXELFORMAT_RGB565);
    EXPECT_EQ(rgb565.mapRGB(255, 0, 0), 0xF800u);
    rgb565.getRGB(0xF800, r, g, b);
    EXPECT_EQ(r, 255u);
    EXPECT_EQ(g, 0u);
    EXPECT_EQ(b, 0u);
}

TEST(PixelFormatTest, MapsThroughAPalette) {
    SDL_Color colors[2] = {{0, 0, 0, 255}, {255, 0, 0, 255}};
    Sdlx::Palette palette(colors, 2);
    ASSERT_NE(palette.get(), nullptr);
    PixelFormat index8(SDL_PIXELFORMAT_INDEX8);
    EXPECT_EQ(index8.mapRGB(255, 0, 0, palette), 1u);
    EXPECT_EQ(index8.mapRGBA(0, 0, 0, 255, palette), 0u);
    std::uint8_t r = 9, g = 9, b = 9, a = 9;
    index8.getRGB(1, r, g, b, palette);
    EXPECT_EQ(r, 255u);
    EXPECT_EQ(g, 0u);
    EXPECT_EQ(b, 0u);
    r = g = b = a = 9;
    index8.getRGBA(5, r, g, b, a, palette);
    EXPECT_EQ(r, 0u);
    EXPECT_EQ(g, 0u);
    EXPECT_EQ(b, 0u);
    EXPECT_EQ(a, 0u);
}

TEST(PixelFormatTest, IndexedFormatsNeedAPalette) {
    EXPECT_EQ(PixelFormat(SDL_PIXELFORMAT_INDEX8).mapRGB(1, 2, 3), 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'palette' is invalid");
}

TEST(PixelFormatTest, MappingAnInvalidFormatFails) {
    PixelFormat bogus(bogusFormat());
    EXPECT_EQ(bogus.mapRGB(1, 2, 3), 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'format' is invalid");
    std::uint8_t r = 9, g = 9, b = 9, a = 9;
    bogus.getRGBA(0xFFFFFFFF, r, g, b, a);
    EXPECT_EQ(r, 0u);
    EXPECT_EQ(g, 0u);
    EXPECT_EQ(b, 0u);
    EXPECT_EQ(a, 0u);
}

TEST(PixelFormatLifetime, WorksAfterQuit) {
    PixelFormat argb(SDL_PIXELFORMAT_ARGB8888);
    SDL_PixelFormatDetails before{};
    SDL_PixelFormatDetails after{};
    EXPECT_TRUE(argb.getDetails(before));
    SDL_Quit();
    EXPECT_TRUE(argb.getDetails(after));
    EXPECT_EQ(std::memcmp(&before, &after, sizeof before), 0);
    EXPECT_EQ(argb.mapRGB(0x12, 0x34, 0x56), 0xFF123456u);
}
