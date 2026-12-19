#include <Sdlx/Renderer.h>
#include <Sdlx/Sprite.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/TextureAtlas.h>

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

namespace {
using Sdlx::Sprite;
using Sdlx::TextureAtlas;

// Atlas texture, 16x8: cell A = (0,0,8,8) with quadrants red (top-left), green (top-right), blue (bottom-left) and
// white (bottom-right), each 4x4; cell B = (8,0,8,8) solid yellow.
class SpriteTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fill(0, 0, 4, 4, 255, 0, 0);
        fill(4, 0, 4, 4, 0, 255, 0);
        fill(0, 4, 4, 4, 0, 0, 255);
        fill(4, 4, 4, 4, 255, 255, 255);
        fill(8, 0, 8, 8, 255, 255, 0);
        texture = Sdlx::Texture(renderer, pixels);
        texture.setScaleMode(Sdlx::ScaleMode::NEAREST);
        texture.setBlendMode(Sdlx::BlendMode::BLEND);
        atlas = TextureAtlas(texture);
        atlas.addRegion("a", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f});
        atlas.addRegion("b", SDL_FRect{8.0f, 0.0f, 8.0f, 8.0f});
        atlas.addRegion("pivoted", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f}, SDL_FPoint{4.0f, 4.0f});
        clearTarget(renderer);
    }

    void fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b) {
        SDL_Rect const rect{x, y, w, h};
        pixels.fillRect(&rect, pixels.mapRGBA(r, g, b, 255));
    }

    static void clearTarget(Sdlx::Renderer &r) {
        r.setDrawColor(0, 0, 0, 255);
        r.clear();
    }

    void expectPixel(Sdlx::Surface const &surface, int x, int y, int r, int g, int b, int tolerance = 0) const {
        std::uint8_t pr = 0;
        std::uint8_t pg = 0;
        std::uint8_t pb = 0;
        std::uint8_t pa = 0;
        ASSERT_TRUE(surface.readPixel(x, y, pr, pg, pb, pa));
        EXPECT_NEAR(pr, r, tolerance) << "red at " << x << "," << y;
        EXPECT_NEAR(pg, g, tolerance) << "green at " << x << "," << y;
        EXPECT_NEAR(pb, b, tolerance) << "blue at " << x << "," << y;
    }

    void expectPixel(int x, int y, int r, int g, int b, int tolerance = 0) const {
        expectPixel(target, x, y, r, g, b, tolerance);
    }

    // Draws, flushes, and returns the draw result.
    bool drawAndFlush(Sprite const &sprite) {
        bool const result = sprite.draw(renderer);
        EXPECT_TRUE(renderer.flush());
        return result;
    }

    Sdlx::Surface target{32, 32, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Surface pixels{16, 8, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Renderer renderer{target};
    Sdlx::Texture texture;
    TextureAtlas atlas;
};

TEST_F(SpriteTest, DrawsRegionAtPositionMinusPivot) {
    Sprite sprite(atlas, "pivoted");
    sprite.setPosition(10.0f, 10.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    // Origin {4,4}: the destination starts at (6,6).
    expectPixel(7, 7, 255, 0, 0);
    expectPixel(11, 7, 0, 255, 0);
    expectPixel(7, 11, 0, 0, 255);
    expectPixel(11, 11, 255, 255, 255);
    expectPixel(4, 4, 0, 0, 0);
    expectPixel(15, 15, 0, 0, 0);
}

TEST_F(SpriteTest, DrawsSecondRegion) {
    Sprite sprite(atlas, std::size_t{1});
    sprite.setPosition(10.0f, 10.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(12, 12, 255, 255, 0);
    expectPixel(17, 17, 255, 255, 0);
    expectPixel(8, 8, 0, 0, 0);
}

TEST_F(SpriteTest, DrawsWholeTexture) {
    Sprite sprite(texture);
    sprite.setPosition(4.0f, 4.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    EXPECT_FALSE(sprite.getSourceRect().has_value());
    expectPixel(6, 6, 255, 0, 0);
    expectPixel(10, 10, 255, 255, 255);
    expectPixel(15, 8, 255, 255, 0);
    expectPixel(18, 10, 255, 255, 0);
    expectPixel(2, 2, 0, 0, 0);
}

TEST_F(SpriteTest, SetOriginOverridesRegionOrigin) {
    Sprite sprite(atlas, "pivoted");
    EXPECT_EQ(sprite.getOrigin().x, 4.0f);
    EXPECT_EQ(sprite.getOrigin().y, 4.0f);
    sprite.setOrigin(0.0f, 0.0f);
    sprite.setPosition(10.0f, 10.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(11, 11, 255, 0, 0);
    expectPixel(7, 7, 0, 0, 0);
}

TEST_F(SpriteTest, Scale) {
    Sprite sprite(atlas, "a");
    ASSERT_TRUE(sprite.setScale(2.0f, 2.0f));
    sprite.setPosition(2.0f, 2.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(5, 5, 255, 0, 0);
    expectPixel(13, 5, 0, 255, 0);
    expectPixel(5, 13, 0, 0, 255);
    expectPixel(13, 13, 255, 255, 255);
    expectPixel(20, 20, 0, 0, 0);
}

TEST_F(SpriteTest, ScaleScalesThePivot) {
    Sprite sprite(atlas, "pivoted");
    ASSERT_TRUE(sprite.setScale(2.0f, 2.0f));
    sprite.setPosition(16.0f, 16.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    // Pivot {4,4} * 2 = {8,8}: the destination is (8,8,16,16).
    expectPixel(10, 10, 255, 0, 0);
    expectPixel(21, 10, 0, 255, 0);
    expectPixel(10, 21, 0, 0, 255);
    expectPixel(21, 21, 255, 255, 255);
}

TEST_F(SpriteTest, Rotation90AboutPivot) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(16.0f, 16.0f);
    sprite.setRotation(90.0);
    ASSERT_TRUE(drawAndFlush(sprite));
    // Clockwise about the top-left pivot: the image lands left of and below the position.
    expectPixel(13, 18, 255, 0, 0);
    expectPixel(13, 21, 0, 255, 0);
    expectPixel(10, 18, 0, 0, 255);
    expectPixel(10, 21, 255, 255, 255);
}

TEST_F(SpriteTest, Rotation180AboutPivot) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(16.0f, 16.0f);
    sprite.setRotation(180.0);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(14, 14, 255, 0, 0);
    expectPixel(10, 14, 0, 255, 0);
    expectPixel(14, 10, 0, 0, 255);
    expectPixel(10, 10, 255, 255, 255);
}

TEST_F(SpriteTest, FlipHorizontal) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setFlip(Sdlx::FlipMode::HORIZONTAL);
    ASSERT_TRUE(drawAndFlush(sprite));
    // The pivot is the left edge of the source, which is now the right edge of the image, at the position.
    expectPixel(8, 12, 255, 0, 0);
    expectPixel(4, 12, 0, 255, 0);
    expectPixel(8, 16, 0, 0, 255);
    expectPixel(4, 16, 255, 255, 255);
    expectPixel(12, 12, 0, 0, 0);
}

TEST_F(SpriteTest, FlipVertical) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setFlip(Sdlx::FlipMode::VERTICAL);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(12, 8, 255, 0, 0);
    expectPixel(16, 8, 0, 255, 0);
    expectPixel(12, 4, 0, 0, 255);
    expectPixel(16, 4, 255, 255, 255);
    expectPixel(12, 12, 0, 0, 0);
}

TEST_F(SpriteTest, FlipBoth) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setFlip(Sdlx::FlipMode::HORIZONTAL_AND_VERTICAL);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(8, 8, 255, 0, 0);
    expectPixel(4, 8, 0, 255, 0);
    expectPixel(8, 4, 0, 0, 255);
    expectPixel(4, 4, 255, 255, 255);
    expectPixel(12, 12, 0, 0, 0);
}

TEST_F(SpriteTest, ColorMod) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setColorMod(1.0f, 0.0f, 0.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(12, 12, 255, 0, 0, 2);
    expectPixel(16, 12, 0, 0, 0, 2);
    expectPixel(16, 16, 255, 0, 0, 2);
}

TEST_F(SpriteTest, AlphaMod) {
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setAlphaMod(0.5f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(16, 16, 128, 128, 128, 2);
    expectPixel(12, 12, 128, 0, 0, 2);
}

TEST_F(SpriteTest, TextureModUnchangedAfterDraw) {
    ASSERT_TRUE(texture.setColorModFloat(0.5f, 0.25f, 1.0f));
    ASSERT_TRUE(texture.setAlphaModFloat(0.75f));
    Sprite sprite(atlas, "a");
    sprite.setColorMod(1.0f, 0.0f, 0.0f);
    sprite.setAlphaMod(0.3f);
    ASSERT_TRUE(drawAndFlush(sprite));
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 0.0f;
    ASSERT_TRUE(texture.getColorModFloat(r, g, b));
    ASSERT_TRUE(texture.getAlphaModFloat(a));
    EXPECT_NEAR(r, 0.5f, 1e-3f);
    EXPECT_NEAR(g, 0.25f, 1e-3f);
    EXPECT_NEAR(b, 1.0f, 1e-3f);
    EXPECT_NEAR(a, 0.75f, 1e-3f);
}

TEST_F(SpriteTest, InvalidRegionIndexGivesEmptySprite) {
    SDL_ClearError();
    Sprite sprite(atlas, std::size_t{99});
    EXPECT_FALSE(sprite.getTexture());
    EXPECT_STREQ(SDL_GetError(), "Invalid atlas region");
}

TEST_F(SpriteTest, UnknownRegionNameGivesEmptySprite) {
    SDL_ClearError();
    Sprite sprite(atlas, "nope");
    EXPECT_FALSE(sprite.getTexture());
    EXPECT_STREQ(SDL_GetError(), "Unknown atlas region 'nope'");
}

TEST_F(SpriteTest, SetRegionFailureLeavesSpriteUnchanged) {
    Sprite sprite(atlas, "b");
    sprite.setOrigin(3.0f, 2.0f);
    SDL_ClearError();
    EXPECT_FALSE(sprite.setRegion(atlas, std::size_t{99}));
    EXPECT_STREQ(SDL_GetError(), "Invalid atlas region");
    SDL_ClearError();
    EXPECT_FALSE(sprite.setRegion(atlas, "missing"));
    EXPECT_STREQ(SDL_GetError(), "Unknown atlas region 'missing'");
    EXPECT_EQ(sprite.getTexture().get(), texture.get());
    ASSERT_TRUE(sprite.getSourceRect().has_value());
    EXPECT_EQ(sprite.getSourceRect()->x, 8.0f);
    EXPECT_EQ(sprite.getOrigin().x, 3.0f);
    EXPECT_EQ(sprite.getOrigin().y, 2.0f);
}

TEST_F(SpriteTest, SetScaleRejectsInvalidValues) {
    Sprite sprite;
    ASSERT_TRUE(sprite.setScale(2.0f, 3.0f));
    float const nan = std::numeric_limits<float>::quiet_NaN();
    float const inf = std::numeric_limits<float>::infinity();
    EXPECT_FALSE(sprite.setScale(0.0f, 1.0f));
    EXPECT_FALSE(sprite.setScale(1.0f, 0.0f));
    EXPECT_FALSE(sprite.setScale(-1.0f, 1.0f));
    EXPECT_FALSE(sprite.setScale(1.0f, -1.0f));
    EXPECT_FALSE(sprite.setScale(nan, 1.0f));
    EXPECT_FALSE(sprite.setScale(1.0f, nan));
    EXPECT_FALSE(sprite.setScale(inf, 1.0f));
    EXPECT_FALSE(sprite.setScale(1.0f, inf));
    EXPECT_EQ(sprite.getScale().x, 2.0f);
    EXPECT_EQ(sprite.getScale().y, 3.0f);
}

TEST_F(SpriteTest, DrawWithAnotherRendererFails) {
    Sdlx::Surface otherTarget(32, 32, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer other(otherTarget);
    clearTarget(other);
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(other));
    EXPECT_STREQ(SDL_GetError(), "Texture was not created with this renderer");
    EXPECT_TRUE(other.flush());
    expectPixel(otherTarget, 12, 12, 0, 0, 0);
}

TEST_F(SpriteTest, DefaultSpriteDrawFails) {
    Sprite sprite;
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(renderer));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'texture' is invalid");
}

TEST_F(SpriteTest, EmptyRendererDrawFails) {
    Sprite sprite(atlas, "a");
    Sdlx::Renderer none;
    SDL_ClearError();
    EXPECT_FALSE(sprite.draw(none));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
}

TEST_F(SpriteTest, GettersReturnWhatSettersStored) {
    Sprite sprite;
    sprite.setPosition(1.5f, 2.5f);
    sprite.setOrigin(3.5f, 4.5f);
    EXPECT_TRUE(sprite.setScale(2.0f, 4.0f));
    sprite.setRotation(33.0);
    sprite.setFlip(Sdlx::FlipMode::VERTICAL);
    sprite.setColorMod(0.1f, 0.2f, 0.3f);
    sprite.setAlphaMod(0.4f);
    EXPECT_EQ(sprite.getPosition().x, 1.5f);
    EXPECT_EQ(sprite.getPosition().y, 2.5f);
    EXPECT_EQ(sprite.getOrigin().x, 3.5f);
    EXPECT_EQ(sprite.getOrigin().y, 4.5f);
    EXPECT_EQ(sprite.getScale().x, 2.0f);
    EXPECT_EQ(sprite.getScale().y, 4.0f);
    EXPECT_EQ(sprite.getRotation(), 33.0);
    EXPECT_EQ(sprite.getFlip(), Sdlx::FlipMode::VERTICAL);
    SDL_FColor const c = sprite.getColorMod();
    EXPECT_EQ(c.r, 0.1f);
    EXPECT_EQ(c.g, 0.2f);
    EXPECT_EQ(c.b, 0.3f);
    EXPECT_EQ(c.a, 0.4f);
}

TEST_F(SpriteTest, Defaults) {
    Sprite sprite;
    EXPECT_FALSE(sprite.getTexture());
    EXPECT_FALSE(sprite.getSourceRect().has_value());
    EXPECT_EQ(sprite.getScale().x, 1.0f);
    EXPECT_EQ(sprite.getScale().y, 1.0f);
    EXPECT_EQ(sprite.getRotation(), 0.0);
    EXPECT_EQ(sprite.getFlip(), Sdlx::FlipMode::NONE);
    SDL_FColor const c = sprite.getColorMod();
    EXPECT_EQ(c.r, 1.0f);
    EXPECT_EQ(c.g, 1.0f);
    EXPECT_EQ(c.b, 1.0f);
    EXPECT_EQ(c.a, 1.0f);
}

TEST_F(SpriteTest, RegionChangeResetsOrigin) {
    Sprite sprite(atlas, "pivoted");
    sprite.setOrigin(1.0f, 1.0f);
    sprite.setPosition(7.0f, 8.0f);
    sprite.setRotation(10.0);
    EXPECT_TRUE(sprite.setRegion(atlas, "a"));
    EXPECT_EQ(sprite.getOrigin().x, 0.0f);
    EXPECT_EQ(sprite.getOrigin().y, 0.0f);
    EXPECT_EQ(sprite.getPosition().x, 7.0f);
    EXPECT_EQ(sprite.getRotation(), 10.0);
    EXPECT_TRUE(sprite.setRegion(atlas, std::size_t{2}));
    EXPECT_EQ(sprite.getOrigin().x, 4.0f);
    sprite.setSource(texture, SDL_FRect{1.0f, 2.0f, 3.0f, 4.0f}, SDL_FPoint{0.5f, 0.25f});
    EXPECT_EQ(sprite.getOrigin().x, 0.5f);
    EXPECT_EQ(sprite.getOrigin().y, 0.25f);
    ASSERT_TRUE(sprite.getSourceRect().has_value());
    EXPECT_EQ(sprite.getSourceRect()->w, 3.0f);
    sprite.setTexture(texture);
    EXPECT_FALSE(sprite.getSourceRect().has_value());
    EXPECT_EQ(sprite.getOrigin().x, 0.0f);
    EXPECT_EQ(sprite.getPosition().y, 8.0f);
}

class SpriteLifetime : public SpriteTest {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(SpriteLifetime, SpriteKeepsTextureAliveAfterAtlasAndCallerTextureAreGone) {
    Sprite sprite;
    {
        Sdlx::Texture local(renderer, pixels);
        local.setScaleMode(Sdlx::ScaleMode::NEAREST);
        TextureAtlas localAtlas(local);
        localAtlas.addRegion("a", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f});
        sprite = Sprite(localAtlas, "a");
    }
    sprite.setPosition(10.0f, 10.0f);
    ASSERT_TRUE(drawAndFlush(sprite));
    expectPixel(12, 12, 255, 0, 0);
    expectPixel(16, 16, 255, 255, 255);
}

TEST_F(SpriteLifetime, CopiesShareTheTexture) {
    int const before = texture->refcount;
    Sprite a(texture);
    EXPECT_EQ(texture->refcount, before + 1);
    Sprite b = a;
    EXPECT_EQ(texture->refcount, before + 2);
    EXPECT_EQ(a.getTexture().get(), b.getTexture().get());
    {
        Sprite c = b;
        EXPECT_EQ(texture->refcount, before + 3);
    }
    EXPECT_EQ(texture->refcount, before + 2);
}

TEST_F(SpriteLifetime, DrawFailsAfterRendererReset) {
    {
        Sprite sprite(atlas, "a");
        renderer.reset();
        EXPECT_FALSE(sprite.draw(renderer));
    }
    atlas = TextureAtlas();
}

TEST_F(SpriteLifetime, DrawFailsAfterQuit) {
    Sprite sprite(atlas, "a");
    SDL_Quit();
    EXPECT_FALSE(sprite.draw(renderer));
    sprite = Sprite();
    atlas = TextureAtlas();
}

class SpriteLifetimeSdlBehavior : public SpriteTest {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(SpriteLifetimeSdlBehavior, ColorModIsCapturedAtQueueTime) {
    ASSERT_TRUE(texture.setColorModFloat(1.0f, 1.0f, 1.0f));
    ASSERT_TRUE(texture.setAlphaModFloat(1.0f));
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setColorMod(1.0f, 0.0f, 0.0f);
    ASSERT_TRUE(sprite.draw(renderer));
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    ASSERT_TRUE(texture.getColorModFloat(r, g, b));
    EXPECT_NEAR(r, 1.0f, 1e-3f);
    EXPECT_NEAR(g, 1.0f, 1e-3f);
    EXPECT_NEAR(b, 1.0f, 1e-3f);
    ASSERT_TRUE(renderer.flush());
    expectPixel(16, 16, 255, 0, 0, 2);
}

TEST_F(SpriteLifetimeSdlBehavior, AlphaModIsCapturedAtQueueTime) {
    ASSERT_TRUE(texture.setColorModFloat(1.0f, 1.0f, 1.0f));
    ASSERT_TRUE(texture.setAlphaModFloat(1.0f));
    Sprite sprite(atlas, "a");
    sprite.setPosition(10.0f, 10.0f);
    sprite.setAlphaMod(0.5f);
    ASSERT_TRUE(sprite.draw(renderer));
    float a = 0.0f;
    ASSERT_TRUE(texture.getAlphaModFloat(a));
    EXPECT_NEAR(a, 1.0f, 1e-3f);
    ASSERT_TRUE(renderer.flush());
    expectPixel(16, 16, 128, 128, 128, 2);
}

} // namespace
