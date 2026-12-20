// The mouse: devices, focus, button state and position, global warp, capture and the relative motion transform.
#pragma once

#include "Enums.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Sdlx {

//! The mouse.
//!
//! Mouse lists the connected mice and reads the mouse state: the button state and the position, relative to the
//! window with mouse focus or to the desktop, and the motion since the last call. It can also move the mouse to a
//! position on the desktop, capture the mouse so that its events keep coming while it is outside the window, and
//! change how relative motion is scaled. Window has the functions that concern one window, such as grabbing the
//! mouse, relative mouse mode and moving the mouse within the window; Cursor sets the cursor's image.
//!
//! All members are static, and Mouse can't be constructed. Lists and names are returned as copies. Functions report
//! failure with false or an empty result; call SDL_GetError for the reason.
//!
//! @warning    Call these functions on the main thread.
//! @note       The dummy video driver supports neither capture nor warpGlobal; they fail.
//! @see SDL_mouse.h
class Mouse {
  public:
    //! A set of mouse buttons.
    //!
    //! @see SDL_MouseButtonFlags
    enum class ButtonFlags : SDL_MouseButtonFlags {
        //! The left button.
        LEFT = SDL_BUTTON_LMASK,
        //! The middle button.
        MIDDLE = SDL_BUTTON_MMASK,
        //! The right button.
        RIGHT = SDL_BUTTON_RMASK,
        //! The first extra button.
        X1 = SDL_BUTTON_X1MASK,
        //! The second extra button.
        X2 = SDL_BUTTON_X2MASK,
    };

    //! A function that changes relative mouse motion.
    //!
    //! While relative mouse mode is on (Window::setRelativeMouseMode), the transform is called for each relative
    //! motion, with the time of the motion (on the clock of Event::timestamp), the window it is addressed to, the
    //! mouse it comes from, and the motion, which it changes through x and y. It replaces the system and speed scaling
    //! of relative motion. The window pointer is the raw SDL_Window, which the transform must not destroy.
    //!
    //! @warning    The transform may run on a thread other than the main thread, at realtime priority. Keep it short,
    //!             and synchronize anything it shares beyond x and y.
    //! @note       A transform that throws terminates the program.
    //! @see SDL_MouseMotionTransformCallback
    using TransformFunction = std::function<void(std::chrono::nanoseconds timestamp, SDL_Window *window,
                                                 SDL_MouseID mouseID, float *x, float *y)>;

    Mouse() = delete;

    //! Tests whether a mouse is connected.
    //!
    //! @return true if a mouse is connected.
    //! @see SDL_HasMouse
    static bool isConnected() noexcept { return SDL_HasMouse(); }

    //! Returns the IDs of the connected mice.
    //!
    //! @see SDL_GetMice
    [[nodiscard]] static std::vector<SDL_MouseID> getAll() noexcept;

    //! Returns the name of a mouse.
    //!
    //! @see SDL_GetMouseNameForID
    static std::string getName(SDL_MouseID id) noexcept;

    //! Returns the window that has mouse focus.
    //!
    //! The Window does not own the window: it never destroys it, and it becomes empty when the window is destroyed.
    //!
    //! @return The window; empty if no window has mouse focus.
    //! @see SDL_GetMouseFocus
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetMouseFocus()); }

    //! Returns the button state and the position of the mouse in the focus window.
    //!
    //! The position is relative to the top-left corner of the window that has mouse focus. The state is the one as of
    //! the last time events were pumped.
    //!
    //! @param x Receives the x position
    //! @param y Receives the y position
    //! @return The buttons that are pressed.
    //! @see SDL_GetMouseState
    static ButtonFlags getState(float &x, float &y) noexcept {
        return static_cast<ButtonFlags>(SDL_GetMouseState(&x, &y));
    }

    //! Returns the button state and the position of the mouse on the desktop.
    //!
    //! The state is read from the system now, not from the last event, so it is more expensive than getState and can
    //! differ from it.
    //!
    //! @param x Receives the x position
    //! @param y Receives the y position
    //! @return The buttons that are pressed.
    //! @see SDL_GetGlobalMouseState
    static ButtonFlags getGlobalState(float &x, float &y) noexcept {
        return static_cast<ButtonFlags>(SDL_GetGlobalMouseState(&x, &y));
    }

    //! Returns the button state and the motion since the last call.
    //!
    //! The motion is the sum of the motion processed since the last call (or since events were initialized), and
    //! this call resets it to zero.
    //!
    //! @param x Receives the x motion
    //! @param y Receives the y motion
    //! @return The buttons that are pressed.
    //! @see SDL_GetRelativeMouseState
    static ButtonFlags getRelativeState(float &x, float &y) noexcept {
        return static_cast<ButtonFlags>(SDL_GetRelativeMouseState(&x, &y));
    }

    //! Moves the mouse to a position on the desktop.
    //!
    //! Use Window::warpMouse to move it to a position in a window.
    //!
    //! @param x The x position
    //! @param y The y position
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note The dummy video driver does not support this.
    //! @see SDL_WarpMouseGlobal
    static bool warpGlobal(float x, float y) noexcept { return SDL_WarpMouseGlobal(x, y); }

    //! Captures or releases the mouse.
    //!
    //! While the mouse is captured, the foreground window receives all mouse events, even when the mouse is outside
    //! it, with positions that can be outside the window. Capture it only briefly, for example while a drag lasts:
    //! it can keep other windows from receiving mouse input. The capture ends if the window loses focus.
    //!
    //! @param enabled true to capture the mouse, false to release it
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note The dummy video driver does not support this.
    //! @see SDL_CaptureMouse
    static bool capture(bool enabled) noexcept { return SDL_CaptureMouse(enabled); }

    //! Sets the function that changes relative mouse motion.
    //!
    //! @see SDL_SetRelativeMouseTransform
    static bool setRelativeTransform(TransformFunction transform) noexcept;
};

//! Lets Mouse::ButtonFlags values be combined with the bitwise operators.
template <> struct IsBitmask<Mouse::ButtonFlags> : std::true_type {};

} // namespace Sdlx
