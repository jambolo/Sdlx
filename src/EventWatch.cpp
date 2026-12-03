#include "EventWatch.h"

#include "Callbacks.h"

#include <new>
#include <utility>

namespace Sdlx {

namespace {

using Registration = detail::CallbackRegistration<bool(SDL_Event *)>;

} // namespace

//! @details The callable sees every event added to the queue from now until this EventWatch ends (see the class
//! description).
//!
//! On failure (an empty function, out of memory, or a failure to add the watch), the EventWatch is empty; call
//! SDL_GetError for the reason.
//!
//! @param function The callable, which runs on the thread that adds the event
EventWatch::EventWatch(Function function) noexcept {
    if (!function) {
        SDL_InvalidParamError("function");
        return;
    }

    try {
        registration_ = Registration([function = std::move(function)](SDL_Event *event) {
            function(Event(*event));
            return true;
        });
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return;
    }

    if (!registration_) {
        return;
    }

    if (!SDL_AddEventWatch(Registration::trampoline, registration_.get())) {
        registration_.reset(); // Unregisters the callable
    }
}

//! @details This EventWatch's own registration ends first, as with reset. Then it takes over the registration of
//! other, which becomes empty.
//!
//! @param other The EventWatch to move from
//! @return This EventWatch.
EventWatch &EventWatch::operator=(EventWatch &&other) noexcept {
    if (this != &other) {
        reset();
        registration_ = std::move(other.registration_);
    }
    return *this;
}

//! @details The registration ends, as with reset.
EventWatch::~EventWatch() { reset(); }

//! @details The callable is not called again, and the EventWatch becomes empty. If another thread is delivering an
//! event to the watches, reset waits until that is done, so the callable is not running on another thread when it
//! returns. It may be called from inside the callable. It does nothing if the EventWatch is empty.
void EventWatch::reset() noexcept {
    if (registration_) {
        SDL_RemoveEventWatch(Registration::trampoline, registration_.get());
        registration_.reset(); // Unregisters the callable
    }
}

} // namespace Sdlx
