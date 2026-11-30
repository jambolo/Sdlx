// A display, identified by its SDL display ID.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx
{

//! A display (monitor), held as an SDL_DisplayID by value.
//!
//! A Display is trivially copyable. SDL owns displays and rejects a stale ID (the error is "Invalid display"), and IDs
//! are never reused, so a Display needs no observation and fails cleanly once its display is gone (unplugged, or video
//! quit). The explicit operator bool reports a nonzero ID, not a live display. Most functions need the video
//! subsystem.
//!
//! @warning Call these functions only on the main thread, as SDL requires.
class Display
{
  public:
    //! Creates an empty Display (ID 0).
    constexpr Display() noexcept = default;

    //! Creates a Display from an SDL display ID.
    //! @param	id	The display ID; 0 for none.
    constexpr explicit Display(SDL_DisplayID id) noexcept : id_(id) {}

    //! Returns every connected display.
    [[nodiscard]] static std::vector<Display> getAll() noexcept;

    //! Returns the primary display (wraps SDL_GetPrimaryDisplay).
    //! @return The primary display, or an empty Display without video.
    [[nodiscard]] static Display getPrimary() noexcept { return Display(SDL_GetPrimaryDisplay()); }

    //! Returns the display containing a point (wraps SDL_GetDisplayForPoint).
    //! @param	point	The point.
    //! @return The display containing the point, otherwise the closest one; an empty Display on failure.
    [[nodiscard]] static Display forPoint(SDL_Point const &point) noexcept { return Display(SDL_GetDisplayForPoint(&point)); }

    //! Returns the display containing the center of a rectangle (wraps SDL_GetDisplayForRect).
    //! @param	rect	The rectangle.
    //! @return The display containing the center of the rectangle, otherwise the closest one; an empty Display on
    //!         failure.
    [[nodiscard]] static Display forRect(SDL_Rect const &rect) noexcept { return Display(SDL_GetDisplayForRect(&rect)); }

    //! Returns the display ID.
    //! @return The display ID; 0 for none.
    constexpr SDL_DisplayID get() const noexcept { return id_; }

    //! Returns true if the ID is nonzero.
    //! @return True if the ID is nonzero.
    //! @note It does not say whether the display is live.
    constexpr explicit operator bool() const noexcept { return id_ != 0; }

    //! Returns true if both have the same ID.
    //! @param	a	The first Display.
    //! @param	b	The second Display.
    //! @return True if both have the same ID.
    friend constexpr bool operator==(Display a, Display b) noexcept { return a.id_ == b.id_; }

    //! Returns true if the IDs differ.
    //! @param	a	The first Display.
    //! @param	b	The second Display.
    //! @return True if the IDs differ.
    friend constexpr bool operator!=(Display a, Display b) noexcept { return a.id_ != b.id_; }

    //! Returns a copy of the display's name.
    std::string getName() const noexcept;

    //! Gets the bounds of the display in screen coordinates (wraps SDL_GetDisplayBounds).
    //! @param	rect	Receives the bounds; untouched on failure.
    //! @return True on success, false on failure.
    bool getBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayBounds(get(), &rect); }

    //! Gets the usable bounds of the display, excluding areas such as menu bars and docks (wraps
    //! SDL_GetDisplayUsableBounds).
    //! @param	rect	Receives the usable bounds; untouched on failure.
    //! @return True on success, false on failure.
    bool getUsableBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayUsableBounds(get(), &rect); }

    //! Returns the natural orientation of the display (wraps SDL_GetNaturalDisplayOrientation).
    //! @return The orientation, or SDL_ORIENTATION_UNKNOWN on failure.
    SDL_DisplayOrientation getNaturalOrientation() const noexcept { return SDL_GetNaturalDisplayOrientation(get()); }

    //! Returns the current orientation of the display (wraps SDL_GetCurrentDisplayOrientation).
    //! @return The orientation, or SDL_ORIENTATION_UNKNOWN on failure.
    SDL_DisplayOrientation getCurrentOrientation() const noexcept { return SDL_GetCurrentDisplayOrientation(get()); }

    //! Returns the content scale of the display (wraps SDL_GetDisplayContentScale).
    //! @return The content scale, or 0.0f on failure.
    float getContentScale() const noexcept { return SDL_GetDisplayContentScale(get()); }

    //! Returns the display's properties (wraps SDL_GetDisplayProperties).
    //! @return A borrowed Properties that never destroys the set, because SDL destroys it with the display; empty on
    //!         failure.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(SDL_INIT_VIDEO);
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
    Properties getProperties() const noexcept { return Properties::borrow(SDL_GetDisplayProperties(get())); }

    //! Gets a copy of the desktop display mode.
    bool getDesktopMode(SDL_DisplayMode &mode) const noexcept;

    //! Gets a copy of the current display mode.
    bool getCurrentMode(SDL_DisplayMode &mode) const noexcept;

    //! Returns copies of the fullscreen display modes.
    std::vector<SDL_DisplayMode> getFullscreenModes() const noexcept;

    //! Finds the closest fullscreen display mode to the requested one.
    bool getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                  SDL_DisplayMode &closest) const noexcept;

  private:
    SDL_DisplayID id_ = 0; // The display ID; 0 for none.
};

} // namespace Sdlx
