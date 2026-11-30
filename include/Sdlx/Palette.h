#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_Palette.
//!
//! A Palette owns one reference to at most one SDL_Palette, and releases it with SDL_DestroyPalette when the Palette
//! is destroyed or given a different palette. SDL frees the palette when its last reference is released. A
//! default-constructed or moved-from Palette owns nothing.
//!
//! Copying a Palette adds a reference (using the SDL_Palette's refcount), so the copies share one SDL_Palette: a
//! change to its colors made through one is seen through all of them, and by every surface and texture that uses it.
//! Use clone for an independent copy. Moving a Palette transfers its reference without changing the count.
//!
//! The wrapper never converts implicitly to SDL_Palette *. Call get to pass the palette to an SDL function, such as
//! SDL_SetSurfacePalette, or release to give up ownership of it. Surfaces and textures add their own reference to a
//! palette they are given, so the Palette may be destroyed while they still use it.
//!
//! A Palette stays valid after SDL_Quit, because SDL neither frees nor invalidates palettes. There is no borrow: SDL
//! holds every palette it uses by reference, so use share for a palette that something else holds.
//!
//! @warning    SDL's reference count is not atomic. Don't copy or destroy Palettes that share an SDL_Palette on
//!             different threads at the same time.

class Palette
{
  public:
    //! Creates a palette with every color set to opaque white (wraps SDL_CreatePalette).
    //!
    //! On failure, the Palette owns nothing; call SDL_GetError for the reason.
    //! @param	count	The number of colors. It must be at least 1.
    explicit Palette(int count) : palette_(SDL_CreatePalette(count)) {}

    //! Creates a palette with a copy of colors.
    Palette(SDL_Color const *colors, int count);

    //! Takes ownership of an SDL_Palette.
    //!
    //! @param	palette		The palette to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyPalette.
    explicit Palette(SDL_Palette *palette = nullptr) noexcept : palette_(palette) {}

    //! Returns a Palette that shares an SDL_Palette, adding a reference to it, rather than taking ownership of it.
    //!
    //! @param	palette		The palette to share. It may be nullptr, in which case the Palette owns nothing.
    //! @return A Palette that holds its own reference to the palette.
    //! @note   Use this for a palette that something else, such as a surface or texture, holds a reference to.
    [[nodiscard]] static Palette share(SDL_Palette *palette) noexcept
    {
        if (palette != nullptr)
        {
            ++palette->refcount;
        }
        return Palette(palette);
    }

    //! Releases the palette's reference (wraps SDL_DestroyPalette).
    ~Palette() { SDL_DestroyPalette(palette_); }

    //! Copies a Palette by sharing its SDL_Palette.
    //!
    //! @param	other	The Palette to share
    Palette(Palette const &other) noexcept : palette_(other.palette_)
    {
        if (palette_ != nullptr)
        {
            ++palette_->refcount;
        }
    }

    //! Assigns a Palette by sharing its SDL_Palette.
    Palette &operator=(Palette const &other) noexcept;

    //! Moves a Palette, transferring its reference.
    //!
    //! @param	other	The Palette to move from; it owns nothing afterward.
    Palette(Palette &&other) noexcept : palette_(other.release()) {}

    //! Move-assigns a Palette, transferring its reference.
    Palette &operator=(Palette &&other) noexcept;

    //! Returns the owned palette.
    //!
    //! @return The palette, or nullptr if there is none.
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyPalette on it.
    SDL_Palette *get() const noexcept { return palette_; }

    //! Releases ownership of the owned SDL_Palette.
    SDL_Palette *release() noexcept;

    //! Gains ownership of a new SDL_Palette, releasing the old one if there is one.
    void reset(SDL_Palette *palette = nullptr) noexcept;

    //! Exchanges the SDL_Palettes of two Palettes.
    void swap(Palette &other) noexcept;

    //! Exchanges the SDL_Palettes of two Palettes.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Palettes to exchange
    friend void swap(Palette &a, Palette &b) noexcept { a.swap(b); }

    //! Returns true if a palette is owned.
    //!
    //! @return True if get is not nullptr.
    explicit operator bool() const noexcept { return palette_ != nullptr; }

    //! Accesses the members of the owned SDL_Palette.
    SDL_Palette *operator->() const noexcept;

    //! @name Colors
    //! @{

    //! Returns the number of colors.
    //!
    //! @return The number of colors, or 0 if no palette is owned.
    int size() const noexcept { return get() != nullptr ? get()->ncolors : 0; }

    //! Returns the colors.
    //!
    //! @return The colors, or nullptr if no palette is owned.
    //! @note   The returned array belongs to the palette, and has size() colors.
    SDL_Color const *colors() const noexcept { return get() != nullptr ? get()->colors : nullptr; }

    //! Gets a color.
    bool getColor(int index, SDL_Color &color) const;

    //! Sets a color (wraps SDL_SetPaletteColors).
    //!
    //! @param	index	The index of the color
    //! @param	color	The color
    //! @return false if no palette is owned or the index is out of range; call SDL_GetError for the reason.
    bool setColor(int index, SDL_Color color) { return setColors(&color, index, 1); }

    //! Sets a range of colors.
    bool setColors(SDL_Color const *colors, int first, int count);

    //! @}

    //! Returns an independent copy of this palette.
    [[nodiscard]] Palette clone() const;

  private:
    SDL_Palette *palette_ = nullptr; // The owned palette.
};

} // namespace Sdlx
