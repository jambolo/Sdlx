// A display, identified by its display ID.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

//! A monitor connected to the computer.
//!
//! A Display identifies a monitor by its display ID. Get one from getAll, getPrimary, forPoint or forRect, or from
//! Window::getDisplay, then read the display's name, bounds, orientation, content scale, properties and display modes.
//! Most functions need the video subsystem.
//!
//! A Display is a small value that owns nothing: copies are cheap and independent, and destroying one has no effect
//! on the display.
//!
//! A display ID is never reused. Once the display is gone (unplugged, or the video subsystem has quit), the functions
//! of its Display fail. operator bool tests only for a nonzero ID; it does not tell whether the display is still
//! connected.
//!
//! Functions report failure with false or an empty or zero result; call SDL_GetError for the reason.
//!
//! @warning Call these functions only on the main thread.
//! @see SDL_DisplayID
class Display {
  public:
    //! The orientation of a display.
    //!
    //! @see SDL_DisplayOrientation
    enum class Orientation : std::underlying_type_t<SDL_DisplayOrientation> {
        //! The display orientation can't be determined.
        UNKNOWN = SDL_ORIENTATION_UNKNOWN,
        //! The display is in landscape mode, with the right side up, relative to portrait mode.
        LANDSCAPE = SDL_ORIENTATION_LANDSCAPE,
        //! The display is in landscape mode, with the left side up, relative to portrait mode.
        LANDSCAPE_FLIPPED = SDL_ORIENTATION_LANDSCAPE_FLIPPED,
        //! The display is in portrait mode.
        PORTRAIT = SDL_ORIENTATION_PORTRAIT,
        //! The display is in portrait mode, upside down.
        PORTRAIT_FLIPPED = SDL_ORIENTATION_PORTRAIT_FLIPPED,
    };

    constexpr Display() noexcept = default;

    //! Creates a Display from a display ID.
    //!
    //! The ID is not checked; a Display with an ID that names no display fails when it is used.
    //!
    //! @param id The display ID; 0 for none
    constexpr explicit Display(SDL_DisplayID id) noexcept : id_(id) {}

    //! Returns every connected display.
    [[nodiscard]] static std::vector<Display> getAll() noexcept;

    //! Returns the primary display.
    //!
    //! The primary display is the first one that getAll returns.
    //!
    //! @return The primary display, or an empty Display if the video subsystem isn't initialized or no display is
    //!         connected.
    //! @see SDL_GetPrimaryDisplay
    [[nodiscard]] static Display getPrimary() noexcept { return Display(SDL_GetPrimaryDisplay()); }

    //! Returns the display that contains a point.
    //!
    //! If no display contains the point, the display closest to it is returned.
    //!
    //! @param point The point, in screen coordinates
    //! @return The display that contains the point or is closest to it; an empty Display on failure.
    //! @see SDL_GetDisplayForPoint
    [[nodiscard]] static Display forPoint(SDL_Point const &point) noexcept {
        return Display(SDL_GetDisplayForPoint(&point));
    }

    //! Returns the display that contains the center of a rectangle.
    //!
    //! If no display contains the center, the display closest to it is returned.
    //!
    //! @param rect The rectangle, in screen coordinates
    //! @return The display that contains the center of the rectangle or is closest to it; an empty Display on
    //!         failure.
    //! @see SDL_GetDisplayForRect
    [[nodiscard]] static Display forRect(SDL_Rect const &rect) noexcept {
        return Display(SDL_GetDisplayForRect(&rect));
    }

    //! Returns the display ID.
    //!
    //! The ID can be passed to SDL functions that take an SDL_DisplayID.
    //!
    //! @return The display ID; 0 for none.
    constexpr SDL_DisplayID get() const noexcept { return id_; }

    //! Tests whether the Display has a nonzero ID.
    //!
    //! It does not tell whether the display is still connected.
    //!
    //! @return true if the ID is nonzero.
    constexpr explicit operator bool() const noexcept { return id_ != 0; }

