// A display, identified by its SDL display ID.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx
{

//! A display (monitor), held as an SDL_DisplayID by value.
//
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

    //! Returns every connected display; empty without video or on failure.
    [[nodiscard]] static std::vector<Display> getAll() noexcept;

    //! Returns the primary display, or an empty Display without video.
    [[nodiscard]] static Display getPrimary() noexcept { return Display(SDL_GetPrimaryDisplay()); }

    //! Returns the display containing the point, otherwise the closest one; an empty Display on failure.
    //! @param	point	The point.
    [[nodiscard]] static Display forPoint(SDL_Point const &point) noexcept { return Display(SDL_GetDisplayForPoint(&point)); }

    //! Returns the display containing the center of the rectangle, otherwise the closest one; an empty Display on
    //! failure.
    //! @param	rect	The rectangle.
    [[nodiscard]] static Display forRect(SDL_Rect const &rect) noexcept { return Display(SDL_GetDisplayForRect(&rect)); }

    //! Returns the display ID; 0 for none.
    constexpr SDL_DisplayID get() const noexcept { return id_; }

    //! Returns true if the ID is nonzero. It does not say whether the display is live.
    constexpr explicit operator bool() const noexcept { return id_ != 0; }

    //! Returns true if both have the same ID.
    //! @param	a	The first Display.
    //! @param	b	The second Display.
    friend constexpr bool operator==(Display a, Display b) noexcept { return a.id_ == b.id_; }

    //! Returns true if the IDs differ.
    //! @param	a	The first Display.
    //! @param	b	The second Display.
    friend constexpr bool operator!=(Display a, Display b) noexcept { return a.id_ != b.id_; }

    //! Returns a copy of the display's name, or "" on failure.
    std::string getName() const noexcept;

    //! Gets the bounds of the display in screen coordinates.
    //! @param	rect	Receives the bounds; untouched on failure.
    //! @return True on success, false on failure.
    bool getBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayBounds(get(), &rect); }

    //! Gets the usable bounds of the display, excluding areas such as menu bars and docks.
    //! @param	rect	Receives the usable bounds; untouched on failure.
    //! @return True on success, false on failure.
    bool getUsableBounds(SDL_Rect &rect) const noexcept { return SDL_GetDisplayUsableBounds(get(), &rect); }

    //! Returns the natural orientation of the display, or SDL_ORIENTATION_UNKNOWN on failure.
    SDL_DisplayOrientation getNaturalOrientation() const noexcept { return SDL_GetNaturalDisplayOrientation(get()); }

    //! Returns the current orientation of the display, or SDL_ORIENTATION_UNKNOWN on failure.
    SDL_DisplayOrientation getCurrentOrientation() const noexcept { return SDL_GetCurrentDisplayOrientation(get()); }

    //! Returns the content scale of the display, or 0.0f on failure.
    float getContentScale() const noexcept { return SDL_GetDisplayContentScale(get()); }

    //! Returns the display's properties, or an empty Properties on failure. The Properties is borrowed: it never
    //! destroys the set, SDL destroys it with the display.
    Properties getProperties() const noexcept { return Properties::borrow(SDL_GetDisplayProperties(get())); }

    //! Gets a copy of the desktop display mode.
    //! @note The copy's internal pointer stays valid only while the display exists.
    //! @param	mode	Receives the mode on success; unchanged on failure.
    //! @return True on success, false on failure.
    bool getDesktopMode(SDL_DisplayMode &mode) const noexcept;

    //! Gets a copy of the current display mode.
    //! @note The copy's internal pointer stays valid only while the display exists.
    //! @param	mode	Receives the mode on success; unchanged on failure.
    //! @return True on success, false on failure.
    bool getCurrentMode(SDL_DisplayMode &mode) const noexcept;

    //! Returns copies of the fullscreen display modes, largest first; empty on failure or when the driver lists none
    //! (the dummy driver lists none).
    std::vector<SDL_DisplayMode> getFullscreenModes() const noexcept;

    //! Finds the closest fullscreen display mode to the requested one.
    //! @note SDL zeroes closest before it looks, and fails with "Couldn't find any matching video modes" when nothing
    //!       fits.
    //! @param	width					The requested width.
    //! @param	height					The requested height.
    //! @param	refreshRate				The requested refresh rate; 0 for the desktop's.
    //! @param	includeHighDensityModes	True to include high pixel density modes.
    //! @param	closest					Receives the closest mode on success.
    //! @return True on success, false on failure.
    bool getClosestFullscreenMode(int width, int height, float refreshRate, bool includeHighDensityModes,
                                  SDL_DisplayMode &closest) const noexcept;

  private:
    SDL_DisplayID id_ = 0; //!< The display ID; 0 for none.
};

} // namespace Sdlx
