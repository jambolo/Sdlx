#include "Palette.h"

#include <cassert>
#include <utility>

namespace Sdlx
{

Palette::Palette(SDL_Color const *colors, int count) : palette_(SDL_CreatePalette(count))
{
    if (palette_ != nullptr && !setColors(colors, 0, count))
    {
        reset();
    }
}

// If both Palettes already share the SDL_Palette, each already holds a reference, so nothing changes.
Palette &Palette::operator=(Palette const &other) noexcept
{
    if (other.palette_ != palette_)
    {
        if (other.palette_ != nullptr)
        {
            ++other.palette_->refcount;
        }
        SDL_Palette *old = palette_;
        palette_ = other.palette_;
        SDL_DestroyPalette(old);
    }
    return *this;
}

// This doesn't use reset, because reset does nothing when given the palette it already holds. If both Palettes
// share the SDL_Palette, the other Palette's reference must still be released.
Palette &Palette::operator=(Palette &&other) noexcept
{
    if (this != &other)
    {
        SDL_Palette *old = palette_;
        palette_ = other.release();
        SDL_DestroyPalette(old);
    }
    return *this;
}

SDL_Palette *Palette::release() noexcept
{
    SDL_Palette *palette = palette_;
    palette_ = nullptr;
    return palette;
}

void Palette::reset(SDL_Palette *palette /* = nullptr */) noexcept
{
    if (palette != palette_)
    {
        SDL_Palette *old = palette_;
        palette_ = palette;
        SDL_DestroyPalette(old);
    }
}

void Palette::swap(Palette &other) noexcept
{
    std::swap(palette_, other.palette_);
}

SDL_Palette *Palette::operator->() const noexcept
{
    assert(palette_ != nullptr);
    return palette_;
}

bool Palette::getColor(int index, SDL_Color &color) const
{
    if (palette_ == nullptr)
    {
        return SDL_InvalidParamError("palette");
    }
    if (index < 0 || index >= palette_->ncolors)
    {
        return SDL_InvalidParamError("index");
    }
    color = palette_->colors[index];
    return true;
}

// SDL_SetPaletteColors checks only for a missing palette (without setting an error) and for a range that runs past
// the end. A negative first or count, a first past the end, or missing colors would make it copy out of bounds.
bool Palette::setColors(SDL_Color const *colors, int first, int count)
{
    if (palette_ == nullptr)
    {
        return SDL_InvalidParamError("palette");
    }
    if (colors == nullptr)
    {
        return SDL_InvalidParamError("colors");
    }
    if (first < 0 || first > palette_->ncolors)
    {
        return SDL_InvalidParamError("first");
    }
    if (count < 0)
    {
        return SDL_InvalidParamError("count");
    }
    if (!SDL_SetPaletteColors(palette_, colors, first, count))
    {
        return SDL_SetError("The range of colors runs past the end of the palette");
    }
    return true;
}

Palette Palette::clone() const
{
    if (palette_ == nullptr)
    {
        SDL_InvalidParamError("palette");
        return Palette();
    }
    return Palette(palette_->colors, palette_->ncolors);
}

} // namespace Sdlx
