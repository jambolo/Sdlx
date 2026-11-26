// A pixel format, held by value.

#pragma once

#include "Palette.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! A pixel format, held as an SDL_PixelFormat by value.
//
//! A PixelFormat is trivially copyable and needs no subsystem. The explicit operator bool is false only for
//! SDL_PIXELFORMAT_UNKNOWN; it reports the value, not validity. The SDL macros (SDL_BITSPERPIXEL,
//! SDL_ISPIXELFORMAT_ALPHA, ...) apply to get().
class PixelFormat
{
  public:
    //! Creates an empty PixelFormat (SDL_PIXELFORMAT_UNKNOWN).
    constexpr PixelFormat() noexcept = default;

    //! Creates a PixelFormat from an SDL pixel format.
    //! @param	format	The pixel format.
    constexpr explicit PixelFormat(SDL_PixelFormat format) noexcept : format_(format) {}

    //! Returns the format for a bit depth and masks, or an empty PixelFormat (UNKNOWN) if none matches.
    //! @param	bitsPerPixel	The bits per pixel.
    //! @param	redMask,greenMask,blueMask,alphaMask	The color masks.
    [[nodiscard]] static PixelFormat forMasks(int bitsPerPixel, Uint32 redMask, Uint32 greenMask, Uint32 blueMask, Uint32 alphaMask) noexcept;

    //! Returns the SDL pixel format.
    constexpr SDL_PixelFormat get() const noexcept { return format_; }

    //! Returns true unless the format is SDL_PIXELFORMAT_UNKNOWN.
    constexpr explicit operator bool() const noexcept { return format_ != SDL_PIXELFORMAT_UNKNOWN; }

    //! Returns true if both have the same format.
    //! @param	a	The first PixelFormat.
    //! @param	b	The second PixelFormat.
    friend constexpr bool operator==(PixelFormat a, PixelFormat b) noexcept { return a.format_ == b.format_; }

    //! Returns true if the formats differ.
    //! @param	a	The first PixelFormat.
    //! @param	b	The second PixelFormat.
    friend constexpr bool operator!=(PixelFormat a, PixelFormat b) noexcept { return a.format_ != b.format_; }

    //! Returns the format's name, a static string; "SDL_PIXELFORMAT_UNKNOWN" for an unknown format.
    char const *getName() const noexcept;

    //! Gets the bits per pixel and the color masks of the format.
    //! @param	bitsPerPixel	Receives the bits per pixel.
    //! @param	redMask,greenMask,blueMask,alphaMask	Receive the masks; zero for non-packed formats.
    //! @return True on success (with zero masks for non-packed formats), false on failure.
    //! @note On failure the outputs may have been changed.
    bool getMasks(int &bitsPerPixel, Uint32 &redMask, Uint32 &greenMask, Uint32 &blueMask, Uint32 &alphaMask) const noexcept;

    //! Copies SDL's details of the format.
    //! @param	details	Receives the details; unchanged on failure.
    //! @return True on success, false on failure.
    //! @note SDL keeps the details in a cache that SDL_Quit frees; this copies them.
    bool getDetails(SDL_PixelFormatDetails &details) const noexcept;

    //! Returns the pixel value for an opaque color, the nearest palette index for an indexed format, or 0 on failure.
    //! @note An indexed format needs a palette: without one the result is 0 and the error is
    //! "Parameter 'palette' is invalid".
    //! @param	r,g,b	The color.
    //! @param	palette	The palette for an indexed format, else an empty Palette.
    Uint32 mapRGB(Uint8 r, Uint8 g, Uint8 b, Palette const &palette = Palette()) const noexcept;

    //! Returns the pixel value for a color, the nearest palette index for an indexed format, or 0 on failure.
    //! @note An indexed format needs a palette: without one the result is 0 and the error is
    //! "Parameter 'palette' is invalid".
    //! @param	r,g,b,a	The color.
    //! @param	palette	The palette for an indexed format, else an empty Palette.
    Uint32 mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a, Palette const &palette = Palette()) const noexcept;

    //! Gets the color of a pixel value; all outputs are 0 for an unknown format, or for an indexed format without a
    //! palette or with a value past its colors.
    //! @param	pixel	The pixel value.
    //! @param	r,g,b	Receive the color.
    //! @param	palette	The palette for an indexed format, else an empty Palette.
    void getRGB(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Palette const &palette = Palette()) const noexcept;

    //! Gets the color and alpha of a pixel value; all outputs are 0 for an unknown format, or for an indexed format
    //! without a palette or with a value past its colors.
    //! @param	pixel	The pixel value.
    //! @param	r,g,b,a	Receive the color.
    //! @param	palette	The palette for an indexed format, else an empty Palette.
    void getRGBA(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a, Palette const &palette = Palette()) const noexcept;

  private:
    SDL_PixelFormat format_ = SDL_PIXELFORMAT_UNKNOWN; //!< The format.
};

} // namespace Sdlx
