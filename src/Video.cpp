#include "Video.h"

namespace Sdlx {

//! @details Some of the drivers may not work on this system. This doesn't need the video subsystem.
//! @return The number of video drivers.
//! @see SDL_GetNumVideoDrivers
int Video::getNumDrivers() noexcept { return SDL_GetNumVideoDrivers(); }

//! @details This doesn't need the video subsystem.
//! @param index The index of the driver, from 0 to getNumDrivers() - 1.
//! @return A static string such as "windows", "offscreen" or "dummy", or nullptr if the index is out of range.
//! @see SDL_GetVideoDriver
char const *Video::getDriverName(int index) noexcept { return SDL_GetVideoDriver(index); }

//! @return The name of the video driver, or nullptr if the video subsystem isn't initialized.
//! @see SDL_GetCurrentVideoDriver
char const *Video::getCurrentDriver() noexcept { return SDL_GetCurrentVideoDriver(); }

//! @return The system theme, or SDL_SYSTEM_THEME_UNKNOWN if the video subsystem isn't initialized or the driver can't
//!         tell.
//! @see SDL_GetSystemTheme
SDL_SystemTheme Video::getSystemTheme() noexcept { return SDL_GetSystemTheme(); }

//! @note   The screen saver is disabled when the video subsystem starts, unless SDL_HINT_VIDEO_ALLOW_SCREENSAVER is
//!         set.
//! @return True if the screen saver is enabled, and also when the video subsystem isn't initialized.
//! @see SDL_ScreenSaverEnabled
bool Video::isScreenSaverEnabled() noexcept { return SDL_ScreenSaverEnabled(); }

//! @details Call SDL_GetError for the reason of a failure.
//! @note   The setting is changed before the driver is asked, so on a driver that can't control the screen saver (the
//!         dummy driver) this returns false ("That operation is not supported") although isScreenSaverEnabled reflects
//!         the change.
//! @return True on success, false if the video subsystem isn't initialized or the driver can't do it.
//! @see SDL_EnableScreenSaver
bool Video::enableScreenSaver() noexcept { return SDL_EnableScreenSaver(); }

//! @details Call SDL_GetError for the reason of a failure.
//! @note   The setting is changed before the driver is asked, so on a driver that can't control the screen saver (the
//!         dummy driver) this returns false ("That operation is not supported") although isScreenSaverEnabled reflects
//!         the change.
//! @return True on success, false if the video subsystem isn't initialized or the driver can't do it.
//! @see SDL_DisableScreenSaver
bool Video::disableScreenSaver() noexcept { return SDL_DisableScreenSaver(); }

} // namespace Sdlx
