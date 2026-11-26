#include "PixelFormat.h"

namespace Sdlx
{

PixelFormat PixelFormat::forMasks(int bitsPerPixel, Uint32 redMask, Uint32 greenMask, Uint32 blueMask, Uint32 alphaMask) noexcept
{
    return PixelFormat(SDL_GetPixelFormatForMasks(bitsPerPixel, redMask, greenMask, blueMask, alphaMask));
}

char const *PixelFormat::getName() const noexcept
{
    return SDL_GetPixelFormatName(get());
}

bool PixelFormat::getMasks(int &bitsPerPixel, Uint32 &redMask, Uint32 &greenMask, Uint32 &blueMask, Uint32 &alphaMask) const noexcept
{
    return SDL_GetMasksForPixelFormat(get(), &bitsPerPixel, &redMask, &greenMask, &blueMask, &alphaMask);
}

bool PixelFormat::getDetails(SDL_PixelFormatDetails &details) const noexcept
{
    SDL_PixelFormatDetails const *found = SDL_GetPixelFormatDetails(get());
    if (found == nullptr)
    {
        return false;
    }
    details = *found;
    return true;
}

Uint32 PixelFormat::mapRGB(Uint8 r, Uint8 g, Uint8 b, Palette const &palette) const noexcept
{
    return SDL_MapRGB(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b);
}

Uint32 PixelFormat::mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a, Palette const &palette) const noexcept
{
    return SDL_MapRGBA(SDL_GetPixelFormatDetails(get()), palette.get(), r, g, b, a);
}

void PixelFormat::getRGB(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Palette const &palette) const noexcept
{
    SDL_GetRGB(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b);
}

void PixelFormat::getRGBA(Uint32 pixel, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a, Palette const &palette) const noexcept
{
    SDL_GetRGBA(pixel, SDL_GetPixelFormatDetails(get()), palette.get(), &r, &g, &b, &a);
}

} // namespace Sdlx
