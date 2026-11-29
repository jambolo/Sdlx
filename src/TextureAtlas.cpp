#include "TextureAtlas.h"

#include <cmath>
#include <utility>

namespace Sdlx
{

TextureAtlas::TextureAtlas(Texture const &texture) : texture_(texture)
{
}

Texture const &TextureAtlas::getTexture() const noexcept
{
    return texture_;
}

TextureAtlas::operator bool() const noexcept
{
    return static_cast<bool>(texture_);
}

std::size_t TextureAtlas::addRegion(std::string name, SDL_FRect const &rect, SDL_FPoint origin)
{
    if (!std::isfinite(rect.w) || !std::isfinite(rect.h) || rect.w <= 0.0f || rect.h <= 0.0f)
    {
        SDL_SetError("Invalid region size");
        return NPOS;
    }
    if (!name.empty() && indices_.find(name) != indices_.end())
    {
        SDL_SetError("Duplicate region name '%s'", name.c_str());
        return NPOS;
    }
    std::size_t const index = regions_.size();
    if (!name.empty())
        indices_.emplace(name, index);
    regions_.push_back(Region{std::move(name), rect, origin});
    return index;
}

std::size_t TextureAtlas::addGrid(std::string const &prefix, Grid const &grid)
{
    if (grid.columns <= 0 || grid.rows <= 0 || !std::isfinite(grid.cellWidth) || !std::isfinite(grid.cellHeight) ||
        grid.cellWidth <= 0.0f || grid.cellHeight <= 0.0f || !(grid.spacingX >= 0.0f) || !(grid.spacingY >= 0.0f))
    {
        SDL_SetError("Invalid grid");
        return NPOS;
    }

    std::size_t const count = static_cast<std::size_t>(grid.columns) * static_cast<std::size_t>(grid.rows);
    for (std::size_t i = 0; i < count; ++i)
    {
        std::string const name = prefix + std::to_string(i);
        if (indices_.find(name) != indices_.end())
        {
            SDL_SetError("Duplicate region name '%s'", name.c_str());
            return NPOS;
        }
    }

    std::size_t const first = regions_.size();
    for (int row = 0; row < grid.rows; ++row)
    {
        for (int col = 0; col < grid.columns; ++col)
        {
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

std::size_t TextureAtlas::getRegionCount() const noexcept
{
    return regions_.size();
}

TextureAtlas::Region const *TextureAtlas::getRegion(std::size_t index) const noexcept
{
    return index < regions_.size() ? &regions_[index] : nullptr;
}

TextureAtlas::Region const *TextureAtlas::getRegion(std::string_view name) const
{
    std::size_t const index = indexOf(name);
    return index == NPOS ? nullptr : &regions_[index];
}

std::size_t TextureAtlas::indexOf(std::string_view name) const
{
    if (name.empty())
        return NPOS;
    auto const it = indices_.find(name);
    return it == indices_.end() ? NPOS : it->second;
}

} // namespace Sdlx
