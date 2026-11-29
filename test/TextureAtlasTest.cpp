#include <Sdlx/Renderer.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/TextureAtlas.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <limits>
#include <string>

namespace
{
using Sdlx::TextureAtlas;

class TextureAtlasTest : public ::testing::Test
{
  protected:
    Sdlx::Surface target{64, 64, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Surface pixels{32, 32, SDL_PIXELFORMAT_RGBA32};
    Sdlx::Renderer renderer{target};
    Sdlx::Texture texture{renderer, pixels};
};

TEST_F(TextureAtlasTest, AddRegionAndLookup)
{
    TextureAtlas atlas(texture);
    std::size_t const a = atlas.addRegion("a", SDL_FRect{1.0f, 2.0f, 3.0f, 4.0f}, SDL_FPoint{5.0f, 6.0f});
    std::size_t const b = atlas.addRegion("b", SDL_FRect{0.0f, 0.0f, 8.0f, 8.0f});
    EXPECT_EQ(a, std::size_t{0});
    EXPECT_EQ(b, std::size_t{1});
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{2});
    EXPECT_EQ(atlas.indexOf("b"), std::size_t{1});
    TextureAtlas::Region const *r = atlas.getRegion("a");
    ASSERT_NE(r, nullptr);
    EXPECT_EQ(r->name, "a");
    EXPECT_EQ(r->rect.x, 1.0f);
    EXPECT_EQ(r->rect.y, 2.0f);
    EXPECT_EQ(r->rect.w, 3.0f);
    EXPECT_EQ(r->rect.h, 4.0f);
    EXPECT_EQ(r->origin.x, 5.0f);
    EXPECT_EQ(r->origin.y, 6.0f);
    TextureAtlas::Region const *byIndex = atlas.getRegion(std::size_t{1});
    ASSERT_NE(byIndex, nullptr);
    EXPECT_EQ(byIndex->name, "b");
    EXPECT_EQ(byIndex->origin.x, 0.0f);
    EXPECT_EQ(byIndex->origin.y, 0.0f);
}

TEST_F(TextureAtlasTest, Misses)
{
    TextureAtlas atlas(texture);
    atlas.addRegion("a", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f});
    EXPECT_EQ(atlas.getRegion("zzz"), nullptr);
    EXPECT_EQ(atlas.indexOf("zzz"), TextureAtlas::NPOS);
    EXPECT_EQ(atlas.getRegion(std::size_t{1}), nullptr);
    EXPECT_EQ(atlas.getRegion(std::size_t{100}), nullptr);
}

TEST_F(TextureAtlasTest, DuplicateNameRejected)
{
    TextureAtlas atlas(texture);
    ASSERT_NE(atlas.addRegion("x", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f}), TextureAtlas::NPOS);
    EXPECT_EQ(atlas.addRegion("x", SDL_FRect{0.0f, 0.0f, 2.0f, 2.0f}), TextureAtlas::NPOS);
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{1});
    EXPECT_STREQ(SDL_GetError(), "Duplicate region name 'x'");
}

TEST_F(TextureAtlasTest, InvalidSizeRejected)
{
    TextureAtlas atlas(texture);
    float const nan = std::numeric_limits<float>::quiet_NaN();
    float const inf = std::numeric_limits<float>::infinity();
    SDL_FRect const bad[] = {{0.0f, 0.0f, 0.0f, 1.0f},
                             {0.0f, 0.0f, 1.0f, -1.0f},
                             {0.0f, 0.0f, nan, 1.0f},
                             {0.0f, 0.0f, 1.0f, nan},
                             {0.0f, 0.0f, inf, 1.0f},
                             {0.0f, 0.0f, 1.0f, inf}};
    for (SDL_FRect const &rect : bad)
    {
        SDL_ClearError();
        EXPECT_EQ(atlas.addRegion("n", rect), TextureAtlas::NPOS);
        EXPECT_STREQ(SDL_GetError(), "Invalid region size");
    }
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{0});
}

TEST_F(TextureAtlasTest, EmptyNames)
{
    TextureAtlas atlas(texture);
    EXPECT_EQ(atlas.addRegion("", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f}), std::size_t{0});
    EXPECT_EQ(atlas.addRegion("", SDL_FRect{1.0f, 0.0f, 1.0f, 1.0f}), std::size_t{1});
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{2});
    EXPECT_EQ(atlas.getRegion(""), nullptr);
    EXPECT_EQ(atlas.indexOf(""), TextureAtlas::NPOS);
}