    //! Tests whether two Displays have the same ID.
    //!
    //! Two Displays are equal when they identify the same display, or when both are empty.
    //!
    //! @param a The first Display
    //! @param b The second Display
    //! @return true if both have the same ID.
    friend constexpr bool operator==(Display a, Display b) noexcept { return a.id_ == b.id_; }

    //! Tests whether two Displays have different IDs.
    //!
    //! This is the opposite of operator==.
    //!
    //! @param a The first Display
    //! @param b The second Display
    //! @return true if the IDs differ.
    friend constexpr bool operator!=(Display a, Display b) noexcept { return a.id_ != b.id_; }

    //! Returns the display's name.
    std::string getName() const noexcept;

    //! Gets the desktop area of the display.
    //!
    //! The area is in screen coordinates. The primary display is often at (0, 0), but the position depends on how the
    //! displays are arranged.
    //!
    //! @param rect Receives the bounds; unchanged on failure
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetDisplayBounds
    bool getBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayBounds(get(), &rect); }

    //! Gets the part of the desktop area that windows can use.
    //!
    //! This is the area that getBounds returns, less the parts the system reserves, such as menu bars and docks. It is
    //! a good limit for the size of a window that isn't fullscreen. The area is in screen coordinates.
    //!
    //! @param rect Receives the usable bounds; unchanged on failure
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetDisplayUsableBounds
    bool getUsableBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayUsableBounds(get(), &rect); }

    //! Returns the natural orientation of the display.
    //!
    //! The natural orientation is the one the display has when it is not rotated.
    //!
    //! @return The orientation, or Display::Orientation::UNKNOWN on failure.
    //! @see SDL_GetNaturalDisplayOrientation
    Orientation getNaturalOrientation() const noexcept {
        return static_cast<Orientation>(SDL_GetNaturalDisplayOrientation(get()));
    }

    //! Returns the current orientation of the display.
    //!
    //! The orientation changes when the display is rotated.
    //!
    //! @return The orientation, or Display::Orientation::UNKNOWN if it isn't available.
    //! @see SDL_GetCurrentDisplayOrientation
    Orientation getCurrentOrientation() const noexcept {
        return static_cast<Orientation>(SDL_GetCurrentDisplayOrientation(get()));
    }

    //! Returns the content scale of the display.
    //!
    //! The content scale is how much larger than normal the user expects content to be on this display, set by its
    //! DPI settings: 2.0f means user interface elements should be twice as large. For a window that already exists,
    //! Window::getDisplayScale is the better measure, because a window's scale can differ from its display's.
    //!
    //! @return The content scale, or 0.0f on failure.
    //! @see SDL_GetDisplayContentScale
    float getContentScale() const noexcept { return SDL_GetDisplayContentScale(get()); }

    //! Returns the display's properties.
    //!
    //! The properties belong to the display: the returned Properties never destroys them, and they are destroyed with
    //! the display.
    //!
    //! @return The display's properties; an empty Properties on failure.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(InitFlags::VIDEO);
    //! for (Display const &display : Display::getAll())
    //! {
    //!     if (display.getProperties().getBoolean(SDL_PROP_DISPLAY_HDR_ENABLED_BOOLEAN))
    //!     {
    //!         SDL_Log("Display with ID %" SDL_PRIu32 " has HDR enabled.", display.get());
    //!     }
    //!     else
    //!     {
    //!         SDL_Log("Display with ID %" SDL_PRIu32 " does not have HDR enabled.", display.get());
    //!     }
    //! }
    //! @endcode
    //! @see SDL_GetDisplayProperties
    Properties getProperties() const noexcept { return Properties::borrow(SDL_GetDisplayProperties(get())); }

    //! Gets the desktop display mode.
    bool getDesktopMode(SDL_DisplayMode &mode) const noexcept;

    //! Gets the current display mode.
    bool getCurrentMode(SDL_DisplayMode &mode) const noexcept;

    //! Returns the fullscreen display modes.
    std::vector<SDL_DisplayMode> getFullscreenModes() const noexcept;

    //! Finds the fullscreen display mode closest to a requested one.
    bool getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                  SDL_DisplayMode &closest) const noexcept;

  private:
    SDL_DisplayID id_ = 0; // The display ID; 0 for none.
};

} // namespace Sdlx
