// A pixel format, held by value.

#pragma once

#include "Palette.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx {

//! The format of the pixels in an image.
//!
//! A PixelFormat holds one SDL_PixelFormat value, such as SDL_PIXELFORMAT_RGBA8888. It gives the format's name, bit
//! depth, color masks and details, and converts between colors and the pixel values of the format. Its value, from
//! get, is what Surface, Texture and the SDL pixel format macros (SDL_BITSPERPIXEL, SDL_ISPIXELFORMAT_ALPHA, ...)
//! take.
//!
//! A PixelFormat is a plain value: it is trivially copyable and needs no subsystem. A default-constructed PixelFormat
//! is empty (SDL_PIXELFORMAT_UNKNOWN) and tests false. Any other value tests true, whether or not it is a valid format.
//!
//! @see SDL_PixelFormat
class PixelFormat {
  public:
    constexpr PixelFormat() noexcept = default;

    //! Creates a PixelFormat from an SDL_PixelFormat.
    //!
    //! The value is not checked.
    //!
    //! @param format The pixel format
    constexpr explicit PixelFormat(SDL_PixelFormat format) noexcept : format_(format) {}

    //! Returns the pixel format for a bit depth and color masks.
    //!
    //! @see SDL_GetPixelFormatForMasks
    [[nodiscard]] static PixelFormat forMasks(int bitsPerPixel, std::uint32_t redMask, std::uint32_t greenMask,
                                              std::uint32_t blueMask, std::uint32_t alphaMask) noexcept;

    //! Returns the format as an SDL_PixelFormat.
    //!
    //! Use the value with functions that take an SDL_PixelFormat, such as the Surface and Texture constructors, and
    //! with the SDL pixel format macros.
    //!
    //! @return The pixel format; SDL_PIXELFORMAT_UNKNOWN for an empty PixelFormat.
    constexpr SDL_PixelFormat get() const noexcept { return format_; }

    //! Tests whether the PixelFormat has a format.
    //!
    //! Only an empty PixelFormat, whose value is SDL_PIXELFORMAT_UNKNOWN, tests false. The test doesn't check that the
    //! format is valid.
    //!
    //! @return true unless the format is SDL_PIXELFORMAT_UNKNOWN.
    constexpr explicit operator bool() const noexcept { return format_ != SDL_PIXELFORMAT_UNKNOWN; }

    //! Tests whether two PixelFormats are the same format.
    //!
    //! Two PixelFormats are equal if they hold the same SDL_PixelFormat value.
    //!
    //! @param a The first PixelFormat
    //! @param b The second PixelFormat
    //! @return true if both have the same format.
    friend constexpr bool operator==(PixelFormat a, PixelFormat b) noexcept { return a.format_ == b.format_; }

    //! Tests whether two PixelFormats are different formats.
    //!
    //! Two PixelFormats differ if they hold different SDL_PixelFormat values.
    //!
    //! @param a The first PixelFormat
    //! @param b The second PixelFormat
    //! @return true if the formats differ.
    friend constexpr bool operator!=(PixelFormat a, PixelFormat b) noexcept { return a.format_ != b.format_; }

    //! Returns the name of the format.
    //!
    //! @see SDL_GetPixelFormatName
    char const *getName() const noexcept;

    //! Gets the bits per pixel and the color masks of the format.
    //!
    //! @see SDL_GetMasksForPixelFormat
    bool getMasks(int &bitsPerPixel, std::uint32_t &redMask, std::uint32_t &greenMask, std::uint32_t &blueMask,
                  std::uint32_t &alphaMask) const noexcept;

    //! Copies the details of the format.
    //!
    //! @see SDL_GetPixelFormatDetails
    bool getDetails(SDL_PixelFormatDetails &details) const noexcept;

    //! Returns the pixel value for an opaque color.
    //!
    //! @see SDL_MapRGB
    std::uint32_t mapRGB(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                         Palette const &palette = Palette()) const noexcept;

    //! Returns the pixel value for a color with alpha.
    //!
    //! @see SDL_MapRGBA
    std::uint32_t mapRGBA(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a,
                          Palette const &palette = Palette()) const noexcept;

    //! Gets the color of a pixel value.
    //!
    //! @see SDL_GetRGB
    void getRGB(std::uint32_t pixel, std::uint8_t &r, std::uint8_t &g, std::uint8_t &b,
                Palette const &palette = Palette()) const noexcept;

    //! Gets the color and alpha of a pixel value.
    //!
    //! @see SDL_GetRGBA
    void getRGBA(std::uint32_t pixel, std::uint8_t &r, std::uint8_t &g, std::uint8_t &b, std::uint8_t &a,
                 Palette const &palette = Palette()) const noexcept;

  private:
    SDL_PixelFormat format_ = SDL_PIXELFORMAT_UNKNOWN; // The format.
};

} // namespace Sdlx
