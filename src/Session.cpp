#include "Session.h"

#include "Callbacks.h"
#include "Lifetime.h"

#include <new>
#include <string>
#include <utility>

namespace Sdlx
{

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

Session::operator bool() const noexcept
{
    return detail::isCurrentSession(session_);
}

bool Session::setAppMetadata(char const *name, char const *version, char const *identifier) noexcept
{
    return SDL_SetAppMetadata(name, version, identifier);
}

bool Session::setAppMetadataProperty(char const *name, char const *value) noexcept
{
    if (name == nullptr)
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetAppMetadataProperty(name, value);
}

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

bool Session::isMainThread() noexcept
{
    return SDL_IsMainThread();
}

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
