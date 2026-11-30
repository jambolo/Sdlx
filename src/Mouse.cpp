#include "Mouse.h"

#include "Callbacks.h"
#include "Take.h"

#include <mutex>
#include <new>
#include <string>
#include <utility>

namespace Sdlx
{

namespace
{

using TransformRegistration = detail::CallbackRegistration<void(Uint64, SDL_Window *, SDL_MouseID, float *, float *)>;

} // namespace

//! @return The IDs, or an empty list if there are none or on failure.
std::vector<SDL_MouseID> Mouse::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetMice(&count), count);
}

//! @param	id	The mouse ID
//! @return The name, or "" if the ID is unknown (SDL_GetError has the reason).
std::string Mouse::getName(SDL_MouseID id) noexcept
{
    try
    {
        char const *name = SDL_GetMouseNameForID(id);
        return name != nullptr ? std::string(name) : std::string();
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details An empty function clears the transform.
//!
//! @param	transform	The transform, or an empty function to clear it
//! @return false on failure; call SDL_GetError for the reason.
//! @note	SDL refuses a transform (and clearing one) while relative mode is active; the refused callable is released
//!         and the current one is kept. SDL forgets the transform when video initializes or quits, and Sdlx keeps the
//!         callable until the next call.
bool Mouse::setRelativeTransform(TransformFunction transform) noexcept
{
    static std::mutex *s_mutex = new std::mutex;
    static TransformRegistration *s_registration = new TransformRegistration;
    std::lock_guard<std::mutex> lock(*s_mutex);
    if (!transform)
    {
        if (!SDL_SetRelativeMouseTransform(nullptr, nullptr))
        {
            return false;
        }
        s_registration->unregister();
        return true;
    }
    TransformRegistration registration(std::move(transform));
    if (!registration)
    {
        return false;
    }
    if (!SDL_SetRelativeMouseTransform(TransformRegistration::trampoline, registration.userdata()))
    {
        return false;
    }
    *s_registration = std::move(registration);
    return true;
}

} // namespace Sdlx
