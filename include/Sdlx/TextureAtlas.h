#pragma once

#include "Texture.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Sdlx {

//! A texture divided into named regions, such as the frames of a sprite sheet.
//!
//! A TextureAtlas pairs a Texture with an ordered list of regions: rectangles of the texture, each with a name and a
//! pivot. Add regions one at a time with addRegion, or as the cells of a grid with addGrid, and find them by index or
//! by name. A Sprite draws one region of an atlas, and a SpriteAnimation plays a sequence of them. Regions are not
//! checked against the size of the texture.
//!
//! A TextureAtlas is a copyable value. Copies share the texture, and each copy has its own list of regions. The atlas
//! keeps its texture alive, but when the texture's renderer is destroyed, the texture becomes empty and the atlas tests
//! false; its regions remain. A default-constructed atlas has no texture and no regions.
//!
//! addRegion and addGrid report failure with NPOS; call SDL_GetError for the reason.
class TextureAtlas {
  public:
    //! A named rectangle of the texture, with a pivot.
    struct Region {
        //! The name of the region: unique among the non-empty names of the atlas. May be empty, and then the region
        //! cannot be found by name.
        std::string name;
        //! The rectangle of the region, in texture pixels.
        SDL_FRect rect;
        //! The pivot, in pixels relative to the top-left corner of the rectangle. It may lie outside the rectangle.
        SDL_FPoint origin;
    };

    //! The layout of a regular grid of equally sized cells, for addGrid.
    //!
    //! It is an aggregate, so it can be written as a braced list of its fields in order.
    struct Grid {
        //! The number of columns.
        int columns = 0;
        //! The number of rows.
        int rows = 0;
        //! The width of a cell, in pixels.
        float cellWidth = 0.0f;
        //! The height of a cell, in pixels.
        float cellHeight = 0.0f;
        //! The left edge of the first cell, in pixels.
        float offsetX = 0.0f;
        //! The top edge of the first cell, in pixels.
        float offsetY = 0.0f;
        //! The gap between columns, in pixels; not negative.
        float spacingX = 0.0f;
        //! The gap between rows, in pixels; not negative.
        float spacingY = 0.0f;
        //! The pivot given to every cell, in pixels relative to the top-left corner of the cell.
        SDL_FPoint origin{0.0f, 0.0f};
    };

    //! The index that means no region.
    //!
    //! addRegion and addGrid return it on failure, and indexOf when no region has the name.
    static constexpr std::size_t NPOS = static_cast<std::size_t>(-1);

    TextureAtlas() = default;

    //! Creates an atlas of a texture.
    explicit TextureAtlas(Texture const &texture);

    //! Returns the texture.
    Texture const &getTexture() const noexcept;

    //! Tests whether the atlas has a texture.
    explicit operator bool() const noexcept;

    //! Adds a region.
    std::size_t addRegion(std::string name, SDL_FRect const &rect, SDL_FPoint origin = SDL_FPoint{0.0f, 0.0f});

    //! Adds the cells of a grid as regions.
    std::size_t addGrid(std::string const &prefix, Grid const &grid);

    //! Returns the number of regions.
    std::size_t getRegionCount() const noexcept;

    //! Returns a region by index.
    Region const *getRegion(std::size_t index) const noexcept;

    //! Returns a region by name.
    Region const *getRegion(std::string_view name) const;

    //! Returns the index of a region by name.
    std::size_t indexOf(std::string_view name) const;

  private:
    Texture texture_;
    std::vector<Region> regions_;
    std::map<std::string, std::size_t, std::less<>> indices_;
};

} // namespace Sdlx
