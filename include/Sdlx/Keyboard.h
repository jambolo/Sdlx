// The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx {

//! The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
//!
//! A static-only class of keyboard functions. Device lists and names are copies. Failures return "", false,
//! SDLK_UNKNOWN or SDL_SCANCODE_UNKNOWN; call SDL_GetError for the reason. Arguments that would cause a read or write
//! out of bounds (a scancode outside its range, a null name) are rejected with an error.
//!
//! @warning    Call these functions on the main thread.
//! @see SDL_keyboard.h
class Keyboard {
  public:
    //! Not constructible: all members are static.
    Keyboard() = delete;

    //! Returns true if a keyboard is connected.
    //!
    //! @return Whether a keyboard is connected.
    //! @see SDL_HasKeyboard
    static bool isConnected() noexcept { return SDL_HasKeyboard(); }

    //! Returns the IDs of the connected keyboards.
    //!
    //! @see SDL_GetKeyboards
    [[nodiscard]] static std::vector<SDL_KeyboardID> getAll() noexcept;

    //! Returns a copy of the name of a keyboard.
    //!
    //! @see SDL_GetKeyboardNameForID
    static std::string getName(SDL_KeyboardID id) noexcept;

    //! Returns the window that has keyboard focus, as a borrowed Window.
    //!
    //! @return The window; it is empty if no window has focus.
    //! @see SDL_GetKeyboardFocus
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetKeyboardFocus()); }

    //! Returns the keyboard state array: one entry per scancode, true while the key is pressed.
    //!
    //! @return The array. It belongs to SDL, has SDL_SCANCODE_COUNT entries and stays valid for the whole process.
    //! @see SDL_GetKeyboardState
    static bool const *getState() noexcept { return SDL_GetKeyboardState(nullptr); }

    //! Returns the keyboard state array and its size.
    //!
    //! @param numkeys Receives the number of entries
    //! @return The array. It belongs to SDL, has SDL_SCANCODE_COUNT entries and stays valid for the whole process.
    //! @see SDL_GetKeyboardState
    static bool const *getState(int &numkeys) noexcept { return SDL_GetKeyboardState(&numkeys); }

    //! Returns true if a key is pressed.
    //!
    //! @see SDL_GetKeyboardState
    static bool isPressed(SDL_Scancode scancode) noexcept;

    //! Releases all pressed keys, sending key-up events.
    //!
    //! @see SDL_ResetKeyboard
    static void reset() noexcept { SDL_ResetKeyboard(); }

    //! Returns the current modifier state.
    //!
    //! @return The modifiers, combined with |.
    //! @see SDL_GetModState
    static SDL_Keymod getModState() noexcept { return SDL_GetModState(); }

    //! Sets the modifier state.
    //!
    //! @param modstate The modifiers, combined with |
    //! @see SDL_SetModState
    static void setModState(SDL_Keymod modstate) noexcept { SDL_SetModState(modstate); }

    //! Returns the keycode for a scancode and modifiers.
    //!
    //! @param scancode The scancode
    //! @param modstate The modifiers
    //! @param keyEvent True for the keycode of a key event, which ignores modifiers
    //! @return The keycode, or SDLK_UNKNOWN on failure.
    //! @see SDL_GetKeyFromScancode
    static SDL_Keycode getKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modstate, bool keyEvent) noexcept {
        return SDL_GetKeyFromScancode(scancode, modstate, keyEvent);
    }

    //! Returns the scancode for a keycode.
    //!
    //! @param key The keycode
    //! @return The scancode, or SDL_SCANCODE_UNKNOWN on failure.
    //! @see SDL_GetScancodeFromKey
    static SDL_Scancode getScancodeFromKey(SDL_Keycode key) noexcept { return SDL_GetScancodeFromKey(key, nullptr); }

    //! Returns the scancode for a keycode, and the modifiers needed to type it.
    //!
    //! @param key The keycode
    //! @param modstate Receives the modifiers needed
    //! @return The scancode, or SDL_SCANCODE_UNKNOWN on failure.
    //! @see SDL_GetScancodeFromKey
    static SDL_Scancode getScancodeFromKey(SDL_Keycode key, SDL_Keymod &modstate) noexcept {
        return SDL_GetScancodeFromKey(key, &modstate);
    }

    //! Sets the name of a scancode.
    //!
    //! @see SDL_SetScancodeName
    static bool setScancodeName(SDL_Scancode scancode, char const *name) noexcept;

    //! Returns a copy of the name of a scancode.
    //!
    //! @see SDL_GetScancodeName
    static std::string getScancodeName(SDL_Scancode scancode) noexcept;

    //! Returns the scancode with a name.
    //!
    //! @see SDL_GetScancodeFromName
    static SDL_Scancode getScancodeFromName(char const *name) noexcept;

    //! Returns a copy of the name of a keycode.
    //!
    //! @see SDL_GetKeyName
    static std::string getKeyName(SDL_Keycode key) noexcept;

    //! Returns the keycode with a name.
    //!
    //! @param name The name
    //! @return The keycode, or SDLK_UNKNOWN.
    //! @see SDL_GetKeyFromName
    static SDL_Keycode getKeyFromName(char const *name) noexcept { return SDL_GetKeyFromName(name); }

    //! Returns true if the platform has screen keyboard support.
    //!
    //! @return Whether there is screen keyboard support. It is false on the dummy video driver.
    //! @see SDL_HasScreenKeyboardSupport
    static bool hasScreenKeyboardSupport() noexcept { return SDL_HasScreenKeyboardSupport(); }

    //! Returns true if the screen keyboard is shown for a window.
    //!
    //! @param window The window
    //! @return Whether the screen keyboard is shown.
    //! @see SDL_ScreenKeyboardShown
    static bool isScreenKeyboardShown(Window const &window) noexcept { return SDL_ScreenKeyboardShown(window.get()); }
};

} // namespace Sdlx
