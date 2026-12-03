#include "TextureAtlas.h"

#include <cmath>
#include <utility>

namespace Sdlx {

//! @details The atlas shares the texture with the given Texture, and has no regions yet.
//! @param texture The texture
TextureAtlas::TextureAtlas(Texture const &texture) : texture_(texture) {}

//! @details Copies of the atlas share it.
//! @return The texture, which is empty for a default-constructed atlas.
Texture const &TextureAtlas::getTexture() const noexcept { return texture_; }

//! @details It is false for a default-constructed atlas, for an atlas of an empty Texture, and once the renderer of the
//! texture has been destroyed.
//! @return true if the texture is not empty.
TextureAtlas::operator bool() const noexcept { return static_cast<bool>(texture_); }

//! @details The new region goes at the end of the list. It fails, adding nothing, if the width or height is not
//! positive and finite, or if a non-empty name is already in use; call SDL_GetError for the reason.
//! @param name The name of the region; it may be empty, and then the region cannot be found by name
//! @param rect The rectangle of the region, in texture pixels
//! @param origin The pivot, in pixels relative to the top-left corner of the rectangle
//! @return The index of the new region, or NPOS on failure.
std::size_t TextureAtlas::addRegion(std::string name, SDL_FRect const &rect, SDL_FPoint origin) {
    if (!std::isfinite(rect.w) || !std::isfinite(rect.h) || rect.w <= 0.0f || rect.h <= 0.0f) {
        SDL_SetError("Invalid region size");
        return NPOS;
    }
    if (!name.empty() && indices_.find(name) != indices_.end()) {
        SDL_SetError("Duplicate region name '%s'", name.c_str());
        return NPOS;
    }
    std::size_t const index = regions_.size();
    if (!name.empty())
        indices_.emplace(name, index);
    regions_.push_back(Region{std::move(name), rect, origin});
    return index;
}

//! @details The cells are added at the end of the list in row-major order, so they have consecutive indices. Each cell
//! is named with the prefix followed by its index in the grid, from 0 (walk0, walk1, ... for the prefix "walk").
//!
//! Either every cell is added or none is. It fails, adding nothing, if the column or row count is not positive, the
//! cell size is not positive and finite, a spacing is negative or not a number, or a generated name is already in use;
//! call SDL_GetError for the reason.
//! @param prefix The prefix of the generated names
//! @param grid The layout of the grid
//! @return The index of the first added region, or NPOS on failure.
std::size_t TextureAtlas::addGrid(std::string const &prefix, Grid const &grid) {
    if (grid.columns <= 0 || grid.rows <= 0 || !std::isfinite(grid.cellWidth) || !std::isfinite(grid.cellHeight) ||
        grid.cellWidth <= 0.0f || grid.cellHeight <= 0.0f || !(grid.spacingX >= 0.0f) || !(grid.spacingY >= 0.0f)) {
        SDL_SetError("Invalid grid");
        return NPOS;
    }

    std::size_t const count = static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows);
    for (std::size_t i = 0; i < count; ++i) {
        std::string const name = prefix + std::to_string(i);
        if (indices_.find(name) != indices_.end()) {
            SDL_SetError("Duplicate region name '%s'", name.c_str());
            return NPOS;
        }
    }

    std::size_t const first = regions_.size();
    for (int row = 0; row < grid.rows; ++row) {
        for (int col = 0; col < grid.columns; ++col) {
            std::size_t const i =
                static_cast<std::size_t>(row) * static_cast<std::size_t>(grid.columns) + static_cast<std::size_t>(col);
            SDL_FRect const rect{grid.offsetX + static_cast<float>(col) * (grid.cellWidth + grid.spacingX),
                                 grid.offsetY + static_cast<float>(row) * (grid.cellHeight + grid.spacingY),
                                 grid.cellWidth, grid.cellHeight};
            std::string name = prefix + std::to_string(i);
            indices_.emplace(name, regions_.size());
            regions_.push_back(Region{std::move(name), rect, grid.origin});
        }
    }
    return first;
}

//! @details Regions have the indices 0 to the count minus 1.
//! @return The number of regions.
std::size_t TextureAtlas::getRegionCount() const noexcept { return regions_.size(); }

//! @details The pointer is valid until a region is added, or the atlas is assigned to or destroyed.
//! @param index The index of the region
//! @return The region, or nullptr if index is not less than the count.
TextureAtlas::Region const *TextureAtlas::getRegion(std::size_t index) const noexcept {
    return index < regions_.size() ? &regions_[index] : nullptr;
}

//! @details The pointer is valid until a region is added, or the atlas is assigned to or destroyed.
//! @param name The name of the region
//! @return The region, or nullptr if no region has the name, or if name is empty.
TextureAtlas::Region const *TextureAtlas::getRegion(std::string_view name) const {
    std::size_t const index = indexOf(name);
    return index == NPOS ? nullptr : &regions_[index];
}

//! @details It sets no error when the name is not found.
//! @param name The name of the region
//! @return The index, or NPOS if no region has the name, or if name is empty.
std::size_t TextureAtlas::indexOf(std::string_view name) const {
    if (name.empty())
        return NPOS;
    auto const it = indices_.find(name);
    return it == indices_.end() ? NPOS : it->second;
}

} // namespace Sdlx
