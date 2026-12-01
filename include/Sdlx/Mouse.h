// The mouse: devices, focus, button state and position, global warp, capture and the relative motion transform.
#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string>
#include <vector>

namespace Sdlx {

//! The mouse: devices, focus, button state and position, global warp, capture and the relative motion transform.
//!
//! A static-only class of mouse functions. Device lists and names are copies. The focus window is borrowed.
//! getRelativeState resets the accumulated motion.
//!
//! @warning    Call these functions on the main thread.
//! @note       The dummy video driver supports neither capture nor warpGlobal; they fail with
//!             "That operation is not supported".
//! @see SDL_mouse.h
class Mouse {
  public:
    //! The relative motion transform: called with the event timestamp, the raw window pointer, the mouse ID and the
    //! motion to change through x and y.
    //!
    //! @note   The callable runs on the thread that pumps events (it may run at realtime priority, so keep it
    //!         short). A callable that throws terminates the program.
    using TransformFunction =
        std::function<void(Uint64 timestamp, SDL_Window *window, SDL_MouseID mouseID, float *x, float *y)>;

    //! Not constructible: all members are static.
    Mouse() = delete;

    //! Returns true if a mouse is connected.
    //!
    //! @return Whether a mouse is connected.
    //! @see SDL_HasMouse
    static bool isConnected() noexcept { return SDL_HasMouse(); }

    //! Returns the IDs of the connected mice.
    //!
    //! @see SDL_GetMice
    [[nodiscard]] static std::vector<SDL_MouseID> getAll() noexcept;

    //! Returns a copy of the name of a mouse.
    //!
    //! @see SDL_GetMouseNameForID
    static std::string getName(SDL_MouseID id) noexcept;

    //! Returns the window that has mouse focus, as a borrowed Window.
    //!
    //! @return The window; it is empty if no window has focus.
    //! @see SDL_GetMouseFocus
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetMouseFocus()); }

    //! Returns the button state and the position relative to the focus window.
    //!
    //! @param x Receives the x position
    //! @param y Receives the y position
    //! @return The button state, as a mask of SDL_BUTTON_MASK values.
    //! @see SDL_GetMouseState
    static SDL_MouseButtonFlags getState(float &x, float &y) noexcept { return SDL_GetMouseState(&x, &y); }

    //! Returns the button state and the position relative to the desktop.
    //!
    //! @param x Receives the x position
    //! @param y Receives the y position
    //! @return The button state, as a mask of SDL_BUTTON_MASK values.
    //! @see SDL_GetGlobalMouseState
    static SDL_MouseButtonFlags getGlobalState(float &x, float &y) noexcept { return SDL_GetGlobalMouseState(&x, &y); }

    //! Returns the button state and the motion since the last call.
    //!
    //! This resets the accumulated motion.
    //!
    //! @param x Receives the x motion
    //! @param y Receives the y motion
    //! @return The button state, as a mask of SDL_BUTTON_MASK values.
    //! @see SDL_GetRelativeMouseState
    static SDL_MouseButtonFlags getRelativeState(float &x, float &y) noexcept {
        return SDL_GetRelativeMouseState(&x, &y);
    }

    //! Moves the mouse to a position on the desktop.
    //!
    //! @param x The x position
    //! @param y The y position
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note The dummy video driver does not support this.
    //! @see SDL_WarpMouseGlobal
    static bool warpGlobal(float x, float y) noexcept { return SDL_WarpMouseGlobal(x, y); }

    //! Captures or releases the mouse.
    //!
    //! @param enabled True to capture the mouse, false to release it
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note The dummy video driver does not support this.
    //! @see SDL_CaptureMouse
    static bool capture(bool enabled) noexcept { return SDL_CaptureMouse(enabled); }

    //! Sets the relative motion transform.
    //!
    //! @see SDL_SetRelativeMouseTransform
    static bool setRelativeTransform(TransformFunction transform) noexcept;
};

} // namespace Sdlx
