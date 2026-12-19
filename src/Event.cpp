#include "Event.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <new>
#include <string>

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
//! @param timeout The longest time to wait, in whole milliseconds, or a negative time to wait indefinitely. A time
//!                longer than SDL can count (about 24.8 days) is shortened to that.
//! @return true if there was an event; false if no event arrived in time, or on failure. If false, this Event is
//!         unchanged.
//! @note   This pumps events first, which frees the strings of the last event returned (see the class warning).
bool Event::waitTimeout(std::chrono::milliseconds timeout) {
    // SDL takes a signed 32-bit count, in which any negative value waits indefinitely
    constexpr std::int32_t LONGEST = std::numeric_limits<std::int32_t>::max();
    std::int32_t timeoutMs = -1;
    if (timeout >= std::chrono::milliseconds::zero()) {
        timeoutMs = timeout.count() > static_cast<std::chrono::milliseconds::rep>(LONGEST)
                        ? LONGEST
                        : static_cast<std::int32_t>(timeout.count());
    }
    SDL_Event event;
    if (!SDL_WaitEventTimeout(&event, timeoutMs)) {
        return false;
    }
    event_ = event;
    return true;
}

//! @details The description names the event type and lists the event's fields. Its exact format is not guaranteed:
//! it is meant to be read by a person, not parsed. It may be called from any thread.
//!
//! @return The description, such as `SDL_EVENT_QUIT (timestamp=...)`, or an empty string on failure, including when
//! there is no memory for it (SDL_GetError then says so).
// SDL_GetEventDescription returns the length of the whole description, like snprintf, so it is called twice: once to
// get the length and once to fill the string.
std::string Event::getDescription() const noexcept {
    int const length = SDL_GetEventDescription(&event_, nullptr, 0);
    if (length <= 0) {
        return std::string();
    }
    try {
        std::string description(static_cast<std::size_t>(length) + 1, '\0');
        SDL_GetEventDescription(&event_, description.data(), length + 1);
        description.resize(static_cast<std::size_t>(length));
        return description;
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace Sdlx
