#include "Event.h"

namespace Sdlx
{

// SDL_PollEvent, SDL_WaitEvent and SDL_WaitEventTimeout can overwrite the event even when they return false (with
// SDL's internal SDL_EVENT_POLL_SENTINEL, for example), so they fill a temporary that is copied only on success.

//! @return true if there was an event. If not, this Event is unchanged.
//! @note   This pumps events first, which frees the strings of the last event SDL returned (see the class warning).
bool Event::poll()
{
    SDL_Event event;
    if (!SDL_PollEvent(&event))
    {
        return false;
    }
    event_ = event;
    return true;
}

//! @return false on failure (for example, when the events subsystem isn't initialized); call SDL_GetError for the
//!         reason. If so, this Event is unchanged.
//! @note   This pumps events first, which frees the strings of the last event SDL returned (see the class warning).
bool Event::wait()
{
    SDL_Event event;
    if (!SDL_WaitEvent(&event))
    {
        return false;
    }
    event_ = event;
    return true;
}

//! @param	timeoutMS	The longest time to wait, in milliseconds, or a negative time to wait indefinitely
//! @return false if no event arrived in time, or on failure. If so, this Event is unchanged.
//! @note   This pumps events first, which frees the strings of the last event SDL returned (see the class warning).
bool Event::waitTimeout(Sint32 timeoutMS)
{
    SDL_Event event;
    if (!SDL_WaitEventTimeout(&event, timeoutMS))
    {
        return false;
    }
    event_ = event;
    return true;
}

//! @return The description, such as `SDL_EVENT_QUIT (timestamp=...)`, or an empty string on failure.
// SDL_GetEventDescription returns the length of the whole description, like snprintf, so it is called twice: once to
// get the length and once to fill the string.
std::string Event::getDescription() const
{
    int const length = SDL_GetEventDescription(&event_, nullptr, 0);
    if (length <= 0)
    {
        return std::string();
    }
    std::string description(static_cast<std::size_t>(length) + 1, '\0');
    SDL_GetEventDescription(&event_, description.data(), length + 1);
    description.resize(static_cast<std::size_t>(length));
    return description;
}

} // namespace Sdlx
