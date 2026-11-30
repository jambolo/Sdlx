#include "Video.h"

namespace Sdlx
{

//! @details Wraps SDL_GetNumVideoDrivers. Some of the drivers may not work on this system. This doesn't need the
//! video subsystem.
//! @return The number of video drivers.
int Video::getNumDrivers() noexcept { return SDL_GetNumVideoDrivers(); }

//! @details Wraps SDL_GetVideoDriver. This doesn't need the video subsystem.
//! @param	index	The index of the driver, from 0 to getNumDrivers() - 1.
//! @return A static string such as "windows", "offscreen" or "dummy", or nullptr if the index is out of range.
char const *Video::getDriverName(int index) noexcept { return SDL_GetVideoDriver(index); }

//! @details Wraps SDL_GetCurrentVideoDriver.
//! @return The name of the video driver, or nullptr if the video subsystem isn't initialized.
char const *Video::getCurrentDriver() noexcept { return SDL_GetCurrentVideoDriver(); }

//! @details Wraps SDL_GetSystemTheme.
//! @return The system theme, or SDL_SYSTEM_THEME_UNKNOWN if the video subsystem isn't initialized or the driver can't
//!         tell.
SDL_SystemTheme Video::getSystemTheme() noexcept { return SDL_GetSystemTheme(); }

//! @details Wraps SDL_ScreenSaverEnabled.
//! @note   SDL disables the screen saver when the video subsystem starts, unless SDL_HINT_VIDEO_ALLOW_SCREENSAVER is
//!         set.
//! @return True if the screen saver is enabled, and also when the video subsystem isn't initialized.
bool Video::isScreenSaverEnabled() noexcept { return SDL_ScreenSaverEnabled(); }

//! @details Wraps SDL_EnableScreenSaver. Call SDL_GetError for the reason of a failure.
//! @note   SDL changes its setting before it asks the driver, so on a driver that can't control the screen saver (the
//!         dummy driver) this returns false ("That operation is not supported") although isScreenSaverEnabled
//!         reflects the change.
//! @return True on success, false if the video subsystem isn't initialized or the driver can't do it.
bool Video::enableScreenSaver() noexcept { return SDL_EnableScreenSaver(); }

//! @details Wraps SDL_DisableScreenSaver. Call SDL_GetError for the reason of a failure.
//! @note   SDL changes its setting before it asks the driver, so on a driver that can't control the screen saver (the
//!         dummy driver) this returns false ("That operation is not supported") although isScreenSaverEnabled
//!         reflects the change.
//! @return True on success, false if the video subsystem isn't initialized or the driver can't do it.
bool Video::disableScreenSaver() noexcept { return SDL_DisableScreenSaver(); }

} // namespace Sdlx
