#pragma once

#include <SDL3/SDL.h>

namespace Sdlx {

//! A table of colors for images with an indexed pixel format.
//!
//! In an indexed format, such as SDL_PIXELFORMAT_INDEX8, each pixel value is an index into a palette, which gives its
//! color. Create a palette with a number of colors or from an array of colors, change its colors with setColor and
//! setColors, and give it to a Surface or Texture with their setPalette functions. Surface::createPalette,
//! Surface::getPalette and Texture::getPalette return the palette that an image uses.
//!
//! Copies of a Palette share one palette, which is destroyed when the last copy and the last surface or texture that
//! uses it are gone. A change to its colors made through one copy is seen through all of them, and by every surface and
//! texture that uses the palette. Use clone for an independent copy. A surface or texture keeps a palette it is given
//! alive, so the Palette may be destroyed while they still use it. share makes a Palette for a palette that something
//! else uses.
//!
//! A default-constructed or moved-from Palette is empty. SDL_Quit doesn't destroy palettes, so a Palette stays valid
//! after it.
//!
//! Functions report failure with false or an empty Palette; call SDL_GetError for the reason.
//!
//! get returns the SDL_Palette, for SDL functions that Palette doesn't provide.
//!
//! @warning    Don't copy or destroy Palettes that share a palette on different threads at the same time.
//! @warning    Do not call SDL_DestroyPalette on the pointer that get returns.
//! @see SDL_Palette, SDL_DestroyPalette

class Palette {
  public:
    //! Creates a palette with a given number of colors.
    //!
    //! Every color starts as opaque white.
    //!
    //! On failure, the Palette is empty; call SDL_GetError for the reason.
    //!
    //! @param count The number of colors. It must be at least 1.
    //! @see SDL_CreatePalette
    explicit Palette(int count) : palette_(SDL_CreatePalette(count)) {}

    //! Creates a palette with a copy of colors.
    //!
    //! @see SDL_CreatePalette, SDL_SetPaletteColors
    Palette(SDL_Color const *colors, int count);

    //! Takes ownership of a palette.
    //!
    //! The palette is destroyed when the Palette and every copy of it have been destroyed, unless a surface or texture
    //! still uses it. With nullptr, which is the default, the Palette is empty. For a palette that something else
    //! uses, such as a surface's, use share instead.
    //!
    //! @param palette The palette to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyPalette on the palette afterward.
    explicit Palette(SDL_Palette *palette = nullptr) noexcept : palette_(palette) {}

    //! Makes a Palette that shares a palette with its other users.
    //!
    //! Use it for a palette that something else, such as a surface or texture, uses. The palette is not destroyed
    //! while the Palette or a copy of it exists.
    //!
    //! @param palette The palette to share. It may be nullptr, which gives an empty Palette.
    //! @return A Palette that shares the palette.
    [[nodiscard]] static Palette share(SDL_Palette *palette) noexcept {
        if (palette != nullptr) {
            ++palette->refcount;
        }
        return Palette(palette);
    }

    //! Destroys the Palette.
    //!
    //! The palette itself is destroyed only if no other Palette, surface or texture uses it.
    //!
    //! @see SDL_DestroyPalette
    ~Palette() { SDL_DestroyPalette(palette_); }

    //! Copies a Palette.
    //!
    //! The copy shares the palette of other: a change to its colors made through one is seen through the other. A copy
    //! of an empty Palette is empty.
    //!
    //! @param other The Palette to copy
    Palette(Palette const &other) noexcept : palette_(other.palette_) {
        if (palette_ != nullptr) {
            ++palette_->refcount;
        }
    }

    //! Assigns a copy of a Palette.
    Palette &operator=(Palette const &other) noexcept;

    //! Moves a Palette.
    //!
    //! The new Palette takes over the palette of other, and other is left empty.
    //!
    //! @param other The Palette to move from
    Palette(Palette &&other) noexcept : palette_(other.release()) {}

    //! Move-assigns a Palette.
    Palette &operator=(Palette &&other) noexcept;

    //! Returns the palette.
    //!
    //! The pointer is for SDL functions that Palette doesn't provide. The Palette keeps ownership of the palette.
    //!
    //! @return The palette, or nullptr if the Palette is empty.
    //! @note   Do not call SDL_DestroyPalette on the returned pointer.
    SDL_Palette *get() const noexcept { return palette_; }

    //! Gives up ownership of the palette.
    SDL_Palette *release() noexcept;

    //! Replaces the palette.
    //!
    //! @see SDL_DestroyPalette
    void reset(SDL_Palette *palette = nullptr) noexcept;

    //! Exchanges the palettes of two Palettes.
    void swap(Palette &other) noexcept;

    //! Exchanges the palettes of two Palettes.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Palettes to exchange
    friend void swap(Palette &a, Palette &b) noexcept { a.swap(b); }

    //! Tests whether the Palette holds a palette.
    //!
    //! A Palette is empty if it was default-constructed, moved from, released or reset to nullptr, or if creating its
    //! palette failed.
    //!
    //! @return true if the Palette holds a palette.
    explicit operator bool() const noexcept { return palette_ != nullptr; }

    //! Accesses the members of the palette.
    SDL_Palette *operator->() const noexcept;

    //! @name Colors
    //! These read and change the palette's colors. A change is seen by every Palette, surface and texture that uses
    //! the palette.
    //! @{

    //! Returns the number of colors.
    //!
    //! The number is fixed when the palette is created.
    //!
    //! @return The number of colors, or 0 if the Palette is empty.
    int size() const noexcept { return get() != nullptr ? get()->ncolors : 0; }

    //! Returns the colors.
    //!
    //! Use it to read the colors; change them with setColor or setColors.
    //!
    //! @return The colors, or nullptr if the Palette is empty.
    //! @note   The returned array belongs to the palette, and has size() colors.
    SDL_Color const *colors() const noexcept { return get() != nullptr ? get()->colors : nullptr; }

    //! Gets a color.
    bool getColor(int index, SDL_Color &color) const;

    //! Sets a color.
    //!
    //! The change is seen by every surface and texture that uses the palette. Nothing is changed if the Palette is
    //! empty or the index is out of range.
    //!
    //! @param index The index of the color, from 0 to size() - 1
    //! @param color The color
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetPaletteColors
    bool setColor(int index, SDL_Color color) { return setColors(&color, index, 1); }

    //! Sets a range of colors.
    //!
    //! @see SDL_SetPaletteColors
    bool setColors(SDL_Color const *colors, int first, int count);

    //! @}

    //! Returns an independent copy of this palette.
    //!
    //! @see SDL_CreatePalette, SDL_SetPaletteColors
    [[nodiscard]] Palette clone() const;

  private:
    SDL_Palette *palette_ = nullptr; // The owned palette.
};

} // namespace Sdlx
