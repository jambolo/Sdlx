// The mouse: devices, focus, button state and position, global warp, capture and the relative motion transform.
#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string>
#include <vector>

namespace Sdlx
{

//! The mouse: devices, focus, button state and position, global warp, capture and the relative motion transform.
//
//! A static-only class that wraps SDL_mouse.h. Device lists and names are copies. The focus window is borrowed.
//! getRelativeState resets the accumulated motion.
//!
//! @warning    Call these functions on the main thread, as SDL requires.
//! @note       The dummy video driver supports neither capture nor warpGlobal; they fail with
//!             "That operation is not supported".

class Mouse
{
  public:
    //! The relative motion transform: called with the event timestamp, SDL's raw window pointer, the mouse ID and
    //! the motion to change through x and y.
    //!
    //! @note   The callable runs on the thread that pumps events (it may run at realtime priority, so keep it
    //!         short). A callable that throws terminates the program.
    using TransformFunction = std::function<void(Uint64 timestamp, SDL_Window *window, SDL_MouseID mouseID, float *x, float *y)>;

    //! Not constructible: all members are static.
    Mouse() = delete;

    //! Returns true if a mouse is connected.
    static bool isConnected() noexcept { return SDL_HasMouse(); }

    //! Returns the IDs of the connected mice, or an empty list if none or on failure.
    [[nodiscard]] static std::vector<SDL_MouseID> getAll() noexcept;

    //! Returns a copy of the name of a mouse, or "" if the ID is unknown (SDL_GetError has the reason).
    //!
    //! @param	id	The mouse ID
    static std::string getName(SDL_MouseID id) noexcept;

    //! Returns the window that has mouse focus, as a borrowed Window; it is empty if no window has focus.
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetMouseFocus()); }

    //! Returns the button state and the position relative to the focus window.
    //!
    //! @param	x	Receives the x position
    //! @param	y	Receives the y position
    static SDL_MouseButtonFlags getState(float &x, float &y) noexcept { return SDL_GetMouseState(&x, &y); }

    //! Returns the button state and the position relative to the desktop.
    //!
    //! @param	x	Receives the x position
    //! @param	y	Receives the y position
    static SDL_MouseButtonFlags getGlobalState(float &x, float &y) noexcept { return SDL_GetGlobalMouseState(&x, &y); }

    //! Returns the button state and the motion since the last call, and resets the accumulated motion.
    //!
    //! @param	x	Receives the x motion
    //! @param	y	Receives the y motion
    static SDL_MouseButtonFlags getRelativeState(float &x, float &y) noexcept { return SDL_GetRelativeMouseState(&x, &y); }

    //! Moves the mouse to a position on the desktop; returns false on failure (SDL_GetError has the reason).
    //!
    //! @param	x	The x position
    //! @param	y	The y position
    //! @note	The dummy video driver does not support this.
    static bool warpGlobal(float x, float y) noexcept { return SDL_WarpMouseGlobal(x, y); }

    //! Captures or releases the mouse; returns false on failure (SDL_GetError has the reason).
    //!
    //! @param	enabled	True to capture the mouse, false to release it
    //! @note	The dummy video driver does not support this.
    static bool capture(bool enabled) noexcept { return SDL_CaptureMouse(enabled); }

    //! Sets the relative motion transform; an empty function clears it. Returns false on failure.
    //!
    //! @param	transform	The transform, or an empty function to clear it
    //! @note	SDL refuses a transform (and clearing one) while relative mode is active; the refused callable is
    //!         released and the current one is kept. SDL forgets the transform when video initializes or quits, and
    //!         Sdlx keeps the callable until the next call.
    static bool setRelativeTransform(TransformFunction transform) noexcept;
};

} // namespace Sdlx
