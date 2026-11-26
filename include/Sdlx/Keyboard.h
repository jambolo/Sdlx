// The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx
{

//! The keyboard: devices, focus, key state, modifiers, key and scancode names, and the screen keyboard.
//
//! A static-only class that wraps SDL_keyboard.h. Device lists and names are copies. Failures return "", false,
//! SDLK_UNKNOWN or SDL_SCANCODE_UNKNOWN; call SDL_GetError for the reason.
//!
//! Sdlx checks the scancode and name arguments itself, because SDL checks them only with checks that
//! SDL_DISABLE_INVALID_PARAMS compiles out, and would then read or write past its tables or pass NULL to a string
//! function.
//!
//! @warning    Call these functions on the main thread, as SDL requires.

class Keyboard
{
  public:
    //! Not constructible: all members are static.
    Keyboard() = delete;

    //! Returns true if a keyboard is connected.
    static bool isConnected() noexcept { return SDL_HasKeyboard(); }

    //! Returns the IDs of the connected keyboards, or an empty list if none or on failure.
    [[nodiscard]] static std::vector<SDL_KeyboardID> getAll() noexcept;

    //! Returns a copy of the name of a keyboard, or "" if the ID is unknown (SDL_GetError has the reason).
    //!
    //! @param	id	The keyboard ID
    static std::string getName(SDL_KeyboardID id) noexcept;

    //! Returns the window that has keyboard focus, as a borrowed Window; it is empty if no window has focus.
    [[nodiscard]] static Window getFocus() noexcept { return Window::borrow(SDL_GetKeyboardFocus()); }

    //! Returns the keyboard state array: one entry per scancode, true while the key is pressed.
    //!
    //! @note	The array belongs to SDL, has SDL_SCANCODE_COUNT entries and stays valid for the whole process.
    static bool const *getState() noexcept { return SDL_GetKeyboardState(nullptr); }

    //! Returns the keyboard state array and its size.
    //!
    //! @param	numkeys	Receives the number of entries
    //! @note	The array belongs to SDL, has SDL_SCANCODE_COUNT entries and stays valid for the whole process.
    static bool const *getState(int &numkeys) noexcept { return SDL_GetKeyboardState(&numkeys); }

    //! Returns true if a key is pressed. An invalid scancode returns false.
    //!
    //! @param	scancode	The scancode of the key
    static bool isPressed(SDL_Scancode scancode) noexcept;

    //! Releases all pressed keys, sending key-up events.
    static void reset() noexcept { SDL_ResetKeyboard(); }

    //! Returns the current modifier state.
    static SDL_Keymod getModState() noexcept { return SDL_GetModState(); }

    //! Sets the modifier state.
    //!
    //! @param	modstate	The modifiers, combined with |
    static void setModState(SDL_Keymod modstate) noexcept { SDL_SetModState(modstate); }

    //! Returns the keycode for a scancode and modifiers.
    //!
    //! @param	scancode	The scancode
    //! @param	modstate	The modifiers
    //! @param	keyEvent	True for the keycode of a key event, which ignores modifiers
    static SDL_Keycode getKeyFromScancode(SDL_Scancode scancode, SDL_Keymod modstate, bool keyEvent) noexcept { return SDL_GetKeyFromScancode(scancode, modstate, keyEvent); }

    //! Returns the scancode for a keycode.
    //!
    //! @param	key	The keycode
    static SDL_Scancode getScancodeFromKey(SDL_Keycode key) noexcept { return SDL_GetScancodeFromKey(key, nullptr); }

    //! Returns the scancode for a keycode, and the modifiers needed to type it.
    //!
    //! @param	key			The keycode
    //! @param	modstate	Receives the modifiers needed
    static SDL_Scancode getScancodeFromKey(SDL_Keycode key, SDL_Keymod &modstate) noexcept { return SDL_GetScancodeFromKey(key, &modstate); }

    //! Sets the name of a scancode. Sdlx keeps its own copy of the name for the rest of the process, because SDL
    //! keeps the pointer, even across SDL_Quit. The names persist across SDL_Quit. A nullptr name is passed to SDL.
    //!
    //! @param	scancode	The scancode
    //! @param	name		The name, in UTF-8
    static bool setScancodeName(SDL_Scancode scancode, char const *name) noexcept;

    //! Returns a copy of the name of a scancode, or "" if it is invalid or has none.
    //!
    //! @param	scancode	The scancode
    static std::string getScancodeName(SDL_Scancode scancode) noexcept;

    //! Returns the scancode with a name (case-insensitive), or SDL_SCANCODE_UNKNOWN.
    //!
    //! @param	name	The name
    static SDL_Scancode getScancodeFromName(char const *name) noexcept;

    //! Returns a copy of the name of a keycode, or "" if it is invalid.
    //!
    //! @param	key	The keycode
    static std::string getKeyName(SDL_Keycode key) noexcept;

    //! Returns the keycode with a name, or SDLK_UNKNOWN.
    //!
    //! @param	name	The name
    static SDL_Keycode getKeyFromName(char const *name) noexcept { return SDL_GetKeyFromName(name); }

    //! Returns true if the platform has screen keyboard support.
    //!
    //! @note	It is false on the dummy video driver.
    static bool hasScreenKeyboardSupport() noexcept { return SDL_HasScreenKeyboardSupport(); }

    //! Returns true if the screen keyboard is shown for a window.
    //!
    //! @param	window	The window
    static bool isScreenKeyboardShown(Window const &window) noexcept { return SDL_ScreenKeyboardShown(window.get()); }
};

} // namespace Sdlx
