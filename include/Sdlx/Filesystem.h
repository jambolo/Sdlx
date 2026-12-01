// Platform paths: the application's base and preference directories, user folders, and directory globbing.
#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx
{

//! Platform paths: the application's base and preference directories, user folders, and directory globbing.
//!
//! A static-only class that wraps the path functions of SDL_filesystem.h. Failures return "" or an empty list; call
//! SDL_GetError for the reason.
//!
//! For file operations (create, enumerate, remove, rename, copy, path info, current directory) use std::filesystem.
class Filesystem
{
  public:
    //! Not constructible: all members are static.
    Filesystem() = delete;

    //! Returns the directory the application runs from, or "" on failure (wraps SDL_GetBasePath).
    static std::string getBasePath() noexcept;

    //! Returns the writable preference directory for an application, or "" on failure (wraps SDL_GetPrefPath).
    static std::string getPrefPath(char const *org, char const *app) noexcept;

    //! Returns the path of a user folder, or "" on failure (wraps SDL_GetUserFolder).
    static std::string getUserFolder(SDL_Folder folder) noexcept;

    //! Returns the entries of a directory that match a pattern (wraps SDL_GlobDirectory).
    [[nodiscard]] static std::vector<std::string> globDirectory(char const *path, char const *pattern = nullptr,
                                                                SDL_GlobFlags flags = 0) noexcept;
};

} // namespace Sdlx
