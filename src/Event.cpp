#include "Event.h"

#include <cstdint>

namespace Sdlx {

// SDL_PollEvent, SDL_WaitEvent and SDL_WaitEventTimeout can overwrite the event even when they return false (with
// SDL's internal SDL_EVENT_POLL_SENTINEL, for example), so they fill a temporary that is copied only on success.

//! @details It returns at once. It gathers new events from the devices first (see pump). Call it on the main thread,
//! usually in a loop that handles events until it returns false.
//!
//! @return true if there was an event. If not, this Event is unchanged.
//! @note   This pumps events first, which frees the strings of the last event returned (see the class warning).
bool Event::poll() {
    SDL_Event event;
    if (!SDL_PollEvent(&event)) {
        return false;
    }
    event_ = event;
    return true;
}

//! @details It blocks until an event arrives, gathering new events from the devices meanwhile (see pump). Call it on
//! the main thread.
//!
//! @return true if there was an event; false on failure, for example when the events subsystem isn't initialized;
//!         call SDL_GetError for the reason. On failure, this Event is unchanged.
//! @note   This pumps events first, which frees the strings of the last event returned (see the class warning).
bool Event::wait() {
    SDL_Event event;
    if (!SDL_WaitEvent(&event)) {
        return false;
    }
    event_ = event;
    return true;
}

//! @details It blocks until an event arrives or the time runs out, gathering new events from the devices meanwhile
//! (see pump). Call it on the main thread.
//!
//! @param timeoutMS The longest time to wait, in milliseconds, or a negative time to wait indefinitely
//! @return true if there was an event; false if no event arrived in time, or on failure. If false, this Event is
//!         unchanged.
//! @note   This pumps events first, which frees the strings of the last event returned (see the class warning).
bool Event::waitTimeout(std::int32_t timeoutMS) {
    SDL_Event event;
    if (!SDL_WaitEventTimeout(&event, timeoutMS)) {
        return false;
    }
    event_ = event;
    return true;
}

//! @details The description names the event type and lists the event's fields. Its exact format is not guaranteed:
//! it is meant to be read by a person, not parsed. It may be called from any thread.
//!
//! @return The description, such as `SDL_EVENT_QUIT (timestamp=...)`, or an empty string on failure.
// SDL_GetEventDescription returns the length of the whole description, like snprintf, so it is called twice: once to
// get the length and once to fill the string.
std::string Event::getDescription() const {
    int const length = SDL_GetEventDescription(&event_, nullptr, 0);
    if (length <= 0) {
        return std::string();
    }
    std::string description(static_cast<std::size_t>(length) + 1, '\0');
    SDL_GetEventDescription(&event_, description.data(), length + 1);
    description.resize(static_cast<std::size_t>(length));
    return description;
}

} // namespace Sdlx
