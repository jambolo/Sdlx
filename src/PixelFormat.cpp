#include "PixelFormat.h"

#include <cstdint>

namespace Sdlx {

//! @details It finds the format whose pixels have the given number of bits, with each color component in the bits of
//! its mask.
//!
//! @param bitsPerPixel The bits per pixel
//! @param redMask,greenMask,blueMask,alphaMask The color masks
//! @return The matching format, or an empty PixelFormat (SDL_PIXELFORMAT_UNKNOWN) if none matches.
PixelFormat PixelFormat::forMasks(int bitsPerPixel, std::uint32_t redMask, std::uint32_t greenMask,
                                  std::uint32_t blueMask, std::uint32_t alphaMask) noexcept {
    return PixelFormat(SDL_GetPixelFormatForMasks(bitsPerPixel, redMask, greenMask, blueMask, alphaMask));
}

//! @details The name is that of the SDL_PixelFormat value, such as "SDL_PIXELFORMAT_RGBA8888", and is meant for
//! logging and debugging.
//!
//! @return A static string; "SDL_PIXELFORMAT_UNKNOWN" for an unknown format.
char const *PixelFormat::getName() const noexcept { return SDL_GetPixelFormatName(get()); }

//! @details Each mask has the bits of one color component in a pixel value. Formats that aren't packed, such as YUV
//! formats, have zero masks.
//!
//! @param bitsPerPixel Receives the bits per pixel
//! @param redMask,greenMask,blueMask,alphaMask Receive the masks; zero for non-packed formats
//! @return true on success (with zero masks for non-packed formats), false on failure; call SDL_GetError for the
//!         reason.
//! @note On failure the outputs may have been changed.
bool PixelFormat::getMasks(int &bitsPerPixel, std::uint32_t &redMask, std::uint32_t &greenMask, std::uint32_t &blueMask,
                           std::uint32_t &alphaMask) const noexcept {
    return SDL_GetMasksForPixelFormat(get(), &bitsPerPixel, &redMask, &greenMask, &blueMask, &alphaMask);
}

//! @details The details give the bits and bytes per pixel, and the mask, number of bits and shift of each color
//! component. They are copied, so they stay valid after SDL_Quit.
//!
//! @param details Receives the details; unchanged on failure
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool PixelFormat::getDetails(SDL_PixelFormatDetails &details) const noexcept {
    SDL_PixelFormatDetails const *found = SDL_GetPixelFormatDetails(get());
    if (found == nullptr) {
        return false;
    }
    details = *found;
    return true;
}

//! @details For an indexed format, the result is the index of the nearest palette color, and the format needs a
//! palette: without one, the result is 0; call SDL_GetError for the reason.
//!
//! @param r,g,b The color
//! @param palette The palette for an indexed format, else an empty Palette
//! @return The pixel value, or 0 on failure.
std::uint32_t PixelFormat::mapRGB(std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                  Palette const &palette) const noexcept {
    return SDL_MapRGB(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b);
}

//! @details For an indexed format, the result is the index of the nearest palette color, and the format needs a
//! palette: without one, the result is 0; call SDL_GetError for the reason.
//!
//! @param r,g,b,a The color
//! @param palette The palette for an indexed format, else an empty Palette
//! @return The pixel value, or 0 on failure.
std::uint32_t PixelFormat::mapRGBA(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a,
                                   Palette const &palette) const noexcept {
    return SDL_MapRGBA(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b, a);
}

//! @details For an indexed format, the pixel value is an index into the palette. All outputs are 0 for an unknown
//! format, or for an indexed format without a palette or with a value past its colors.
//!
//! @param pixel The pixel value
//! @param r,g,b Receive the color
//! @param palette The palette for an indexed format, else an empty Palette
void PixelFormat::getRGB(std::uint32_t pixel, std::uint8_t &r, std::uint8_t &g, std::uint8_t &b,
                         Palette const &palette) const noexcept {
    SDL_GetRGB(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b);
}

//! @details For an indexed format, the pixel value is an index into the palette. All outputs are 0 for an unknown
//! format, or for an indexed format without a palette or with a value past its colors.
//!
//! @param pixel The pixel value
//! @param r,g,b,a Receive the color
//! @param palette The palette for an indexed format, else an empty Palette
void PixelFormat::getRGBA(std::uint32_t pixel, std::uint8_t &r, std::uint8_t &g, std::uint8_t &b, std::uint8_t &a,
                          Palette const &palette) const noexcept {
    SDL_GetRGBA(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b, &a);
}

} // namespace Sdlx
