#include "Library.h"

#include "Lifetime.h"
#include "Memory.h"

#include <new>
#include <string>
#include <utility>

namespace Sdlx
{

Library::Library(SDL_InitFlags flags) noexcept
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

Library::~Library()
{
    if (!detail::isCurrentSession(session_))
    {
        return;
    }
    detail::runPendingPreDestroySteps();
    SDL_Quit();
    detail::runDeferredReleases();
}

Library::operator bool() const noexcept
{
    return detail::isCurrentSession(session_);
}

bool Library::setAppMetadata(char const *name, char const *version, char const *identifier) noexcept
{
    return SDL_SetAppMetadata(name, version, identifier);
}

bool Library::setAppMetadataProperty(char const *name, char const *value) noexcept
{
    if (name == nullptr)
    {
        SDL_InvalidParamError("name");
        return false;
    }
    return SDL_SetAppMetadataProperty(name, value);
}

std::string Library::getAppMetadataProperty(char const *name) noexcept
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

bool Library::isMainThread() noexcept
{
    return SDL_IsMainThread();
}

bool Library::runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept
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
