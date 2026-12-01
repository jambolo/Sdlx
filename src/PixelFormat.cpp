#include "PixelFormat.h"

namespace Sdlx {

//! @param bitsPerPixel The bits per pixel.
//! @param redMask,greenMask,blueMask,alphaMask The color masks.
//! @return The matching format, or an empty PixelFormat (SDL_PIXELFORMAT_UNKNOWN) if none matches.
//! @see SDL_GetPixelFormatForMasks
PixelFormat PixelFormat::forMasks(int bitsPerPixel, Uint32 redMask, Uint32 greenMask, Uint32 blueMask,
                                  Uint32 alphaMask) noexcept {
    return PixelFormat(SDL_GetPixelFormatForMasks(bitsPerPixel, redMask, greenMask, blueMask, alphaMask));
}

//! @return A static string; "SDL_PIXELFORMAT_UNKNOWN" for an unknown format.
//! @see SDL_GetPixelFormatName
char const *PixelFormat::getName() const noexcept { return SDL_GetPixelFormatName(get()); }

//! @param bitsPerPixel Receives the bits per pixel.
//! @param redMask,greenMask,blueMask,alphaMask Receive the masks; zero for non-packed formats.
//! @return True on success (with zero masks for non-packed formats), false on failure; call SDL_GetError for the
//!         reason.
//! @note On failure the outputs may have been changed.
//! @see SDL_GetMasksForPixelFormat
bool PixelFormat::getMasks(int &bitsPerPixel, Uint32 &redMask, Uint32 &greenMask, Uint32 &blueMask,
                           Uint32 &alphaMask) const noexcept {
    return SDL_GetMasksForPixelFormat(get(), &bitsPerPixel, &redMask, &greenMask, &blueMask, &alphaMask);
}

//! @details The details are copied, so they stay valid after SDL_Quit.
//! @param details Receives the details; unchanged on failure.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_GetPixelFormatDetails
bool PixelFormat::getDetails(SDL_PixelFormatDetails &details) const noexcept {
    SDL_PixelFormatDetails const *found = SDL_GetPixelFormatDetails(get());
    if (found == nullptr) {
        return false;
    }
    details = *found;
    return true;
}

//! @details For an indexed format the result is the nearest palette index, and the format needs a palette: without one
//! the result is 0 and the error is "Parameter 'palette' is invalid".
//! @param r,g,b The color.
//! @param palette The palette for an indexed format, else an empty Palette.
//! @return The pixel value, or 0 on failure.
//! @see SDL_MapRGB
Uint32 PixelFormat::mapRGB(Uint8 r, Uint8 g, Uint8 b, Palette const &palette) const noexcept {
    return SDL_MapRGB(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b);
}

//! @details For an indexed format the result is the nearest palette index, and the format needs a palette: without one
//! the result is 0 and the error is "Parameter 'palette' is invalid".
//! @param r,g,b,a The color.
//! @param palette The palette for an indexed format, else an empty Palette.
//! @return The pixel value, or 0 on failure.
//! @see SDL_MapRGBA
Uint32 PixelFormat::mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a, Palette const &palette) const noexcept {
    return SDL_MapRGBA(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b, a);
}

//! @details All outputs are 0 for an unknown format, or for an indexed format without a palette or with a value past
//! its colors.
//! @param pixel The pixel value.
//! @param r,g,b Receive the color.
//! @param palette The palette for an indexed format, else an empty Palette.
//! @see SDL_GetRGB
void PixelFormat::getRGB(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Palette const &palette) const noexcept {
    SDL_GetRGB(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b);
}

//! @details All outputs are 0 for an unknown format, or for an indexed format without a palette or with a value past
//! its colors.
//! @param pixel The pixel value.
//! @param r,g,b,a Receive the color.
//! @param palette The palette for an indexed format, else an empty Palette.
//! @see SDL_GetRGBA
void PixelFormat::getRGBA(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a, Palette const &palette) const noexcept {
    SDL_GetRGBA(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b, &a);
}

} // namespace Sdlx
