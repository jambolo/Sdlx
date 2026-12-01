// A pixel format, held by value.

#pragma once

#include "Palette.h"

#include <SDL3/SDL.h>

namespace Sdlx {

//! A pixel format, held as an SDL_PixelFormat by value.
//!
//! A PixelFormat is trivially copyable and needs no subsystem. The explicit operator bool is false only for
//! SDL_PIXELFORMAT_UNKNOWN; it reports the value, not validity. The SDL macros (SDL_BITSPERPIXEL,
//! SDL_ISPIXELFORMAT_ALPHA, ...) apply to get().
class PixelFormat {
  public:
    //! Creates an empty PixelFormat (SDL_PIXELFORMAT_UNKNOWN).
    constexpr PixelFormat() noexcept = default;

    //! Creates a PixelFormat from an SDL_PixelFormat.
    //! @param format The pixel format.
    constexpr explicit PixelFormat(SDL_PixelFormat format) noexcept : format_(format) {}

    //! Returns the pixel format for a bit depth and color masks.
    [[nodiscard]] static PixelFormat forMasks(int bitsPerPixel, Uint32 redMask, Uint32 greenMask, Uint32 blueMask,
                                              Uint32 alphaMask) noexcept;

    //! Returns the format as an SDL_PixelFormat.
    //! @return The pixel format; SDL_PIXELFORMAT_UNKNOWN for an empty PixelFormat.
    constexpr SDL_PixelFormat get() const noexcept { return format_; }

    //! Returns true unless the format is SDL_PIXELFORMAT_UNKNOWN.
    //! @return True unless the format is SDL_PIXELFORMAT_UNKNOWN.
    constexpr explicit operator bool() const noexcept { return format_ != SDL_PIXELFORMAT_UNKNOWN; }

    //! Returns true if both have the same format.
    //! @param a The first PixelFormat.
    //! @param b The second PixelFormat.
    //! @return True if both have the same format.
    friend constexpr bool operator==(PixelFormat a, PixelFormat b) noexcept { return a.format_ == b.format_; }

    //! Returns true if the formats differ.
    //! @param a The first PixelFormat.
    //! @param b The second PixelFormat.
    //! @return True if the formats differ.
    friend constexpr bool operator!=(PixelFormat a, PixelFormat b) noexcept { return a.format_ != b.format_; }

    //! Returns the name of the format.
    char const *getName() const noexcept;

    //! Gets the bits per pixel and the color masks of the format.
    bool getMasks(int &bitsPerPixel, Uint32 &redMask, Uint32 &greenMask, Uint32 &blueMask,
                  Uint32 &alphaMask) const noexcept;

    //! Copies the details of the format.
    bool getDetails(SDL_PixelFormatDetails &details) const noexcept;

    //! Returns the pixel value for an opaque color.
    Uint32 mapRGB(Uint8 r, Uint8 g, Uint8 b, Palette const &palette = Palette()) const noexcept;

    //! Returns the pixel value for a color with alpha.
    Uint32 mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a, Palette const &palette = Palette()) const noexcept;

    //! Gets the color of a pixel value.
    void getRGB(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Palette const &palette = Palette()) const noexcept;

    //! Gets the color and alpha of a pixel value.
    void getRGBA(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a,
                 Palette const &palette = Palette()) const noexcept;

  private:
    SDL_PixelFormat format_ = SDL_PIXELFORMAT_UNKNOWN; // The format.
};

} // namespace Sdlx
