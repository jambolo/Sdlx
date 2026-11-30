#include "Session.h"

#include "Callbacks.h"
#include "Lifetime.h"

#include <new>
#include <string>
#include <utility>

namespace Sdlx
{

//! @details Wraps SDL_Init. If it fails the Session is empty and the reason stays in SDL_GetError.
//!
//! @param	flags	The subsystem flags (AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA); 0
//!                 initializes no subsystem.
Session::Session(SDL_InitFlags flags) noexcept
{
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return;
    }
    if (!SDL_Init(flags))
    {
        return;
    }
    session_ = session;
}

//! @details Wraps SDL_Quit. The pending pre-destroy steps of the wrappers run first.
Session::~Session()
{
    if (!detail::isCurrentSession(session_))
    {
        return;
    }
    detail::runPendingPreDestroySteps();
    SDL_Quit();
    detail::runDeferredReleases();
}

//! @return true if this Session is not empty and the session it began is still current.
Session::operator bool() const noexcept
{
    return detail::isCurrentSession(session_);
}

//! @details Wraps SDL_SetAppMetadata. The metadata is erased by SDL_Quit, so it is best set before the Session is
//! constructed.
//!
//! @param	name		The application name, or nullptr to clear it.
//! @param	version		The application version, or nullptr to clear it.
//! @param	identifier	The application identifier, or nullptr to clear it.
//! @return true on success, false on failure (see SDL_GetError).
bool Session::setAppMetadata(char const *name, char const *version, char const *identifier) noexcept
{
    return SDL_SetAppMetadata(name, version, identifier);
}

//! @details Wraps SDL_SetAppMetadataProperty. The metadata is erased by SDL_Quit, so it is best set before the
//! Session is constructed. Names are the SDL_PROP_APP_METADATA_*_STRING constants.
//!
//! @param	name	The property name; nullptr gives an invalid-parameter error.
//! @param	value	The new value, or nullptr to clear it.
//! @return true on success, false on failure (see SDL_GetError).
bool Session::setAppMetadataProperty(char const *name, char const *value) noexcept
{
    if (name == nullptr)
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetAppMetadataProperty(name, value);
}

//! @details Wraps SDL_GetAppMetadataProperty. Names are the SDL_PROP_APP_METADATA_*_STRING constants.
//!
//! @param	name	The property name; nullptr gives an invalid-parameter error.
//! @return The value, or an empty string if it is not set, the name is unknown, or on failure.
std::string Session::getAppMetadataProperty(char const *name) noexcept
{
    if (name == nullptr)
    {
        SDL_InvalidParamError("name");
        return std::string();
    }
    try
    {
        char const *value = SDL_GetAppMetadataProperty(name);
        return value != nullptr ? std::string(value) : std::string();
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details Wraps SDL_IsMainThread.
//!
//! @return true on the thread that initialized video or events (or the recorded main thread).
bool Session::isMainThread() noexcept
{
    return SDL_IsMainThread();
}

//! @details Wraps SDL_RunOnMainThread. The callable runs immediately on the calling thread when called from the main
//! thread or when events are not initialized. With waitComplete it returns after the call, or false if events quit
//! first (the callable is destroyed uncalled). Without, a callable still queued when events quit is discarded
//! uncalled and leaks. With waitComplete from another thread it blocks until the main thread pumps events.
//!
//! @warning A callable that throws terminates the program.
//!
//! @param	callback		The callable to run; an empty function gives an invalid-parameter error.
//! @param	waitComplete	true to wait until the callable has run.
//! @return true on success, false on failure (see SDL_GetError).
bool Session::runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept
{
    detail::OneShotCallback<void()> record(std::move(callback));
    if (!record)
    {
        return false;
    }
    bool ok = SDL_RunOnMainThread(detail::OneShotCallback<void()>::trampoline, record.userdata(), waitComplete);
    if (ok)
    {
        record.release();
    }
    return ok;
}

} // namespace Sdlx