TEST_F(TextureAtlasTest, GridLayout)
{
    TextureAtlas atlas(texture);
    ASSERT_EQ(atlas.addRegion("first", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f}), std::size_t{0});
    TextureAtlas::Grid grid{3, 2, 8.0f, 6.0f, 1.0f, 2.0f, 3.0f, 4.0f, SDL_FPoint{4.0f, 5.0f}};
    EXPECT_EQ(atlas.addGrid("walk", grid), std::size_t{1});
    ASSERT_EQ(atlas.getRegionCount(), std::size_t{7});
    for (int row = 0; row < 2; ++row)
    {
        for (int col = 0; col < 3; ++col)
        {
            std::size_t const i = static_cast<std::size_t>(row * 3 + col);
            TextureAtlas::Region const *r = atlas.getRegion(i + 1);
            ASSERT_NE(r, nullptr);
            EXPECT_EQ(r->name, "walk" + std::to_string(i));
            EXPECT_EQ(r->rect.x, 1.0f + static_cast<float>(col) * 11.0f);
            EXPECT_EQ(r->rect.y, 2.0f + static_cast<float>(row) * 10.0f);
            EXPECT_EQ(r->rect.w, 8.0f);
            EXPECT_EQ(r->rect.h, 6.0f);
            EXPECT_EQ(r->origin.x, 4.0f);
            EXPECT_EQ(r->origin.y, 5.0f);
            EXPECT_EQ(atlas.indexOf(r->name), i + 1);
        }
    }
}

TEST_F(TextureAtlasTest, GridEmptyPrefix)
{
    TextureAtlas atlas(texture);
    EXPECT_EQ(atlas.addGrid("", TextureAtlas::Grid{2, 1, 4.0f, 4.0f}), std::size_t{0});
    EXPECT_EQ(atlas.indexOf("0"), std::size_t{0});
    EXPECT_EQ(atlas.indexOf("1"), std::size_t{1});
}

TEST_F(TextureAtlasTest, GridAggregateInit)
{
    TextureAtlas::Grid grid{4, 1, 32.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, SDL_FPoint{16.0f, 32.0f}};
    EXPECT_EQ(grid.columns, 4);
    EXPECT_EQ(grid.origin.y, 32.0f);
}

TEST_F(TextureAtlasTest, GridNameCollisionIsAllOrNothing)
{
    TextureAtlas atlas(texture);
    ASSERT_NE(atlas.addRegion("w2", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f}), TextureAtlas::NPOS);
    EXPECT_EQ(atlas.addGrid("w", TextureAtlas::Grid{3, 1, 4.0f, 4.0f}), TextureAtlas::NPOS);
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{1});
    EXPECT_STREQ(SDL_GetError(), "Duplicate region name 'w2'");
    EXPECT_EQ(atlas.indexOf("w0"), TextureAtlas::NPOS);
}

TEST_F(TextureAtlasTest, GridInvalidInputs)
{
    TextureAtlas atlas(texture);
    float const nan = std::numeric_limits<float>::quiet_NaN();
    TextureAtlas::Grid const bad[] = {
        TextureAtlas::Grid{0, 1, 4.0f, 4.0f},
        TextureAtlas::Grid{1, 0, 4.0f, 4.0f},
        TextureAtlas::Grid{1, 1, 0.0f, 4.0f},
        TextureAtlas::Grid{1, 1, 4.0f, 0.0f},
        TextureAtlas::Grid{1, 1, nan, 4.0f},
        TextureAtlas::Grid{1, 1, 4.0f, nan},
        TextureAtlas::Grid{1, 1, 4.0f, 4.0f, 0.0f, 0.0f, -1.0f, 0.0f},
        TextureAtlas::Grid{1, 1, 4.0f, 4.0f, 0.0f, 0.0f, 0.0f, -1.0f},
    };
    for (TextureAtlas::Grid const &grid : bad)
    {
        SDL_ClearError();
        EXPECT_EQ(atlas.addGrid("g", grid), TextureAtlas::NPOS);
        EXPECT_STREQ(SDL_GetError(), "Invalid grid");
    }
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{0});
}

TEST_F(TextureAtlasTest, DefaultAtlas)
{
    TextureAtlas atlas;
    EXPECT_FALSE(static_cast<bool>(atlas));
    EXPECT_EQ(atlas.getRegionCount(), std::size_t{0});
    TextureAtlas live(texture);
    EXPECT_TRUE(static_cast<bool>(live));
}

TEST_F(TextureAtlasTest, CopySharesTexture)
{
    TextureAtlas atlas(texture);
    atlas.addRegion("a", SDL_FRect{0.0f, 0.0f, 1.0f, 1.0f});
    int const before = texture.get()->refcount;
    TextureAtlas copy(atlas);
    EXPECT_EQ(texture.get()->refcount, before + 1);
    EXPECT_EQ(copy.getTexture().get(), atlas.getTexture().get());
    EXPECT_EQ(copy.getRegionCount(), std::size_t{1});
    EXPECT_EQ(copy.indexOf("a"), std::size_t{0});
}

TEST_F(TextureAtlasTest, KeepsTextureAlive)
{
    TextureAtlas atlas(texture);
    texture.reset();
    EXPECT_TRUE(static_cast<bool>(atlas));
    EXPECT_EQ(atlas.getTexture().get()->refcount, 1);
}

} // namespace
