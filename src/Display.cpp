#include "Display.h"

#include "Take.h"

#include <new>

namespace Sdlx {

//! @details The list is a snapshot: a display connected later is not in it. This needs the video subsystem.
//! @return The displays; empty if the video subsystem isn't initialized or on failure.
//! @see SDL_GetDisplays
std::vector<Display> Display::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetDisplays(&count), count, [](SDL_DisplayID id) { return Display(id); });
}

//! @details The name is copied, so it stays valid after the display is gone.
//! @return The name in UTF-8, or "" on failure.
//!
//! @par Example
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! for (Display const &display : Display::getAll())
//! {
//!     SDL_Log("Found display named '%s'", display.getName().c_str());
//! }
//! @endcode
//! @see SDL_GetDisplayName
std::string Display::getName() const noexcept {
    char const *name = SDL_GetDisplayName(get());
    if (name == nullptr) {
        return std::string();
    }
    try {
        return std::string(name);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The desktop mode is the display's mode outside fullscreen. It differs from the current mode while a
//! fullscreen window has changed the display's resolution.
//! @param mode Receives the mode on success; unchanged on failure
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @note   The mode's internal pointer stays valid only while the display exists.
//! @see SDL_GetDesktopDisplayMode
bool Display::getDesktopMode(SDL_DisplayMode &mode) const noexcept {
    SDL_DisplayMode const *found = SDL_GetDesktopDisplayMode(get());
    if (found == nullptr) {
        return false;
    }
    mode = *found;
    return true;
}

//! @details The current mode is the one the display is using now, which a fullscreen window may have changed (see
//! getDesktopMode).
//! @param mode Receives the mode on success; unchanged on failure
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @note   The mode's internal pointer stays valid only while the display exists.
//! @see SDL_GetCurrentDisplayMode
bool Display::getCurrentMode(SDL_DisplayMode &mode) const noexcept {
    SDL_DisplayMode const *found = SDL_GetCurrentDisplayMode(get());
    if (found == nullptr) {
        return false;
    }
    mode = *found;
    return true;
}

//! @details These are the modes a fullscreen window can switch the display to. They are sorted largest first: by
//! width, then height, then more colors first, then higher refresh rate first, then lower pixel density first.
//! @return The modes; empty on failure or when the driver lists none (the dummy driver lists none).
//! @see SDL_GetFullscreenDisplayModes
std::vector<SDL_DisplayMode> Display::getFullscreenModes() const noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetFullscreenDisplayModes(get(), &count), count,
                             [](SDL_DisplayMode *mode) { return *mode; });
}

//! @details The search considers only modes at least as large as the requested size. Among those, it prefers the
//! closest aspect ratio, then the smallest size, then the refresh rate closest to the requested one, then the most
//! colors. It fails when no mode is large enough.
//!
//! closest is zeroed when the search starts, so it is zeroed on failure.
//! @param width,height The requested size, in pixels
//! @param refreshRate The requested refresh rate, in Hz; 0 for the desktop's
//! @param includeHighDensityModes true to include high pixel density modes
//! @param closest Receives the closest mode
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_GetClosestFullscreenDisplayMode
bool Display::getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                       SDL_DisplayMode &closest) const noexcept {
    return SDL_GetClosestFullscreenDisplayMode(get(), width, height, refreshRate, includeHighDensityModes, &closest);
}

} // namespace Sdlx
