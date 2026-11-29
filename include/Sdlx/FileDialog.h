// Native file dialogs: open file, save file and open folder, with the result delivered to a callable.
#pragma once
#include "Window.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string>
#include <vector>

namespace Sdlx
{

//! Static access to SDL's native file dialogs.
//!
//! Every dialog is asynchronous: the function returns at once and the result is delivered to a callable.
//! The callable runs exactly once when a function returned true, and may run on any thread: on the calling thread
//! before the function returns when SDL fails early, on Windows on a thread SDL creates, on Linux possibly from the
//! event loop (an application that does not use SDL events must call SDL_PumpEvents). Read SDL_GetError() inside the
//! callable for a FAILED result. A callable that throws terminates the program.
//! @warning Call the functions on the main thread; this class does not enforce it. If SDL accepts a request and
//! never calls back (for example the process exits with the dialog open), the internal record and the callable leak
//! deliberately rather than risk a call into freed memory. Not every platform honors the parent window, the filters,
//! the default location or allow-many.
class FileDialog
{
  public:
    FileDialog() = delete;

    //! A file type filter.
    struct Filter
    {
        std::string name;    //!< The name shown to the user, e.g. "Images".
        std::string pattern; //!< The extensions without "*." prefix separated by ';' (e.g. "png;jpg"), or "*".
    };

    //! The outcome of a dialog.
    enum class Status
    {
        CHOSEN,    //!< The user chose one or more paths.
        CANCELLED, //!< The user chose nothing.
        FAILED     //!< The dialog failed; SDL_GetError() inside the callable has the reason.
    };

    //! The result delivered to the callable.
    struct Result
    {
        Status status = Status::FAILED; //!< How the dialog ended.
        std::vector<std::string> paths; //!< The chosen UTF-8 paths; non-empty only for CHOSEN.
        int filter = -1;                //!< The index of the selected filter, or -1.
    };

    //! Receives the result of a dialog.
    using Callback = std::function<void(Result result)>;

    //! The options of show().
    struct Options
    {
        std::vector<Filter> filters; //!< The filters; ignored by SDL for SDL_FILEDIALOG_OPENFOLDER (still validated).
        std::string defaultLocation; //!< The initial folder or file; empty for the platform default.
        bool allowMany = false;      //!< Allows choosing several paths; ignored by SDL for SDL_FILEDIALOG_SAVEFILE.
        std::string title;           //!< The dialog title; empty for the platform default.
        std::string accept;          //!< The label of the accept button; empty for the platform default.
        std::string cancel;          //!< The label of the cancel button; empty for the platform default.
    };

    //! Shows an open-file dialog.
    //!
    //! If this returns false the callable is not called and is destroyed before the function returns.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param filters The file type filters; each pattern is validated.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @param allowMany Allows choosing several files.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    static bool openFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows an open-file dialog attached to a parent window.
    //! @param parent The parent window; it must not be empty.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param filters The file type filters; each pattern is validated.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @param allowMany Allows choosing several files.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    //! @warning The parent window must stay alive until the callable runs: SDL keeps the raw window pointer on its
    //! dialog thread and Sdlx cannot enforce it.
    static bool openFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows a save-file dialog.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param filters The file type filters; each pattern is validated.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    static bool saveFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;

    //! Shows a save-file dialog attached to a parent window.
    //! @param parent The parent window; it must not be empty.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param filters The file type filters; each pattern is validated.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    //! @warning The parent window must stay alive until the callable runs: SDL keeps the raw window pointer on its
    //! dialog thread and Sdlx cannot enforce it.
    static bool saveFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;

    //! Shows an open-folder dialog.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @param allowMany Allows choosing several folders.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    static bool openFolder(Callback callback, std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows an open-folder dialog attached to a parent window.
    //! @param parent The parent window; it must not be empty.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param defaultLocation The initial location; empty for the platform default.
    //! @param allowMany Allows choosing several folders.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    //! @warning The parent window must stay alive until the callable runs: SDL keeps the raw window pointer on its
    //! dialog thread and Sdlx cannot enforce it.
    static bool openFolder(Window const &parent, Callback callback, std::string const &defaultLocation = {},
                           bool allowMany = false) noexcept;

    //! Shows a dialog of the given type with all options (SDL_ShowFileDialogWithProperties).
    //! @param type SDL_FILEDIALOG_OPENFILE, SDL_FILEDIALOG_SAVEFILE or SDL_FILEDIALOG_OPENFOLDER.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param options The options; pass {} for the defaults.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    static bool show(SDL_FileDialogType type, Callback callback, Options const &options) noexcept;

    //! Shows a dialog of the given type with all options, attached to a parent window.
    //! @param type SDL_FILEDIALOG_OPENFILE, SDL_FILEDIALOG_SAVEFILE or SDL_FILEDIALOG_OPENFOLDER.
    //! @param parent The parent window; it must not be empty.
    //! @param callback The callable that receives the result; it must not be empty.
    //! @param options The options; pass {} for the defaults.
    //! @return true if SDL took the request (the callable runs exactly once); false if Sdlx refused it before
    //! calling SDL (see SDL_GetError).
    //! @warning The parent window must stay alive until the callable runs: SDL keeps the raw window pointer on its
    //! dialog thread and Sdlx cannot enforce it.
    static bool show(SDL_FileDialogType type, Window const &parent, Callback callback, Options const &options) noexcept;
};

} // namespace Sdlx
