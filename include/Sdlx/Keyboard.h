// The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx {

//! The keyboard.
//!
//! Keyboard lists the connected keyboards and reads the keyboard state: which keys are pressed, the modifier state
//! and the window that has keyboard focus. It converts between scancodes (physical key positions), keycodes (what the
//! keys mean in the current layout) and their names, and tells whether a screen keyboard is available or shown. Text
//! entry is started on a window with Window::TextInput.
//!
//! All members are static, and Keyboard can't be constructed. Lists and names are returned as copies. Functions
//! report failure with an empty string, false, SDLK_UNKNOWN or SDL_SCANCODE_UNKNOWN; call SDL_GetError for the
//! reason. An argument that is out of range, such as a scancode outside the valid range or a null name, makes the
//! function fail.
//!
//! @warning    Call these functions on the main thread.
//! @see SDL_keyboard.h
class Keyboard {
  public:
    Keyboard() = delete;

    //! Tests whether a keyboard is connected.
    //!
    //! The keyboards can be listed with getAll.
    //!
    //! @return true if a keyboard is connected.
    //! @see SDL_HasKeyboard
    static bool isConnected() noexcept { return SDL_HasKeyboard(); }

    //! Returns the IDs of the connected keyboards.
    //!
    //! @see SDL_GetKeyboards
    [[nodiscard]] static std::vector<SDL_KeyboardID> getAll() noexcept;

    //! Returns the name of a keyboard.
    //!
    //! @see SDL_GetKeyboardNameForID
    static std::string getName(SDL_KeyboardID id) noexcept;

    //! Returns the window that has keyboard focus.
    //!
    //! The Window does not own the window: it never destroys it, and it becomes empty when the window is destroyed.
    //!
    //! @return The window; empty if no window has keyboard focus.
    //! @see SDL_GetKeyboardFocus
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetKeyboardFocus()); }

    //! Returns the state of every key.
    //!
    //! The array has one entry per scancode, indexed by SDL_Scancode, which is true while the key is pressed. It is
    //! updated when events are pumped, so a key pressed and released between two pumps never shows as pressed; use key
    //! events to see every press. The array has SDL_SCANCODE_COUNT entries and stays valid for the whole process. Do
    //! not free it.
    //!
    //! @return The array.
    //! @see SDL_GetKeyboardState
    static bool const *getState() noexcept { return SDL_GetKeyboardState(nullptr); }

    //! Returns the state of every key, and the number of keys.
    //!
    //! The array is the one the other getState returns, with one entry per scancode, true while the key is pressed. It
    //! has SDL_SCANCODE_COUNT entries and stays valid for the whole process. Do not free it.
    //!
    //! @param numkeys Receives the number of entries
    //! @return The array.
    //! @see SDL_GetKeyboardState
    static bool const *getState(int &numkeys) noexcept { return SDL_GetKeyboardState(&numkeys); }

    //! Tests whether a key is pressed.
    //!
    //! @see SDL_GetKeyboardState
    static bool isPressed(SDL_Scancode scancode) noexcept;

    //! Releases every pressed key.
    //!
    //! A key-up event is sent for each key that was pressed.
    //!
    //! @see SDL_ResetKeyboard
    static void reset() noexcept { SDL_ResetKeyboard(); }

    //! Returns the modifier keys that are down.
    //!
    //! The state includes the lock keys (Caps Lock, Num Lock, Scroll Lock) that are on.
    //!
    //! @return The modifiers, as SDL_Keymod values combined with |.
    //! @see SDL_GetModState
    static SDL_Keymod getModState() noexcept { return SDL_GetModState(); }

    //! Sets the modifier state that is reported.
    //!
    //! Only the modifier state changes; the state of the keys does not.
    //!
    //! @param modstate The modifiers, as SDL_Keymod values combined with |
    //! @see SDL_SetModState
    static void setModState(SDL_Keymod modstate) noexcept { SDL_SetModState(modstate); }

    //! Returns the keycode of a scancode in the current keyboard layout.
    //!
    //! @param scancode The scancode
    //! @param modstate The modifiers to apply
    //! @param keyEvent true for the keycode that a key event would report, which ignores the modifiers apart from the
    //!                 options in SDL_HINT_KEYCODE_OPTIONS
    //! @return The keycode, or SDLK_UNKNOWN on failure.
    //! @see SDL_GetKeyFromScancode
    static SDL_Keycode getKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modstate, bool keyEvent) noexcept {
        return SDL_GetKeyFromScancode(scancode, modstate, keyEvent);
    }

    //! Returns the scancode of a keycode in the current keyboard layout.
    //!
    //! If several keys produce the keycode, the first one found is returned.
    //!
    //! @param key The keycode
    //! @return The scancode, or SDL_SCANCODE_UNKNOWN on failure.
    //! @see SDL_GetScancodeFromKey
    static SDL_Scancode getScancodeFromKey(SDL_Keycode key) noexcept { return SDL_GetScancodeFromKey(key, nullptr); }

    //! Returns the scancode of a keycode, and the modifiers needed to type it.
    //!
    //! The current keyboard layout is used. If several combinations of key and modifiers produce the keycode, the first
    //! one found is returned.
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

    //! Returns the name of a scancode.
    //!
    //! @see SDL_GetScancodeName
    static std::string getScancodeName(SDL_Scancode scancode) noexcept;

    //! Returns the scancode that has a name.
    //!
    //! @see SDL_GetScancodeFromName
    static SDL_Scancode getScancodeFromName(char const *name) noexcept;

    //! Returns the name of a keycode.
    //!
    //! @see SDL_GetKeyName
    static std::string getKeyName(SDL_Keycode key) noexcept;

    //! Returns the keycode that has a name.
    //!
    //! A name of one character names the key that produces that character. A longer name is compared, ignoring case,
    //! with the names that getKeyName returns, such as "Return".
    //!
    //! @param name The name
    //! @return The keycode, or SDLK_UNKNOWN if the name is not recognized.
    //! @see SDL_GetKeyFromName
    static SDL_Keycode getKeyFromName(char const *name) noexcept { return SDL_GetKeyFromName(name); }

    //! Tests whether the platform has a screen keyboard.
    //!
    //! On such a platform, starting text input on a window (see Window::TextInput) can show the screen keyboard.
    //!
    //! @return true if there is a screen keyboard; false on the dummy video driver.
    //! @see SDL_HasScreenKeyboardSupport
    static bool hasScreenKeyboardSupport() noexcept { return SDL_HasScreenKeyboardSupport(); }

    //! Tests whether the screen keyboard is shown for a window.
    //!
    //! @param window The window
    //! @return true if the screen keyboard is shown.
    //! @see SDL_ScreenKeyboardShown
    static bool isScreenKeyboardShown(Window const &window) noexcept { return SDL_ScreenKeyboardShown(window.get()); }
};

} // namespace Sdlx
