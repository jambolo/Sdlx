// Native file dialogs: open file, save file and open folder, with the result delivered to a callable.
#pragma once
#include "Window.h"

#include <SDL3/SDL.h>

#include <functional>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

//! The system's dialogs for choosing files and folders.
//!
//! FileDialog shows a dialog to choose files to open (openFile), a file to save to (saveFile) or folders (openFolder),
//! and show does any of them with more options. A dialog can be shown over a parent window, and can offer filters
//! that limit the files listed to some types.
//!
//! The dialogs don't block: each function returns at once, and the user's choice is passed later to a Callback, which
//! may run on another thread. See Callback for when it runs and what must stay alive until then.
//!
//! All members are static, and FileDialog can't be constructed. A function returns false, and never calls the
//! callback, if the callback is empty, the parent window is empty, or a filter's pattern is empty or malformed; call
//! SDL_GetError for the reason.
//!
//! @note Not every platform supports the parent window, the filters, the default location or choosing several paths.
//! @warning Call the functions on the main thread.
//! @see SDL_ShowOpenFileDialog, SDL_ShowSaveFileDialog, SDL_ShowOpenFolderDialog, SDL_ShowFileDialogWithProperties,
//! SDL_DialogFileCallback
class FileDialog {
  public:
    //! A kind of file dialog.
    //!
    //! @see SDL_FileDialogType
    enum class Type : std::underlying_type_t<SDL_FileDialogType> {
        //! A dialog that picks files to open.
        OPEN_FILE = SDL_FILEDIALOG_OPENFILE,
        //! A dialog that picks a file to save to.
        SAVE_FILE = SDL_FILEDIALOG_SAVEFILE,
        //! A dialog that picks folders.
        OPEN_FOLDER = SDL_FILEDIALOG_OPENFOLDER,
    };

    FileDialog() = delete;

    //! A type of file that a dialog can list.
    //!
    //! The user picks one of a dialog's filters, and the dialog lists only the files that match it. Some platforms let
    //! the user ignore the filters. The pattern lists extensions written without "*.", which may contain only letters,
    //! digits, '_', '.' and '-'; the pattern "*" matches every file.
    //!
    //! @see SDL_DialogFileFilter
    struct Filter {
        std::string name;    //!< The name shown to the user, such as "Images".
        std::string pattern; //!< The extensions, separated by ';' (such as "png;jpg"), or "*".
    };

    //! How a dialog ended.
    enum class Status {
        CHOSEN,    //!< The user chose one or more paths.
        CANCELLED, //!< The user chose nothing, or cancelled the dialog.
        FAILED     //!< The dialog failed; call SDL_GetError in the callback for the reason.
    };

    //! The result of a dialog, passed to its callback.
    struct Result {
        Status status = Status::FAILED; //!< How the dialog ended.
        std::vector<std::string> paths; //!< The paths chosen, in UTF-8; empty unless status is CHOSEN.
        int filter = -1;                //!< The index of the filter the user picked; -1 if none or unknown.
    };

    //! A function that receives the result of a dialog.
    //!
    //! When a function that shows a dialog returns true, its callback is called exactly once, with the user's choice,
    //! and destroyed afterward. It may run on any thread: on the calling thread before the function returns if the
    //! dialog fails at once, on a thread made for the dialog (on Windows), or while events are pumped (on Linux, where
    //! a program that doesn't process events must call SDL_PumpEvents). Anything the callback uses must stay valid,
    //! and be safe to use from that thread, until it runs:
    //!
    //! @code{.cpp}
    //! FileDialog::openFile(
    //!     [](FileDialog::Result result) {
    //!         if (result.status == FileDialog::Status::CHOSEN) {
    //!             SDL_Log("Chose %s", result.paths[0].c_str()); // may be on another thread
    //!         } else if (result.status == FileDialog::Status::FAILED) {
    //!             SDL_Log("The dialog failed: %s", SDL_GetError());
    //!         }
    //!     },
    //!     {{"Images", "png;jpg"}});
    //! @endcode
    //!
    //! A callback that throws terminates the program. If the callback is never called, for example because the
    //! program exits while the dialog is open, it is never destroyed.
    using Callback = std::function<void(Result result)>;

    //! The options of a dialog shown with show.
    struct Options {
        std::vector<Filter> filters; //!< The filters; checked, but not used, for FileDialog::Type::OPEN_FOLDER.
        std::string defaultLocation; //!< The folder or file the dialog starts at; empty for the platform's default.
        bool allowMany = false;      //!< Lets the user choose several paths; not used for FileDialog::Type::SAVE_FILE.
        std::string title;           //!< The title of the dialog; empty for the platform's default.
        std::string accept;          //!< The label of the accept button; empty for the platform's default.
        std::string cancel;          //!< The label of the cancel button; empty for the platform's default.
    };

    //! Shows a dialog to choose files to open.
    //!
    //! @see SDL_ShowOpenFileDialog
    static bool openFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows a dialog over a window to choose files to open.
    //!
    //! @see SDL_ShowOpenFileDialog
    static bool openFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows a dialog to choose a file to save to.
    //!
    //! @see SDL_ShowSaveFileDialog
    static bool saveFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;

    //! Shows a dialog over a window to choose a file to save to.
    //!
    //! @see SDL_ShowSaveFileDialog
    static bool saveFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;

    //! Shows a dialog to choose folders.
    //!
    //! @see SDL_ShowOpenFolderDialog
    static bool openFolder(Callback callback, std::string const &defaultLocation = {}, bool allowMany = false) noexcept;

    //! Shows a dialog over a window to choose folders.
    //!
    //! @see SDL_ShowOpenFolderDialog
    static bool openFolder(Window const &parent, Callback callback, std::string const &defaultLocation = {},
                           bool allowMany = false) noexcept;

    //! Shows a dialog of any type, with every option.
    //!
    //! @see SDL_ShowFileDialogWithProperties
    static bool show(Type type, Callback callback, Options const &options) noexcept;

    //! Shows a dialog of any type over a window, with every option.
    //!
    //! @see SDL_ShowFileDialogWithProperties
    static bool show(Type type, Window const &parent, Callback callback, Options const &options) noexcept;
};

} // namespace Sdlx
