#include "Palette.h"

#include <cassert>
#include <utility>

namespace Sdlx {

//! @details The colors are copied, so the array can be reused afterward.
//!
//! On failure, the Palette is empty; call SDL_GetError for the reason.
//!
//! @param colors The colors, an array of count colors
//! @param count The number of colors. It must be at least 1.
Palette::Palette(SDL_Color const *colors, int count) : palette_(SDL_CreatePalette(count)) {
    if (palette_ != nullptr && !setColors(colors, 0, count)) {
        reset();
    }
}

//! @details Afterward this Palette shares the palette of other: a change to its colors made through one is seen through
//! both. The palette it had before is destroyed if nothing else uses it.
//!
//! @param other The Palette to copy
//! @return This Palette.
// If both Palettes already share the palette, each already holds a reference, so nothing changes.
Palette &Palette::operator=(Palette const &other) noexcept {
    if (other.palette_ != palette_) {
        if (other.palette_ != nullptr) {
            ++other.palette_->refcount;
        }
        SDL_Palette *old = palette_;
        palette_ = other.palette_;
        SDL_DestroyPalette(old);
    }
    return *this;
}

//! @details This Palette takes over the palette of other, and other is left empty. The palette it had before is
//! destroyed if nothing else uses it.
//!
//! @param other The Palette to move from
//! @return This Palette.
// This doesn't use reset, because reset does nothing when given the palette it already holds. If both Palettes share
// the palette, the other Palette's reference must still be released.
Palette &Palette::operator=(Palette &&other) noexcept {
    if (this != &other) {
        SDL_Palette *old = palette_;
        palette_ = other.release();
        SDL_DestroyPalette(old);
    }
    return *this;
}

//! @details Afterward the Palette is empty, and the caller is responsible for the palette. Other Palettes that share
//! the palette are unaffected.
//!
//! @return The palette, or nullptr if the Palette is empty.
//! @note   The caller must call SDL_DestroyPalette on the returned pointer.
SDL_Palette *Palette::release() noexcept {
    SDL_Palette *palette = palette_;
    palette_ = nullptr;
    return palette;
}

//! @details The Palette gives up its palette, which is destroyed if nothing else uses it, and takes ownership of the
//! new one. Nothing changes if the Palette already holds the new palette. With nullptr, which is the default, the
//! Palette becomes empty.
//!
//! @param palette The palette to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyPalette on the palette afterward.
void Palette::reset(SDL_Palette *palette /* = nullptr */) noexcept {
    if (palette != palette_) {
        SDL_Palette *old = palette_;
        palette_ = palette;
        SDL_DestroyPalette(old);
    }
}

//! @details No palette is destroyed.
//!
//! @param other The Palette to exchange with
void Palette::swap(Palette &other) noexcept { std::swap(palette_, other.palette_); }

//! @details The members are ncolors and colors. Read the colors through it, but change them with setColor or
//! setColors, so that the surfaces and textures that use the palette see the change.
//!
//! @return The palette.
//! @warning    The behavior is undefined if the Palette is empty.
SDL_Palette *Palette::operator->() const noexcept {
    assert(get() != nullptr);
    return get();
}

//! @details On failure, color is unchanged.
//!
//! @param index The index of the color, from 0 to size() - 1
//! @param color Receives the color
//! @return true on success, false if the Palette is empty or the index is out of range; call SDL_GetError for the
//!         reason.
bool Palette::getColor(int index, SDL_Color &color) const {
    if (get() == nullptr) {
        return SDL_InvalidParamError("palette");
    }
    if (index < 0 || index >= get()->ncolors) {
        return SDL_InvalidParamError("index");
    }
    color = get()->colors[index];
    return true;
}

//! @details The change is seen by every surface and texture that uses the palette.
//!
//! Nothing is changed if the Palette is empty, colors is nullptr, first or count is negative, or first is past the
//! end. If the range runs past the end, the colors that fit are set, and false is returned.
//!
//! @param colors The new colors, an array of count colors
//! @param first The index of the first color to set
//! @param count The number of colors to set
//! @return true on success, false on failure; call SDL_GetError for the reason.
// SDL_SetPaletteColors checks only for a missing palette (without setting an error) and for a range that runs past
// the end. A negative first or count, a first past the end, or missing colors would make it copy out of bounds.
bool Palette::setColors(SDL_Color const *colors, int first, int count) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("palette");
    }
    if (colors == nullptr) {
        return SDL_InvalidParamError("colors");
    }
    if (first < 0 || first > get()->ncolors) {
        return SDL_InvalidParamError("first");
    }
    if (count < 0) {
        return SDL_InvalidParamError("count");
    }
    if (!SDL_SetPaletteColors(get(), colors, first, count)) {
        return SDL_SetError("The range of colors runs past the end of the palette");
    }
    return true;
}

//! @details The copy has the same colors as this palette, and a change to one doesn't affect the other.
//!
//! @return The copy, or an empty Palette on failure, for example when this Palette is empty; call SDL_GetError for
//!         the reason.
Palette Palette::clone() const {
    if (get() == nullptr) {
        SDL_InvalidParamError("palette");
        return Palette();
    }
    return Palette(get()->colors, get()->ncolors);
}

} // namespace Sdlx
