#include "Keyboard.h"

#include "Memory.h"

#include <mutex>
#include <new>
#include <set>
#include <string>

namespace Sdlx
{

namespace
{

bool validScancode(SDL_Scancode scancode) noexcept
{
    return static_cast<int>(scancode) >= 0 && static_cast<int>(scancode) < static_cast<int>(SDL_SCANCODE_COUNT);
}

} // namespace

std::vector<SDL_KeyboardID> Keyboard::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetKeyboards(&count), count);
}

std::string Keyboard::getName(SDL_KeyboardID id) noexcept
{
    try
    {
        char const *name = SDL_GetKeyboardNameForID(id);
        return name != nullptr ? std::string(name) : std::string();
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

bool Keyboard::isPressed(SDL_Scancode scancode) noexcept
{
    // Sdlx indexes the state array itself
    if (!validScancode(scancode))
    {
        return SDL_InvalidParamError("scancode");
    }
    return SDL_GetKeyboardState(nullptr)[scancode];
}

bool Keyboard::setScancodeName(SDL_Scancode scancode, char const *name) noexcept
{
    // SDL checks this only with CHECK_PARAM, which SDL_DISABLE_INVALID_PARAMS compiles out, and would write past its
    // name table
    if (!validScancode(scancode))
    {
        return SDL_InvalidParamError("scancode");
    }
    if (name == nullptr)
    {
        return SDL_SetScancodeName(scancode, nullptr);
    }

    // SDL keeps the pointer for the rest of the process, so intern the name; the store is never destroyed or erased
    static std::mutex *s_mutex = new std::mutex;
    static std::set<std::string> *s_names = new std::set<std::string>;
    char const *stored = nullptr;
    {
        std::lock_guard<std::mutex> lock(*s_mutex);
        try
        {
            stored = s_names->insert(name).first->c_str();
        }
        catch (std::bad_alloc const &)
        {
            return SDL_OutOfMemory();
        }
    }
    return SDL_SetScancodeName(scancode, stored);
}

std::string Keyboard::getScancodeName(SDL_Scancode scancode) noexcept
{
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would read past its name table
    if (!validScancode(scancode))
    {
        SDL_InvalidParamError("scancode");
        return std::string();
    }
    try
    {
        return std::string(SDL_GetScancodeName(scancode));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

SDL_Scancode Keyboard::getScancodeFromName(char const *name) noexcept
{
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would pass NULL to strcasecmp
    if (name == nullptr || *name == '\0')
    {
        SDL_InvalidParamError("name");
        return SDL_SCANCODE_UNKNOWN;
    }
    return SDL_GetScancodeFromName(name);
}

std::string Keyboard::getKeyName(SDL_Keycode key) noexcept
{
    // CHECK_PARAM in SDL is compiled out by SDL_DISABLE_INVALID_PARAMS, and SDL would read past its name table
    if ((key & SDLK_SCANCODE_MASK) != 0 && (key & ~SDLK_SCANCODE_MASK) >= static_cast<Uint32>(SDL_SCANCODE_COUNT))
    {
        SDL_InvalidParamError("scancode");
        return std::string();
    }
    try
    {
        // SDL keeps the name in thread-local storage that SDL_Quit frees, so copy it
        return std::string(SDL_GetKeyName(key));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace Sdlx
