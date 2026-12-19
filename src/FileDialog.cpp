#include "FileDialog.h"

#include "Callbacks.h"

#include <climits>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace Sdlx {

namespace {

using Record = detail::OneShotCallback<void(const char *const *, int)>;

// What the SDL callback needs, kept alive until it runs
struct Request {
    FileDialog::Callback callback;
    std::vector<FileDialog::Filter> filters;
    std::vector<SDL_DialogFileFilter> sdlFilters;
};

bool isPatternChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' ||
           c == '-';
}

// Returns nullptr if the pattern is valid, else SDL's message for the first defect
char const *patternError(std::string const &pattern) {
    if (pattern == "*") {
        return nullptr;
    }
    char const *const empty = "Empty pattern not allowed";
    if (pattern.empty()) {
        return empty;
    }
    char previous = 0;
    for (size_t i = 0; i < pattern.size(); ++i) {
        char c = pattern[i];
        if (c == ';') {
            if (i == 0 || previous == ';') {
                return empty;
            }
        } else if (!isPatternChar(c)) {
            return "Invalid character in pattern (Only [a-zA-Z0-9_.-] allowed, or a single *)";
        }
        previous = c;
    }
    return previous == ';' ? empty : nullptr;
}

// Converts SDL's answer to a Result and hands it to the user's callable
void deliver(Request &request, const char *const *filelist, int filter) {
    FileDialog::Result result;
    result.filter = filter;
    if (filelist == nullptr) {
        result.status = FileDialog::Status::FAILED;
    } else if (filelist[0] == nullptr) {
        result.status = FileDialog::Status::CANCELLED;
    } else {
        try {
            for (const char *const *p = filelist; *p != nullptr; ++p) {
                result.paths.emplace_back(*p);
            }
            result.status = FileDialog::Status::CHOSEN;
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            result.paths.clear();
            result.status = FileDialog::Status::FAILED;
        }
    }
    request.callback(std::move(result));
}

// The shared implementation; options is non-null only for show
bool start(FileDialog::Type type, Window const *parent, FileDialog::Callback callback,
           std::vector<FileDialog::Filter> const &filters, std::string const &defaultLocation, bool allowMany,
           FileDialog::Options const *options) noexcept {
    if (!callback) {
        return SDL_InvalidParamError("callback");
    }
    if (parent != nullptr && !*parent) {
        return SDL_InvalidParamError("window");
    }
    if (options != nullptr && type != FileDialog::Type::OPEN_FILE && type != FileDialog::Type::SAVE_FILE &&
        type != FileDialog::Type::OPEN_FOLDER) {
        return SDL_SetError("Unsupported file dialog type: %d", static_cast<int>(type));
    }
    if (filters.size() > static_cast<size_t>(INT_MAX)) {
        return SDL_SetError("Invalid number of filters");
    }
    for (auto const &filter : filters) {
        if (char const *message = patternError(filter.pattern)) {
            return SDL_SetError("Invalid dialog file filters: %s", message);
        }
    }

    Request *raw = nullptr;
    Record record;
    try {
        auto request = std::make_shared<Request>();
        request->callback = std::move(callback);
        request->filters = filters;
        request->sdlFilters.reserve(request->filters.size());
        for (auto const &filter : request->filters) {
            request->sdlFilters.push_back({filter.name.c_str(), filter.pattern.c_str()});
        }
        raw = request.get();
        record = Record([request](const char *const *filelist, int filter) { deliver(*request, filelist, filter); });
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    }
    if (!record) {
        return false;
    }

    SDL_Window *window = parent != nullptr ? parent->get() : nullptr;
    int count = static_cast<int>(filters.size());
    SDL_DialogFileFilter const *sdlFilters = count > 0 ? raw->sdlFilters.data() : nullptr;
    char const *location = defaultLocation.empty() ? nullptr : defaultLocation.c_str();

    SDL_PropertiesID props = 0;
    if (options != nullptr) {
        props = SDL_CreateProperties();
        if (props == 0) {
            return false;
        }
        if (count > 0) {
            SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER,
                                   const_cast<SDL_DialogFileFilter *>(sdlFilters));
            SDL_SetNumberProperty(props, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, count);
        }
        if (window != nullptr) {
            SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, window);
        }
        if (location != nullptr) {
            SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_LOCATION_STRING, location);
        }
        SDL_SetBooleanProperty(props, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, allowMany);
        if (!options->title.empty()) {
            SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_TITLE_STRING, options->title.c_str());
        }
        if (!options->accept.empty()) {
            SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_ACCEPT_STRING, options->accept.c_str());
        }
        if (!options->cancel.empty()) {
            SDL_SetStringProperty(props, SDL_PROP_FILE_DIALOG_CANCEL_STRING, options->cancel.c_str());
        }
    }

    // From here the record belongs to SDL (it is deleted by the trampoline after the single call); if SDL never
    // calls back, it leaks deliberately rather than risk a call into freed memory
    void *userdata = record.release();
    if (options != nullptr) {
        SDL_ShowFileDialogWithProperties(static_cast<SDL_FileDialogType>(type), Record::trampoline, userdata, props);
        SDL_DestroyProperties(props);
    } else if (type == FileDialog::Type::OPEN_FILE) {
        SDL_ShowOpenFileDialog(Record::trampoline, userdata, window, sdlFilters, count, location, allowMany);
    } else if (type == FileDialog::Type::SAVE_FILE) {
        SDL_ShowSaveFileDialog(Record::trampoline, userdata, window, sdlFilters, count, location);
    } else {
        SDL_ShowOpenFolderDialog(Record::trampoline, userdata, window, location, allowMany);
    }
    return true;
}

} // namespace

