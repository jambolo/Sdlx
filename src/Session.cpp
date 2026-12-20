#include "Session.h"

#include "Callbacks.h"
#include "Lifetime.h"

#include <new>
#include <string>
#include <utility>

namespace Sdlx {

//! @details Call it on the main thread. The subsystems stay initialized until the Session is destroyed, or until SDL
//! quits some other way. Subsystems that a subsystem depends on are initialized too (events for video, for example).
//!
//! On failure, the Session is empty; call SDL_GetError for the reason.
//!
//! @param flags The subsystem flags (InitFlags::AUDIO, InitFlags::VIDEO, InitFlags::JOYSTICK, InitFlags::HAPTIC,
//!                 InitFlags::GAMEPAD, InitFlags::EVENTS, InitFlags::SENSOR, InitFlags::CAMERA); no flags, the
//!                 default, initializes no subsystem
//! @see SDL_Init
Session::Session(InitFlags flags) noexcept {
    std::uint64_t session = detail::currentSession();
    if (session == 0) {
        return;
    }
    if (!SDL_Init(static_cast<SDL_InitFlags>(flags))) {
        return;
    }
    session_ = session;
}

//! @details Every subsystem quits, and every Sdlx object becomes empty. It does nothing if the Session is empty, for
//! example because SDL has already quit since it was made.
//! @see SDL_Quit
Session::~Session() {
    if (!detail::isCurrentSession(session_)) {
        return;
    }
    detail::runPendingPreDestroySteps();
    SDL_Quit();
    detail::runDeferredReleases();
}

//! @details A Session is empty if its constructor failed, or if SDL has quit since it was made (because another
//! Session was destroyed, an Application ended or SDL_Quit was called).
//! @return true if the Session is active.
Session::operator bool() const noexcept { return detail::isCurrentSession(session_); }

//! @details The metadata is erased when SDL quits, so it is best set before the Session is constructed.
//!
//! @param name The application name, or nullptr to clear it
//! @param version The application version, or nullptr to clear it
//! @param identifier The application identifier, or nullptr to clear it
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_SetAppMetadata
bool Session::setAppMetadata(char const *name, char const *version, char const *identifier) noexcept {
    return SDL_SetAppMetadata(name, version, identifier);
}

//! @details The metadata is erased when SDL quits, so it is best set before the Session is constructed. The names are
//! the SDL_PROP_APP_METADATA_*_STRING constants.
//!
//! @param name The property name; nullptr fails with an invalid-parameter error
//! @param value The new value, or nullptr to clear it
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_SetAppMetadataProperty
bool Session::setAppMetadataProperty(char const *name, char const *value) noexcept {
    if (name == nullptr) {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetAppMetadataProperty(name, value);
}

//! @details The names are the SDL_PROP_APP_METADATA_*_STRING constants.
//!
//! @param name The property name; nullptr fails with an invalid-parameter error
//! @return The value, or the property's default if it is not set; an empty string if it is not set and has no default,
//!         if the name is unknown, or on failure.
//! @see SDL_GetAppMetadataProperty
std::string Session::getAppMetadataProperty(char const *name) noexcept {
    if (name == nullptr) {
        SDL_InvalidParamError("name");
        return std::string();
    }
    try {
        char const *value = SDL_GetAppMetadataProperty(name);
        return value != nullptr ? std::string(value) : std::string();
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The main thread is the thread that initialized video, or else the one that initialized events, or else the
//! thread SDL recorded as the main thread. An Application's init, iterate and quit run on it. It can be called from any
//! thread.
//! @return true if the calling thread is the main thread.
//! @see SDL_IsMainThread
bool Session::isMainThread() noexcept { return SDL_IsMainThread(); }

//! @details Other threads use it for work that must be done on the main thread. The function runs at once, on the
//! calling thread, when it is called from the main thread or when events are not initialized. Otherwise it runs on the
//! main thread the next time that thread pumps events.
//!
//! With waitComplete, runOnMainThread blocks until the function has run, so the function can use the caller's local
//! variables:
//!
//! @code{.cpp}
//! // On a worker thread:
//! bool done = false;
//! if (!Session::runOnMainThread([&] { done = window.setTitle("Loaded"); }, true))
//! {
//!     SDL_Log("Couldn't run on the main thread: %s", SDL_GetError());
//! }
//! @endcode
//!
//! If events quit first, it returns false and the function is destroyed without being called. Without waitComplete,
//! runOnMainThread returns at once; a function still queued when events quit is never called and is not destroyed (it
//! leaks).
//!
//! @warning A function that throws terminates the program.
//!
//! @param callback The function to run; an empty function fails with an invalid-parameter error
//! @param waitComplete true to wait until the function has run
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_RunOnMainThread
bool Session::runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept {
    detail::OneShotCallback<void()> record(std::move(callback));
    if (!record) {
        return false;
    }
    bool ok = SDL_RunOnMainThread(detail::OneShotCallback<void()>::trampoline, record.userdata(), waitComplete);
    if (ok) {
        record.release();
    }
    return ok;
}

} // namespace Sdlx
