// Static functions for SDL's video subsystem: drivers, system theme and screen saver.

#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! Static functions for SDL's video subsystem: the video drivers, the system theme and the screen saver. This class
//! has only static functions, so it can't be created. Most of the functions need the video subsystem; keep a Session
//! or a Subsystem for it.
//!
//! @warning    Call these functions only on the main thread.

class Video
{
  public:
    //! Video only has static functions, so it can't be created.
    Video() = delete;

    //! Returns the number of video drivers built into SDL. Some of them may not work on this system. This doesn't
    //! need the video subsystem.
    static int getNumDrivers() noexcept;

    //! Returns the name of a video driver built into SDL, a static string such as "windows", "offscreen" or "dummy",
    //! or nullptr if the index is out of range.
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the video driver that is running, or nullptr if the video subsystem isn't initialized.
    static char const *getCurrentDriver() noexcept;

    //! Returns the system theme, or SDL_SYSTEM_THEME_UNKNOWN if the video subsystem isn't initialized or the driver
    //! can't tell.
    static SDL_SystemTheme getSystemTheme() noexcept;

    //! Returns true if the screen saver is enabled, and also when the video subsystem isn't initialized.
    //!
    //! @note   SDL disables the screen saver when the video subsystem starts, unless SDL_HINT_VIDEO_ALLOW_SCREENSAVER
    //!         is set.
    static bool isScreenSaverEnabled() noexcept;

    //! Allows the screen saver to start. Returns false if the video subsystem isn't initialized or the driver can't
    //! do it; call SDL_GetError for the reason.
    //!
    //! @note   SDL changes its setting before it asks the driver, so on a driver that can't control the screen saver
    //!         (the dummy driver) this returns false ("That operation is not supported") although
    //!         isScreenSaverEnabled reflects the change.
    static bool enableScreenSaver() noexcept;

    //! Prevents the screen saver from starting. Returns false if the video subsystem isn't initialized or the driver
    //! can't do it; call SDL_GetError for the reason.
    //!
    //! @note   SDL changes its setting before it asks the driver, so on a driver that can't control the screen saver
    //!         (the dummy driver) this returns false ("That operation is not supported") although
    //!         isScreenSaverEnabled reflects the change.
    static bool disableScreenSaver() noexcept;
};

} // namespace Sdlx
