#include "Display.h"
#include "Memory.h"

#include <new>

namespace Sdlx
{

std::vector<Display> Display::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetDisplays(&count), count, [](SDL_DisplayID id) { return Display(id); });
}

std::string Display::getName() const noexcept
{
    char const *name = SDL_GetDisplayName(get());
    if (name == nullptr)
    {
        return std::string();
    }
    try
    {
        return std::string(name);
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

bool Display::getDesktopMode(SDL_DisplayMode &mode) const noexcept
{
    SDL_DisplayMode const *found = SDL_GetDesktopDisplayMode(get());
    if (found == nullptr)
    {
        return false;
    }
    mode = *found;
    return true;
}

bool Display::getCurrentMode(SDL_DisplayMode &mode) const noexcept
{
    SDL_DisplayMode const *found = SDL_GetCurrentDisplayMode(get());
    if (found == nullptr)
    {
        return false;
    }
    mode = *found;
    return true;
}

std::vector<SDL_DisplayMode> Display::getFullscreenModes() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetFullscreenDisplayModes(get(), &count), count, [](SDL_DisplayMode *mode) { return *mode; });
}

bool Display::getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                       SDL_DisplayMode &closest) const noexcept
{
    return SDL_GetClosestFullscreenDisplayMode(get(), width, height, refreshRate, includeHighDensityModes, &closest);
}

} // namespace Sdlx
