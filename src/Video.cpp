#include "Video.h"

namespace Sdlx {

//! @details The list includes every driver this build supports, some of which may not work on this system. It
//! doesn't need the video subsystem.
//! @return The number of video drivers.
//! @see SDL_GetNumVideoDrivers
int Video::getNumDrivers() noexcept { return SDL_GetNumVideoDrivers(); }

//! @details The name can be given to SDL_HINT_VIDEO_DRIVER to choose that driver. This doesn't need the video
//! subsystem.
//! @param index The index of the driver, from 0 to getNumDrivers() - 1
//! @return A static string such as "windows", "offscreen" or "dummy", or nullptr if the index is out of range.
//! @see SDL_GetVideoDriver
char const *Video::getDriverName(int index) noexcept { return SDL_GetVideoDriver(index); }

//! @details The name is one of those that getDriverName returns.
//! @return The name of the video driver, or nullptr if the video subsystem isn't initialized.
//! @see SDL_GetCurrentVideoDriver
char const *Video::getCurrentDriver() noexcept { return SDL_GetCurrentVideoDriver(); }

//! @details The theme tells whether the user prefers light or dark user interfaces.
//! @return The system theme, or Video::SystemTheme::UNKNOWN if the video subsystem isn't initialized or the driver
//!         can't tell.
//! @see SDL_GetSystemTheme
Video::SystemTheme Video::getSystemTheme() noexcept { return static_cast<Video::SystemTheme>(SDL_GetSystemTheme()); }

//! @details The screen saver is prevented from starting when the video subsystem starts, unless
//! SDL_HINT_VIDEO_ALLOW_SCREENSAVER is set.
//! @return true if the screen saver is allowed to start, and also when the video subsystem isn't initialized.
//! @see SDL_ScreenSaverEnabled
bool Video::isScreenSaverEnabled() noexcept { return SDL_ScreenSaverEnabled(); }

//! @details If the screen saver is already allowed, this returns true and does nothing else.
//!
//! On a driver that can't control the screen saver, such as the dummy driver, this returns false, but the setting
//! still changes: isScreenSaverEnabled returns true afterward.
//! @return true on success, false if the video subsystem isn't initialized or the driver can't control the screen
//!         saver; call SDL_GetError for the reason.
//! @see SDL_EnableScreenSaver
bool Video::enableScreenSaver() noexcept { return SDL_EnableScreenSaver(); }

//! @details If the screen saver is already prevented, this returns true and does nothing else.
//!
//! On a driver that can't control the screen saver, such as the dummy driver, this returns false, but the setting
//! still changes: isScreenSaverEnabled returns false afterward.
//! @return true on success, false if the video subsystem isn't initialized or the driver can't control the screen
//!         saver; call SDL_GetError for the reason.
//! @see SDL_DisableScreenSaver
bool Video::disableScreenSaver() noexcept { return SDL_DisableScreenSaver(); }

} // namespace Sdlx