//! @details The function returns at once; the callback receives the files chosen (see Callback for when and on
//! which thread). The arguments are copied, so they can be destroyed when the function returns. Depending on the
//! platform, the user may be able to enter the path of a file that doesn't exist yet. If the function returns false,
//! the callback is destroyed without being called.
//!
//! @param callback The function that receives the result; must not be empty
//! @param filters The types of file to list; empty to list every file
//! @param defaultLocation The folder or file the dialog starts at; empty for the platform's default
//! @param allowMany true to let the user choose several files
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
bool FileDialog::openFile(Callback callback, std::vector<Filter> const &filters, std::string const &defaultLocation,
                          bool allowMany) noexcept {
    return start(FileDialog::Type::OPEN_FILE, nullptr, std::move(callback), filters, defaultLocation, allowMany,
                 nullptr);
}

//! @details Works like the openFile that takes no parent, but the dialog is modal for the parent window, where the
//! platform supports it.
//!
//! @param parent The parent window; must not be empty
//! @param callback The function that receives the result; must not be empty
//! @param filters The types of file to list; empty to list every file
//! @param defaultLocation The folder or file the dialog starts at; empty for the platform's default
//! @param allowMany true to let the user choose several files
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
//! @warning The parent window must not be destroyed until the callback has run.
bool FileDialog::openFile(Window const &parent, Callback callback, std::vector<Filter> const &filters,
                          std::string const &defaultLocation, bool allowMany) noexcept {
    return start(FileDialog::Type::OPEN_FILE, &parent, std::move(callback), filters, defaultLocation, allowMany,
                 nullptr);
}

//! @details The function returns at once; the callback receives the file chosen (see Callback for when and on which
//! thread). The file may not exist yet. The arguments are copied, so they can be destroyed when the function
//! returns. If the function returns false, the callback is destroyed without being called.
//!
//! @param callback The function that receives the result; must not be empty
//! @param filters The types of file to list; empty to list every file
//! @param defaultLocation The folder or file the dialog starts at; empty for the platform's default
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
bool FileDialog::saveFile(Callback callback, std::vector<Filter> const &filters,
                          std::string const &defaultLocation) noexcept {
    return start(FileDialog::Type::SAVE_FILE, nullptr, std::move(callback), filters, defaultLocation, false, nullptr);
}

