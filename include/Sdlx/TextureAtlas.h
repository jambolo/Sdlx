#pragma once

#include "Texture.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Sdlx
{

//! A texture together with an ordered list of named rectangular regions of it.
//!
//! A TextureAtlas is a copyable value class. It keeps one share of a Texture, so copies of an atlas share the
//! texture, and the texture stays alive as long as any copy does. Regions are not checked against the texture size.
class TextureAtlas
{
  public:
    //! A rectangular part of the texture.
    struct Region
    {
        //! The name of the region: unique among the non-empty names of the atlas. May be empty, and then the region
        //! cannot be found by name.
        std::string name;
        //! The rectangle of the region, in texture pixels.
        SDL_FRect rect;
        //! The pivot, in pixels relative to the top-left corner of the rectangle. It may lie outside the rectangle.
        SDL_FPoint origin;
    };

    //! A regular grid of equally sized cells, used by addGrid.
    //!
    //! It is an aggregate.
    struct Grid
    {
        //! The number of columns.
        int columns = 0;
        //! The number of rows.
        int rows = 0;
        //! The width of a cell, in pixels.
        float cellWidth = 0.0f;
        //! The height of a cell, in pixels.
        float cellHeight = 0.0f;
        //! The left edge of the first cell.
        float offsetX = 0.0f;
        //! The top edge of the first cell.
        float offsetY = 0.0f;
        //! The gap between columns (>= 0).
        float spacingX = 0.0f;
        //! The gap between rows (>= 0).
        float spacingY = 0.0f;
        //! The pivot given to every cell.
        SDL_FPoint origin{0.0f, 0.0f};
    };

    //! The index returned when there is no region.
    static constexpr std::size_t NPOS = static_cast<std::size_t>(-1);

    //! Creates an atlas with no texture and no regions.
    TextureAtlas() = default;

    //! Creates an atlas that keeps a share of a texture.
    explicit TextureAtlas(Texture const &texture);

    //! Returns the texture of the atlas.
    Texture const &getTexture() const noexcept;

    //! Returns true while the texture is non-empty (alive).
    explicit operator bool() const noexcept;

    //! Adds a region.
    std::size_t addRegion(std::string name, SDL_FRect const &rect, SDL_FPoint origin = SDL_FPoint{0.0f, 0.0f});

    //! Adds the cells of a grid as regions, in row-major order.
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
