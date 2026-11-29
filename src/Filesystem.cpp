#include "Filesystem.h"

#include "Take.h"

#include <new>
#include <string>
#include <vector>

namespace Sdlx
{

namespace
{

std::string copyOf(char const *text) noexcept
{
    try
    {
        return text != nullptr ? std::string(text) : std::string();
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace

std::string Filesystem::getBasePath() noexcept
{
    return copyOf(SDL_GetBasePath());
}

std::string Filesystem::getPrefPath(char const *org, char const *app) noexcept
{
    if (app == nullptr)
    {
        SDL_InvalidParamError("app");
        return std::string();
    }
    return detail::takeString(SDL_GetPrefPath(org, app));
}

std::string Filesystem::getUserFolder(SDL_Folder folder) noexcept
{
    if (static_cast<int>(folder) < 0 || static_cast<int>(folder) >= SDL_FOLDER_COUNT)
    {
        SDL_InvalidParamError("folder");
        return std::string();
    }
    return copyOf(SDL_GetUserFolder(folder));
}

std::vector<std::string> Filesystem::globDirectory(char const *path, char const *pattern, SDL_GlobFlags flags) noexcept
{
    if (path == nullptr)
    {
        SDL_InvalidParamError("path");
        return {};
    }
    int count = 0;
    return detail::takeStrings(SDL_GlobDirectory(path, pattern, flags, &count), count);
}

} // namespace Sdlx
