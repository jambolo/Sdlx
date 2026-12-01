#include "Display.h"

#include "Take.h"

#include <new>

namespace Sdlx
{

//! @details Needs the video subsystem.
//! @return The displays; empty without video or on failure.
//! @see SDL_GetDisplays
std::vector<Display> Display::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetDisplays(&count), count, [](SDL_DisplayID id) { return Display(id); });
}

//! @return The name, or "" on failure.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(SDL_INIT_VIDEO);
//! for (Display const &display : Display::getAll())
//! {
//!     SDL_Log("Found display named '%s'", display.getName().c_str());
//! }
//! @endcode
//! @see SDL_GetDisplayName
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

//! @note The copy's internal pointer stays valid only while the display exists.
//! @param	mode	Receives the mode on success; unchanged on failure.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_GetDesktopDisplayMode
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

//! @note The copy's internal pointer stays valid only while the display exists.
//! @param	mode	Receives the mode on success; unchanged on failure.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_GetCurrentDisplayMode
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

//! @return The modes, largest first; empty on failure or when the driver lists none (the dummy driver lists none).
//! @see SDL_GetFullscreenDisplayModes
std::vector<SDL_DisplayMode> Display::getFullscreenModes() const noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetFullscreenDisplayModes(get(), &count), count, [](SDL_DisplayMode *mode) { return *mode; });
}

//! @details closest is zeroed before the search, which fails with "Couldn't find any matching video modes" when nothing
//! fits.
//! @param	width					The requested width.
//! @param	height					The requested height.
//! @param	refreshRate				The requested refresh rate; 0 for the desktop's.
//! @param	includeHighDensityModes	True to include high pixel density modes.
//! @param	closest					Receives the closest mode on success.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_GetClosestFullscreenDisplayMode
bool Display::getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                       SDL_DisplayMode &closest) const noexcept
{
    return SDL_GetClosestFullscreenDisplayMode(get(), width, height, refreshRate, includeHighDensityModes, &closest);
}

} // namespace Sdlx
