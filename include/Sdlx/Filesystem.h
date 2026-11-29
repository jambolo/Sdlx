// Platform paths: the application's base and preference directories, user folders, and directory globbing.
#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <vector>

namespace Sdlx
{

//! Platform paths: the application's base and preference directories, user folders, and directory globbing.
//
//! A static-only class that wraps the path functions of SDL_filesystem.h. Failures return "" or an empty list; call
//! SDL_GetError for the reason.
//!
//! For file operations (create, enumerate, remove, rename, copy, path info, current directory) use std::filesystem.

class Filesystem
{
  public:
    //! Not constructible: all members are static.
    Filesystem() = delete;

    //! Returns the directory the application runs from, or "" on failure (SDL_GetError has the reason).
    //!
    //! The result ends with a path separator. SDL keeps the string it returns and SDL_Quit frees it, which is why a
    //! copy is returned.
    static std::string getBasePath() noexcept;

    //! Returns the writable preference directory for an application, or "" on failure.
    //!
    //! SDL creates the directory (and the organization level) if it is missing. The location is
    //! APPDATA/org/app/ on Windows and $XDG_DATA_HOME/org/app/ or $HOME/.local/share/org/app/ on Linux. The result
    //! ends with a path separator.
    //!
    //! @param	org	The organization name, or nullptr for no organization level
    //! @param	app	The application name; nullptr is refused
    //! @return The directory path, or "" on failure
    static std::string getPrefPath(char const *org, char const *app) noexcept;

    //! Returns the path of a user folder, or "" on failure.
    //!
    //! SDL keeps the string it returns and SDL_Quit frees it, which is why a copy is returned.
    //!
    //! @param	folder	The folder; a value outside SDL_FOLDER_HOME to SDL_FOLDER_VIDEOS is refused
    //! @return The folder path, or "" on failure
    static std::string getUserFolder(SDL_Folder folder) noexcept;

    //! Returns the entries of a directory that match a pattern.
    //!
    //! The pattern may contain the wildcards * and ?, which never match /. A / separates subdirectories in the
    //! results. A null pattern matches everything, recursively.
    //!
    //! @param	path	The directory to search; nullptr is refused
    //! @param	pattern	The pattern, or nullptr for everything
    //! @param	flags	0 or SDL_GLOB_CASEINSENSITIVE
    //! @return The matches; empty on failure (check SDL_GetError) or when nothing matches
    [[nodiscard]] static std::vector<std::string> globDirectory(char const *path, char const *pattern = nullptr,
                                                                SDL_GlobFlags flags = 0) noexcept;
};

} // namespace Sdlx
