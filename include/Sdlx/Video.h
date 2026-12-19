// Static functions for the video subsystem: drivers, system theme and screen saver.

#pragma once

#include <SDL3/SDL.h>

#include <type_traits>

namespace Sdlx {

//! The video drivers, the system theme and the screen saver setting.
//!
//! Video groups the static functions that concern video as a whole: list the video drivers in this build and see
//! which one is running, read the system's light or dark theme, and allow or prevent the screen saver. Most of the
//! functions need the video subsystem; keep a Session or a Subsystem for it.
//!
//! Video has only static functions, so it can't be created.
//!
//! @warning    Call these functions only on the main thread.
class Video {
  public:
    //! The theme of the system UI.
    //!
    //! @see SDL_SystemTheme
    enum class SystemTheme : std::underlying_type_t<SDL_SystemTheme> {
        //! Unknown system theme.
        UNKNOWN = SDL_SYSTEM_THEME_UNKNOWN,
        //! Light colored system theme.
        LIGHT = SDL_SYSTEM_THEME_LIGHT,
        //! Dark colored system theme.
        DARK = SDL_SYSTEM_THEME_DARK,
    };

    Video() = delete;

    //! Returns the number of video drivers in this build.
    static int getNumDrivers() noexcept;

    //! Returns the name of a video driver in this build.
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the running video driver.
    static char const *getCurrentDriver() noexcept;

    //! Returns the system theme.
    static SystemTheme getSystemTheme() noexcept;

    //! Tests whether the screen saver is allowed to start.
    static bool isScreenSaverEnabled() noexcept;

    //! Allows the screen saver to start.
    static bool enableScreenSaver() noexcept;

    //! Prevents the screen saver from starting.
    static bool disableScreenSaver() noexcept;
};

} // namespace Sdlx