//! @details Works like the saveFile that takes no parent, but the dialog is modal for the parent window, where the
//! platform supports it.
//!
//! @param parent The parent window; must not be empty
//! @param callback The function that receives the result; must not be empty
//! @param filters The types of file to list; empty to list every file
//! @param defaultLocation The folder or file the dialog starts at; empty for the platform's default
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
//! @warning The parent window must not be destroyed until the callback has run.
bool FileDialog::saveFile(Window const &parent, Callback callback, std::vector<Filter> const &filters,
                          std::string const &defaultLocation) noexcept {
    return start(FileDialog::Type::SAVE_FILE, &parent, std::move(callback), filters, defaultLocation, false, nullptr);
}

//! @details The function returns at once; the callback receives the folders chosen (see Callback for when and on
//! which thread). The arguments are copied, so they can be destroyed when the function returns. If the function
//! returns false, the callback is destroyed without being called.
//!
//! @param callback The function that receives the result; must not be empty
//! @param defaultLocation The folder the dialog starts at; empty for the platform's default
//! @param allowMany true to let the user choose several folders
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
bool FileDialog::openFolder(Callback callback, std::string const &defaultLocation, bool allowMany) noexcept {
    static std::vector<Filter> const none;
    return start(FileDialog::Type::OPEN_FOLDER, nullptr, std::move(callback), none, defaultLocation, allowMany,
                 nullptr);
}

//! @details Works like the openFolder that takes no parent, but the dialog is modal for the parent window, where the
//! platform supports it.
//!
//! @param parent The parent window; must not be empty
//! @param callback The function that receives the result; must not be empty
//! @param defaultLocation The folder the dialog starts at; empty for the platform's default
//! @param allowMany true to let the user choose several folders
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
//! @warning The parent window must not be destroyed until the callback has run.
bool FileDialog::openFolder(Window const &parent, Callback callback, std::string const &defaultLocation,
                            bool allowMany) noexcept {
    static std::vector<Filter> const none;
    return start(FileDialog::Type::OPEN_FOLDER, &parent, std::move(callback), none, defaultLocation, allowMany,
                 nullptr);
}

//! @details Besides what openFile, saveFile and openFolder take, the options can set the dialog's title and the
//! labels of its buttons. The function returns at once; the callback receives the paths chosen (see Callback for
//! when and on which thread). The options are copied, so they can be destroyed when the function returns. If the
//! function returns false, the callback is destroyed without being called.
//!
//! @param type FileDialog::Type::OPEN_FILE, FileDialog::Type::SAVE_FILE or FileDialog::Type::OPEN_FOLDER; any other
//!             value makes the function fail
//! @param callback The function that receives the result; must not be empty
//! @param options The options; `{}` for the defaults
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
bool FileDialog::show(FileDialog::Type type, Callback callback, Options const &options) noexcept {
    return start(type, nullptr, std::move(callback), options.filters, options.defaultLocation, options.allowMany,
                 &options);
}

//! @details Works like the show that takes no parent, but the dialog is modal for the parent window, where the
//! platform supports it.
//!
//! @param type FileDialog::Type::OPEN_FILE, FileDialog::Type::SAVE_FILE or FileDialog::Type::OPEN_FOLDER; any other
//!             value makes the function fail
//! @param parent The parent window; must not be empty
//! @param callback The function that receives the result; must not be empty
//! @param options The options; `{}` for the defaults
//! @return true if the dialog was started, and the callback will be called once; false on failure (call SDL_GetError
//!         for the reason).
//! @warning The parent window must not be destroyed until the callback has run.
bool FileDialog::show(FileDialog::Type type, Window const &parent, Callback callback, Options const &options) noexcept {
    return start(type, &parent, std::move(callback), options.filters, options.defaultLocation, options.allowMany,
                 &options);
}

} // namespace Sdlx
