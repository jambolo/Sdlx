#include "Keyboard.h"

#include "Take.h"

#include <cstdint>
#include <mutex>
#include <new>
#include <set>
#include <string>

namespace Sdlx {

namespace {

bool validScancode(Keyboard::Scancode scancode) noexcept {
    return static_cast<int>(scancode) >= 0 && static_cast<int>(scancode) < static_cast<int>(SDL_SCANCODE_COUNT);
}

} // namespace

//! @details The IDs can be passed to getName, and identify the keyboard in keyboard events.
//!
//! @return The IDs; empty if there are none or on failure.
std::vector<SDL_KeyboardID> Keyboard::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetKeyboards(&count), count);
}

//! @details The name is empty if the keyboard has none.
//!
//! @param id The keyboard ID, as returned by getAll
//! @return The name; empty if the keyboard has none or on failure, such as an unknown ID.
std::string Keyboard::getName(SDL_KeyboardID id) noexcept {
    try {
        char const *name = SDL_GetKeyboardNameForID(id);
        return name != nullptr ? std::string(name) : std::string();
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The state is the one getState returns, as of the last time events were pumped. A scancode outside the
//! valid range makes the call fail.
//!
//! @param scancode The scancode of the key
//! @return true if the key is pressed; false if it is not or on failure.
bool Keyboard::isPressed(Keyboard::Scancode scancode) noexcept {
    // Sdlx indexes the state array itself
    if (!validScancode(scancode)) {
        return SDL_InvalidParamError("scancode");
    }
    return SDL_GetKeyboardState(nullptr)[static_cast<int>(scancode)];
}

//! @details The name replaces the one getScancodeName returns. It is copied, so the string can be freed after the
//! call. The name stays set for the rest of the process, even after SDL_Quit. nullptr removes the name.
//!
//! @param scancode The scancode
//! @param name The name, in UTF-8, or nullptr
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Keyboard::setScancodeName(Keyboard::Scancode scancode, char const *name) noexcept {
    // SDL checks this only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out, and would write past its
    // name table
    if (!validScancode(scancode)) {
        return SDL_InvalidParamError("scancode");
    }
    if (name == nullptr) {
        return SDL_SetScancodeName(static_cast<SDL_Scancode>(scancode), nullptr);
    }

    // SDL keeps the pointer for the rest of the process, so intern the name; the store is never destroyed or erased
    static std::mutex *s_mutex = new std::mutex;
    static std::set<std::string> *s_names = new std::set<std::string>;
    char const *stored = nullptr;
    {
        std::lock_guard<std::mutex> lock(*s_mutex);
        try {
            stored = s_names->insert(name).first->c_str();
        } catch (std::bad_alloc const &) {
            return SDL_OutOfMemory();
        }
    }
    return SDL_SetScancodeName(static_cast<SDL_Scancode>(scancode), stored);
}

//! @details Names differ between platforms, some scancodes share a name and some have none, so a name is for display,
//! not for saving key bindings.
//!
//! @param scancode The scancode
//! @return The name; empty if the scancode has none or is invalid.
std::string Keyboard::getScancodeName(Keyboard::Scancode scancode) noexcept {
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would read past its name table
    if (!validScancode(scancode)) {
        SDL_InvalidParamError("scancode");
        return std::string();
    }
    try {
        return std::string(SDL_GetScancodeName(static_cast<SDL_Scancode>(scancode)));
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The name is compared, ignoring case, with the names that getScancodeName returns. A null or empty name
//! makes the call fail.
//!
//! @param name The name
//! @return The scancode, or Keyboard::Scancode::UNKNOWN if no scancode has the name.
Keyboard::Scancode Keyboard::getScancodeFromName(char const *name) noexcept {
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would pass NULL to strcasecmp
    if (name == nullptr || *name == '\0') {
        SDL_InvalidParamError("name");
        return Keyboard::Scancode::UNKNOWN;
    }
    return static_cast<Keyboard::Scancode>(SDL_GetScancodeFromName(name));
}

//! @details Letters are named in upper case. The name is empty if the key has none.
//!
//! @param key The keycode
//! @return The name; empty if the key has none or the keycode is invalid.
std::string Keyboard::getKeyName(SDL_Keycode key) noexcept {
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would read past its name table
    if ((key & SDLK_SCANCODE_MASK) != 0 &&
        (key & ~SDLK_SCANCODE_MASK) >= static_cast<std::uint32_t>(SDL_SCANCODE_COUNT)) {
        SDL_InvalidParamError("scancode");
        return std::string();
    }
    try {
        // SDL keeps the name in thread-local storage that SDL_Quit frees, so copy it
        return std::string(SDL_GetKeyName(key));
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace Sdlx
