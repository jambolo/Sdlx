// Static functions for SDL's video subsystem: drivers, system theme and screen saver.

#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! Static functions for SDL's video subsystem: the video drivers, the system theme and the screen saver.
//!
//! This class has only static functions, so it can't be created. Most of the functions need the video subsystem; keep
//! a Session or a Subsystem for it.
//!
//! @warning    Call these functions only on the main thread.
class Video
{
  public:
    //! Video only has static functions, so it can't be created.
    Video() = delete;

    //! Returns the number of video drivers built into SDL.
    static int getNumDrivers() noexcept;

    //! Returns the name of a video driver built into SDL.
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the video driver that is running.
    static char const *getCurrentDriver() noexcept;

    //! Returns the system theme.
    static SDL_SystemTheme getSystemTheme() noexcept;

    //! Returns whether the screen saver is enabled.
    static bool isScreenSaverEnabled() noexcept;

    //! Allows the screen saver to start.
    static bool enableScreenSaver() noexcept;

    //! Prevents the screen saver from starting.
    static bool disableScreenSaver() noexcept;
};

} // namespace Sdlx
