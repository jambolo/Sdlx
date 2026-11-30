#include "Palette.h"

#include <cassert>
#include <utility>

namespace Sdlx
{

//! @details Wraps SDL_CreatePalette and SDL_SetPaletteColors. On failure, the Palette owns nothing; call SDL_GetError
//! for the reason.
//! @param	colors	The colors.
//! @param	count	The number of colors. It must be at least 1.
Palette::Palette(SDL_Color const *colors, int count) : palette_(SDL_CreatePalette(count))
{
    if (palette_ != nullptr && !setColors(colors, 0, count))
    {
        reset();
    }
}

//! @details The Palettes share the other Palette's SDL_Palette: a change to its colors made through one is seen
//! through both.
//! @param	other	The Palette to share.
//! @return This Palette.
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

//! @details This Palette releases its old palette and takes the other Palette's reference.
//! @param	other	The Palette to move from; it owns nothing afterward.
//! @return This Palette.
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

//! @details The caller takes over the reference.
//! @return The SDL_Palette, or nullptr if there is none.
//! @note   Ownership is transferred. The caller must call SDL_DestroyPalette on the returned pointer.
SDL_Palette *Palette::release() noexcept
{
    SDL_Palette *palette = palette_;
    palette_ = nullptr;
    return palette;
}

//! @details Wraps SDL_DestroyPalette for the old palette.
//! @param	palette		The SDL_Palette to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyPalette.
void Palette::reset(SDL_Palette *palette /* = nullptr */) noexcept
{
    if (palette != palette_)
    {
        SDL_Palette *old = palette_;
        palette_ = palette;
        SDL_DestroyPalette(old);
    }
}

//! @param	other	The Palette to exchange with.
void Palette::swap(Palette &other) noexcept
{
    std::swap(palette_, other.palette_);
}

//! @warning    The behavior is undefined if no SDL_Palette is owned. Change the colors with setColors, not through
//!             this, so that the surfaces and textures that use the palette see the change.
//! @return The owned SDL_Palette.
SDL_Palette *Palette::operator->() const noexcept
{
    assert(get() != nullptr);
    return get();
}

//! @param	index	The index of the color.
//! @param	color	Receives the color.
//! @return False if no palette is owned or the index is out of range; call SDL_GetError for the reason.
bool Palette::getColor(int index, SDL_Color &color) const
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("palette");
    }
    if (index < 0 || index >= get()->ncolors)
    {
        return SDL_InvalidParamError("index");
    }
    color = get()->colors[index];
    return true;
}

//! @details Wraps SDL_SetPaletteColors. Nothing is changed if no palette is owned, colors is nullptr, or first or
//! count is negative or first is past the end. If the range runs past the end, the colors that fit are set, and false
//! is returned.
//! @param	colors	The new colors.
//! @param	first	The index of the first color to set.
//! @param	count	The number of colors to set.
//! @return False on failure; call SDL_GetError for the reason.
// SDL_SetPaletteColors checks only for a missing palette (without setting an error) and for a range that runs past
// the end. A negative first or count, a first past the end, or missing colors would make it copy out of bounds.
bool Palette::setColors(SDL_Color const *colors, int first, int count)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("palette");
    }
    if (colors == nullptr)
    {
        return SDL_InvalidParamError("colors");
    }
    if (first < 0 || first > get()->ncolors)
    {
        return SDL_InvalidParamError("first");
    }
    if (count < 0)
    {
        return SDL_InvalidParamError("count");
    }
    if (!SDL_SetPaletteColors(get(), colors, first, count))
    {
        return SDL_SetError("The range of colors runs past the end of the palette");
    }
    return true;
}

//! @details Wraps SDL_CreatePalette and SDL_SetPaletteColors.
//! @return The copy, or a Palette that owns nothing on failure (for example, when this Palette owns nothing); call
//!         SDL_GetError for the reason.
Palette Palette::clone() const
{
    if (get() == nullptr)
    {
        SDL_InvalidParamError("palette");
        return Palette();
    }
    return Palette(get()->colors, get()->ncolors);
}

} // namespace Sdlx
