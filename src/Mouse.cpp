#include "Mouse.h"

#include "Callbacks.h"
#include "Take.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <new>
#include <string>
#include <utility>

namespace Sdlx {

namespace {

using TransformRegistration =
    detail::CallbackRegistration<void(std::uint64_t, SDL_Window *, SDL_MouseID, float *, float *)>;

} // namespace

//! @details The IDs can be passed to getName, and identify the mouse in mouse events.
//!
//! @return The IDs; empty if there are none or on failure.
std::vector<SDL_MouseID> Mouse::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetMice(&count), count);
}

//! @details The name is empty if the mouse has none.
//!
//! @param id The mouse ID, as returned by getAll
//! @return The name; empty if the mouse has none or on failure, such as an unknown ID.
std::string Mouse::getName(SDL_MouseID id) noexcept {
    try {
        char const *name = SDL_GetMouseNameForID(id);
        return name != nullptr ? std::string(name) : std::string();
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The transform changes the relative motion that is reported while relative mouse mode is on, in place of
//! the system and speed scaling (see TransformFunction for the thread it runs on). An empty function removes the
//! transform. Set it before turning relative mode on:
//!
//! @code{.cpp}
//! Mouse::setRelativeTransform([](std::chrono::nanoseconds, SDL_Window *, SDL_MouseID, float *x, float *y) {
//!     *x *= 0.5f;
//!     *y *= 0.5f;
//! });
//! window.setRelativeMouseMode(true);
//! @endcode
//!
//! While relative mode is on, setting or removing a transform fails: the transform passed is destroyed and the
//! current one stays. The transform stops being used when the video subsystem is initialized or quits, but it is
//! kept, with anything it captures, until the next call to setRelativeTransform.
//!
//! @param transform The transform, or an empty function to remove it
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Mouse::setRelativeTransform(TransformFunction transform) noexcept {
    static std::mutex *s_mutex = new std::mutex;
    static TransformRegistration *s_registration = new TransformRegistration;
    std::lock_guard<std::mutex> lock(*s_mutex);
    if (!transform) {
        if (!SDL_SetRelativeMouseTransform(nullptr, nullptr)) {
            return false;
        }
        s_registration->unregister();
        return true;
    }
    // SDL gives the time as a count of nanoseconds
    TransformRegistration registration;
    try {
        registration = TransformRegistration([fn = std::move(transform)](std::uint64_t timestamp, SDL_Window *window,
                                                                         SDL_MouseID mouseID, float *x, float *y) {
            fn(std::chrono::nanoseconds(static_cast<std::chrono::nanoseconds::rep>(timestamp)), window, mouseID, x, y);
        });
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    if (!registration) {
        return false;
    }
    if (!SDL_SetRelativeMouseTransform(TransformRegistration::trampoline, registration.userdata())) {
        return false;
    }
    *s_registration = std::move(registration);
    return true;
}

} // namespace Sdlx
