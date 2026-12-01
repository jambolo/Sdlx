#include "Filesystem.h"

#include "Take.h"

#include <new>
#include <string>
#include <vector>

namespace Sdlx {

namespace {

// Copies a string SDL keeps, or gives "" for nullptr; on bad_alloc, sets SDL's out-of-memory error and gives "".
std::string copyOf(char const *text) noexcept {
    try {
        return text != nullptr ? std::string(text) : std::string();
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

} // namespace

//! @details The result ends with a path separator.
//!
//! @return The directory path, or "" on failure (SDL_GetError has the reason).
// SDL keeps the string it returns and SDL_Quit frees it, which is why a copy is returned.
std::string Filesystem::getBasePath() noexcept { return copyOf(SDL_GetBasePath()); }

//! @details The directory (and the organization level) is created if it is missing. The location is APPDATA/org/app/ on
//! Windows and $XDG_DATA_HOME/org/app/ or $HOME/.local/share/org/app/ on Linux. The result ends with a path separator.
//!
//! @param org The organization name, or nullptr for no organization level
//! @param app The application name; nullptr is refused
//! @return The directory path, or "" on failure
std::string Filesystem::getPrefPath(char const *org, char const *app) noexcept {
    if (app == nullptr) {
        SDL_InvalidParamError("app");
        return std::string();
    }
    return detail::takeString(SDL_GetPrefPath(org, app));
}

//! @param folder The folder; a value outside SDL_FOLDER_HOME to SDL_FOLDER_VIDEOS is refused
//! @return The folder path, or "" on failure
// SDL keeps the string it returns and SDL_Quit frees it, which is why a copy is returned.
std::string Filesystem::getUserFolder(SDL_Folder folder) noexcept {
    if (static_cast<int>(folder) < 0 || static_cast<int>(folder) >= SDL_FOLDER_COUNT) {
        SDL_InvalidParamError("folder");
        return std::string();
    }
    return copyOf(SDL_GetUserFolder(folder));
}

//! @details The pattern may contain the wildcards * and ?, which never match /. A / separates subdirectories in the
//! results. A null pattern matches everything, recursively.
//!
//! @param path The directory to search; nullptr is refused
//! @param pattern The pattern, or nullptr for everything
//! @param flags 0 or SDL_GLOB_CASEINSENSITIVE
//! @return The matches; empty on failure (check SDL_GetError) or when nothing matches
std::vector<std::string> Filesystem::globDirectory(char const *path, char const *pattern,
                                                   SDL_GlobFlags flags) noexcept {
    if (path == nullptr) {
        SDL_InvalidParamError("path");
        return {};
    }
    int count = 0;
    return detail::takeStrings(SDL_GlobDirectory(path, pattern, flags, &count), count);
}

} // namespace Sdlx
