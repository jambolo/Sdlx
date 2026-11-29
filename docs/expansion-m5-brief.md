# expansion-m5 — Brief

## Goal
- Wrap `SDL_messagebox.h` and `SDL_dialog.h` (SDL 3.4.20) in two new Sdlx classes, `MessageDialog` and `FileDialog`, so callers never manage button arrays, filter arrays or callback lifetimes.
- Milestone 5 (slug `dialogs`, design-reference item 2.3) of project `expansion`. Every deliverable below is required.

## Context

### Repository and build facts
- Repo root: `C:\Users\John\Projects\Sdlx` (WSL: `/mnt/c/Users/John/Projects/Sdlx`). Working branch `milestone/5-dialogs`. Facts here were read at commit `56c957a`; SDL source facts at SDL tag `release-3.4.20` (sources under `build/_deps/sdl3-src/` of the primary checkout). Line numbers are snapshots: edits shift them, so re-verify against live source before relying on one.
- Product: Sdlx, a C++17 static library (namespace `Sdlx`) of RAII and value classes over the SDL3 C API. Version `0.0.1`; public API may break.
- Layout: public headers `include/Sdlx/<Class>.h` (installed; consumers write `#include <Sdlx/X.h>`, library sources write `#include "X.h"`); sources `src/<Class>.cpp`; internal headers in `src/` (`Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`); tests `test/<Class>Test.cpp`, each `*.cpp` in `test/` globbed into its own executable `Sdlx_<filename>`, tests registered with `gtest_discover_tests` (a ctest name is `<Suite>.<Test>`), with `src/` on the tests' include path.
- `CMakeLists.txt` has three lists: `PUBLIC_HEADERS` (alphabetical-ish list of `include/Sdlx/*.h`, starts near line 140), `PRIVATE_HEADERS`, `SOURCES` (list of `src/*.cpp`, starts near line 191). A new public header MUST be added to `PUBLIC_HEADERS` and a new source to `SOURCES`. Files use CRLF line endings (`core.autocrlf=true`); keep each list one path per line, indented 4 spaces.
- Header file shape (copy from `include/Sdlx/Clipboard.h`): line 1 a `//` one-line description, line 2 `#pragma once`, then project includes (`#include "Window.h"`), then `#include <SDL3/SDL.h>`, then standard headers, then `namespace Sdlx { ... } // namespace Sdlx`.
- Test file shape (copy from `test/ClipboardTest.cpp`): line 1 `// Tests <Class>; runs headless ...`, `#include <Sdlx/<Class>.h>`, `#include <gtest/gtest.h>`, standard headers, tests in GoogleTest (`TEST`, `TEST_F`), helpers in an anonymous namespace.
- Gates (each prints its result and exits non-zero on failure):
  - Windows: `bash tools/build-and-test.sh [<build-dir>]` — configures with CI settings if needed (preset `ci`: warnings as errors, tests on, `CMAKE_VERIFY_INTERFACE_HEADER_SETS`), builds Release in parallel, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own with only `include/` on the include path), runs all tests with `ctest --output-on-failure --no-tests=error`. Default build dir is `build/` of the checkout.
  - Linux in WSL: `bash tools/check-linux.sh` (run from Git Bash) — the same under WSL Ubuntu 22.04, g++ 11.4, preset `ci-linux`, headless.
  - Coverage: `cmake -DHEADERS=SDL_dialog.h,SDL_messagebox.h -P tools/SdlCoverage.cmake` — exits 1 and prints `missing <header> <function>` for any function of those headers that is neither called (the text `name(` anywhere under `src/` or `include/Sdlx/`) nor listed in `docs/sdl-exclusions.txt`.
- Worker builds: a git worktree has no build tree. Build and test with a FRESH, SHORT build dir outside the worktree, one per step, e.g. `bash tools/build-and-test.sh ~/sb/m5-<step-id>` (long paths break the SDL3_image clone on Windows; the script reuses the primary checkout's fetched sources). The test glob has no `CONFIGURE_DEPENDS`, so an existing build dir does not see a new test file until re-configured; a fresh dir avoids that. The host has run out of memory when several builds ran at once: only one build may run at a time. A full build-and-test takes longer than 180 s: run it with a long timeout (600000 ms) or in the background.
- Single test: `ctest --test-dir <build-dir> -C Release -R '^FileDialog' --output-on-failure`, or run `<build-dir>/test/Release/Sdlx_FileDialogTest.exe --gtest_filter=Suite.Test`.
- Tools on `PATH`: `cmake` 4.4.4, `ctest`, `doxygen` 1.18.0, `git`, `wsl`. `clang-format` is NOT on PATH (it is at `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin\clang-format.exe`); formatting is a project rule (`.clang-format`, Microsoft style, 120 columns) but not a gate. Never run a formatter on any file under `docs/`.
- `docs/sdl-exclusions.txt` (CRLF): one entry per line, `excluded <entry> <reason>` or `deferred <entry> <item>`; `#` comments and blank lines ignored; the file must not contain `;`, `[` or `]`. Currently (near lines 68-70, under `# Deferred headers`) it has `deferred SDL_dialog.h      2.3` and `deferred SDL_messagebox.h  2.3`.

### SDL functions to wrap (all six; none is excluded)
| Header | Function | Wrapped by |
|---|---|---|
| `SDL_messagebox.h` | `bool SDL_ShowMessageBox(const SDL_MessageBoxData *messageboxdata, int *buttonid)` | `MessageDialog::show` |
| `SDL_messagebox.h` | `bool SDL_ShowSimpleMessageBox(SDL_MessageBoxFlags flags, const char *title, const char *message, SDL_Window *window)` | `MessageDialog::showSimple` (both overloads) |
| `SDL_dialog.h` | `void SDL_ShowOpenFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const SDL_DialogFileFilter *filters, int nfilters, const char *default_location, bool allow_many)` | `FileDialog::openFile` |
| `SDL_dialog.h` | `void SDL_ShowSaveFileDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const SDL_DialogFileFilter *filters, int nfilters, const char *default_location)` | `FileDialog::saveFile` |
| `SDL_dialog.h` | `void SDL_ShowOpenFolderDialog(SDL_DialogFileCallback callback, void *userdata, SDL_Window *window, const char *default_location, bool allow_many)` | `FileDialog::openFolder` |
| `SDL_dialog.h` | `void SDL_ShowFileDialogWithProperties(SDL_FileDialogType type, SDL_DialogFileCallback callback, void *userdata, SDL_PropertiesID props)` | `FileDialog::show` |

Each Sdlx function calls exactly the SDL function in its row (so all six count as wrapped).

### SDL facts: message box (`src/video/SDL_video.c:5975-6136`, `include/SDL3/SDL_messagebox.h`)
- Types: `SDL_MessageBoxFlags` (Uint32: `SDL_MESSAGEBOX_ERROR` 0x10, `SDL_MESSAGEBOX_WARNING` 0x20, `SDL_MESSAGEBOX_INFORMATION` 0x40, `SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT` 0x80, `SDL_MESSAGEBOX_BUTTONS_RIGHT_TO_LEFT` 0x100); `SDL_MessageBoxButtonFlags` (Uint32: `SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT` 0x1, `SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT` 0x2); `struct SDL_MessageBoxButtonData { SDL_MessageBoxButtonFlags flags; int buttonID; const char *text; }`; `struct SDL_MessageBoxColor { Uint8 r, g, b; }`; `struct SDL_MessageBoxColorScheme { SDL_MessageBoxColor colors[SDL_MESSAGEBOX_COLOR_COUNT]; }`; `struct SDL_MessageBoxData { SDL_MessageBoxFlags flags; SDL_Window *window; const char *title; const char *message; int numbuttons; const SDL_MessageBoxButtonData *buttons; const SDL_MessageBoxColorScheme *colorScheme; }`.
- `SDL_ShowMessageBox` is synchronous: it blocks until the user closes the box. All pointers in `SDL_MessageBoxData` (title, message, buttons array, button texts, color scheme) need to stay valid only for the duration of the call; SDL copies title and message at entry and keeps nothing afterwards.
- SDL's own argument checks are only `CHECK_PARAM(!messageboxdata)` → `SDL_InvalidParamError("messageboxdata")` and `CHECK_PARAM(messageboxdata->numbuttons < 0)` → `SDL_SetError("Invalid number of buttons")`. `CHECK_PARAM` is compiled out under `SDL_DISABLE_INVALID_PARAMS`. SDL checks nothing else (not the window, not the buttons pointer, not button texts).
- `buttonid` when the box closes without a button: the Windows classic box writes `-1` (`src/video/windows/SDL_windowsmessagebox.c:907-911`); the Windows task dialog writes the escape-default button's ID (0 if none, line 1066-1071); zenity and the X11 toolkit leave `*buttonid` unchanged. Hence Sdlx initializes the out value to `-1` before the call, so "closed without a button" reads as `-1` wherever the backend leaves it untouched.
- Driver selection: if the initialized video device implements `ShowMessageBox` it is used; otherwise SDL reads `SDL_HINT_VIDEO_DRIVER` AT CALL TIME and tries only the named drivers' bootstraps, or EVERY bootstrap when the hint is unset. The `dummy` and `offscreen` drivers implement no message box, so with the hint `"dummy"` in effect at call time SDL fails with `"No message system available"` without UI. With the hint unset, or with environment variable `SDL_VIDEO_DRIVER` naming a real driver (the environment beats a normal-priority hint), SDL on Windows shows a real, blocking native box. Therefore NO test may call `SDL_ShowMessageBox`/`SDL_ShowSimpleMessageBox` with arguments Sdlx accepts; the dummy hint is only a safety net.
- `SDL_ShowSimpleMessageBox` builds one button `"OK"` with both default flags and calls `SDL_ShowMessageBox`. It may be called before `SDL_Init`. Both functions should be called on the main thread (or the parent window's thread).

### SDL facts: file dialogs (`src/dialog/SDL_dialog.c`, `src/dialog/SDL_dialog_utils.c:226-266`, `src/dialog/windows/SDL_windowsdialog.c:1137-1298`, `src/dialog/unix/SDL_unixdialog.c`, `include/SDL3/SDL_dialog.h`)
- Types: `struct SDL_DialogFileFilter { const char *name; const char *pattern; }`; `typedef void (SDLCALL *SDL_DialogFileCallback)(void *userdata, const char * const *filelist, int filter)`; `enum SDL_FileDialogType { SDL_FILEDIALOG_OPENFILE, SDL_FILEDIALOG_SAVEFILE, SDL_FILEDIALOG_OPENFOLDER }`.
- Properties for `SDL_ShowFileDialogWithProperties`: `SDL_PROP_FILE_DIALOG_FILTERS_POINTER` ("SDL.filedialog.filters"), `SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER`, `SDL_PROP_FILE_DIALOG_WINDOW_POINTER`, `SDL_PROP_FILE_DIALOG_LOCATION_STRING`, `SDL_PROP_FILE_DIALOG_MANY_BOOLEAN`, `SDL_PROP_FILE_DIALOG_TITLE_STRING`, `SDL_PROP_FILE_DIALOG_ACCEPT_STRING`, `SDL_PROP_FILE_DIALOG_CANCEL_STRING`. The three simple functions build such a property set themselves and call `SDL_ShowFileDialogWithProperties`, then destroy the set; backends copy the strings before returning; the property set may be destroyed as soon as the call returns.
- The functions return `void` and are asynchronous. Callback contract: `filelist == NULL` → error (reason in `SDL_GetError()`, which is thread-local: valid inside the callback on the thread that calls it); `filelist[0] == NULL` → the user cancelled or chose nothing; otherwise a NULL-terminated array of UTF-8 paths, freed by SDL when the callback returns. `filter` is the selected filter's index, or `-1` (no filter selected, unsupported, or error).
- The filters array (and its strings) must stay valid until the callback is called (header doc). `default_location` and title/accept/cancel are copied by SDL.
- Callback thread: SDL may call back before the function returns on the calling thread (every SDL-detected error path below), on a thread SDL creates for the dialog (Windows: `SDL_Windows_ShowFileDialog` / `SDL_Windows_ShowFolderDialog`, detached), or from the event loop (Linux portal backend needs `SDL_PumpEvents`). Header: call the functions from the main thread.
- A NULL callback makes `SDL_ShowFileDialogWithProperties` return silently. Every other path calls back exactly once in the error paths that were read; platform success paths were NOT read (design-reference risk 6), so "SDL accepts and never calls back" cannot be ruled out (e.g. the process exits with a dialog open).
- Errors SDL reports synchronously, before any UI, on every platform (`SDL_dialog.c`): filters non-NULL with `nfilters` property unset → `"Set filter pointers, but didn't set number of filters (SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER)"`; invalid pattern → `"Invalid dialog file filters: <msg>"`; type not one of the three → `"Unsupported file dialog type: <int>"`; each then calls `callback(userdata, NULL, -1)`.
- SDL's pattern rule (`validate_list`): the pattern `"*"` is valid; otherwise every character must be in `[a-zA-Z0-9_.-]` or `;`, else msg `"Invalid character in pattern (Only [a-zA-Z0-9_.-] allowed, or a single *)"`; a `;` at the start, or right after another `;`, or a trailing `;`, gives msg `"Empty pattern not allowed"`. Filter names are not validated. SDL BUG: an EMPTY pattern `""` makes SDL read `list[-1]` (out of bounds) and a NULL pattern crashes `SDL_strcmp`; never pass an empty pattern to SDL, not even in a test.
- Windows backend: `ShowFileDialog` and `ShowFolderDialog` first check `SDL_GetHint(SDL_HINT_FILE_DIALOG_DRIVER) != NULL` and, if any value is set, call `SDL_SetError("File dialog driver unsupported")` and `callback(userdata, NULL, -1)` synchronously on the calling thread before creating any thread or UI (`SDL_windowsdialog.c:1180-1184`, `1238-1242`). This is the ONLY safe way for a test to reach an accepted request (Windows only). On success the backend starts a detached thread that keeps `SDL_Window *parent` raw and uses it on that thread, so the parent window must outlive the callback.
- Unix backend: `SDL_HINT_FILE_DIALOG_DRIVER` selects `portal` or `zenity`; an unknown value makes detection fail with an error, but once a backend was detected in the process it stays selected, and a hint change re-runs detection. So on Linux no test may rely on the hint to reach an accepted request; Linux tests reach only Sdlx refusals and the cross-platform validation errors above.
- `SDL_HINT_FILE_DIALOG_DRIVER` is `"SDL_FILE_DIALOG_DRIVER"`. Hints can be set before `SDL_Init`.

### Existing Sdlx code these classes use
- `Window` (`include/Sdlx/Window.h`): move-only; `explicit Window(SDL_Window *window = nullptr) noexcept` (default = empty); `Window(char const *title, int width, int height, SDL_WindowFlags flags = 0)` creates a window and holds the video subsystem; `SDL_Window *get() const noexcept` returns `nullptr` when empty OR when SDL destroyed the window (it observes); `explicit operator bool`; `SDL_WindowID getID() const` (calls `SDL_GetWindowID(get())`, which sets an error for an empty window); `static Window borrow(SDL_Window *)`; `static Window fromID(SDL_WindowID id) noexcept` returns a borrowed handle (`SDL_GetWindowFromID`; empty if no live window has that ID or video is not initialized). SDL window IDs come from a process-wide counter (`SDL_GetNextObjectID`, `src/SDL_utils.c:136-145`) and are never reused, and `SDL_GetWindowFromID` looks the ID up in the live window list (`SDL_video.c:2889-2906`).
- Existing refusal pattern for an empty or dead `Window` (`src/Window.cpp` `warpMouse`): `SDL_Window *window = get(); if (window == nullptr) return SDL_InvalidParamError("window");` — message `"Parameter 'window' is invalid"`. `SDL_InvalidParamError(x)` sets `"Parameter 'x' is invalid"` and returns `false`.
- `detail::OneShotCallback<R(Args...)>` (internal `src/Callbacks.h`, namespace `Sdlx::detail`): move-only record owning a `std::function<R(Args...)>` (`Function`). `explicit OneShotCallback(Function)` (empty function → empty record + `SDL_InvalidParamError("function")`; catches `std::bad_alloc` → `SDL_OutOfMemory()`); `void *userdata() const`; `explicit operator bool`; `void *release()` gives up the record; `static R SDLCALL trampoline(void *userdata, Args...) noexcept` takes ownership, calls the callable once and deletes the record on the calling thread; the destructor deletes an unreleased record uncalled. For an SDL function that ALWAYS calls back exactly once (even synchronously, even on failure) — as the four `SDL_Show*Dialog` functions do — `release()` the record BEFORE the SDL call (SDL may call and delete it before the call returns). A record SDL accepted but never calls leaks, deliberately (same as `Session::runOnMainThread`, `src/Session.cpp` near line 84). A callable that throws terminates the program (the trampoline is `noexcept`).
- `std::function` holds a copyable callable that it may copy or move: a callable that captures `std::string`s and an `SDL_DialogFileFilter` array pointing into them would dangle after the move (small-string buffers move). Keep the filter storage in a heap object that never moves (`std::shared_ptr<Request>` captured by the callable).

### Design: `MessageDialog` (`include/Sdlx/MessageDialog.h`, `src/MessageDialog.cpp`)
Value class (a builder), copyable and movable, stores no raw pointer; named `MessageDialog` to avoid Windows' `MessageBox` macro.
```cpp
class MessageDialog
{
  public:
    struct Button                       // one button of the box
    {
        int id = 0;                     // value show() returns when the user picks this button
        std::string text;               // UTF-8 label
        SDL_MessageBoxButtonFlags flags = 0; // SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT / _ESCAPEKEY_DEFAULT
    };
    MessageDialog() = default;
    MessageDialog(SDL_MessageBoxFlags flags, std::string title, std::string message);
    MessageDialog &setFlags(SDL_MessageBoxFlags flags);
    MessageDialog &setTitle(std::string title);
    MessageDialog &setMessage(std::string message);
    MessageDialog &addButton(int id, std::string text, SDL_MessageBoxButtonFlags flags = 0); // appends; order kept
    MessageDialog &clearButtons();
    MessageDialog &setColorScheme(SDL_MessageBoxColorScheme const &scheme);
    MessageDialog &clearColorScheme();                // system colors
    MessageDialog &setParent(Window const &parent);   // records parent's SDL_WindowID (0 for an empty Window, no SDL call) and that a parent was set
    MessageDialog &clearParent();                     // no parent
    SDL_MessageBoxFlags getFlags() const noexcept;
    std::string const &getTitle() const noexcept;
    std::string const &getMessage() const noexcept;
    std::vector<Button> const &getButtons() const noexcept;
    std::optional<SDL_MessageBoxColorScheme> const &getColorScheme() const noexcept;
    bool hasParent() const noexcept;
    SDL_WindowID getParentID() const noexcept;        // 0 when no parent or the parent was empty
    [[nodiscard]] std::optional<int> show() const noexcept;
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message) noexcept;
    static bool showSimple(SDL_MessageBoxFlags flags, std::string const &title, std::string const &message,
                           Window const &parent) noexcept;
  private:
    SDL_MessageBoxFlags flags_ = 0;
    std::string title_;
    std::string message_;
    std::vector<Button> buttons_;
    std::optional<SDL_MessageBoxColorScheme> colorScheme_;
    bool hasParent_ = false;
    SDL_WindowID parentID_ = 0;
};
```
- Parent stored as an `SDL_WindowID`, not a handle: keeps the builder copyable, and a stale ID is rejected by lookup because IDs are never reused.
- `show()` steps, in order (every refusal returns `std::nullopt` with `SDL_GetError` set, before any SDL UI call):
  1. If `hasParent_`: `Window parent = Window::fromID(parentID_)` (skip the lookup and treat as missing when `parentID_ == 0`); if `!parent` → `SDL_InvalidParamError("window")`, return `std::nullopt`.
  2. If `buttons_.size() > INT_MAX` → `SDL_SetError("Invalid number of buttons")`, return `std::nullopt`.
  3. Build a local `std::vector<SDL_MessageBoxButtonData>` (flags, id, `text.c_str()`) and a local `SDL_MessageBoxData` (`flags_`, parent `get()` or `nullptr`, `title_.c_str()`, `message_.c_str()`, button count, `data()` or `nullptr` when there are no buttons, `&*colorScheme_` or `nullptr`). Catch `std::bad_alloc` → `SDL_OutOfMemory()`, return `std::nullopt`.
  4. `int buttonId = -1; if (!SDL_ShowMessageBox(&data, &buttonId)) return std::nullopt; return buttonId;`
- `showSimple` without parent: `return SDL_ShowSimpleMessageBox(flags, title.c_str(), message.c_str(), nullptr);`. With parent: `if (!parent) return SDL_InvalidParamError("window");` (catches an empty or SDL-destroyed `Window`) then the same call with `parent.get()`.
- Doxygen must state: `show()` blocks until the box closes; returns the chosen button's ID, `-1` when the box closed without a button (where the platform reports it; give no button the ID -1 to tell them apart), `std::nullopt` on failure (`SDL_GetError`); a box with no buttons is platform-defined; call on the main thread or the parent window's thread; may be called before `SDL_Init`; with no usable message system (e.g. only the dummy video driver) it fails with "No message system available".

### Design: `FileDialog` (`include/Sdlx/FileDialog.h`, `src/FileDialog.cpp`)
Static-only class (`FileDialog() = delete;`), like `Clipboard`.
```cpp
class FileDialog
{
  public:
    FileDialog() = delete;
    struct Filter                       // one entry of the file-type list
    {
        std::string name;               // UTF-8 label, e.g. "Images"
        std::string pattern;            // "*" or extensions separated by ';', e.g. "png;jpg" (no "*." prefix)
    };
    enum class Status
    {
        CHOSEN,                         // the user chose one or more paths
        CANCELLED,                      // the user cancelled or chose nothing
        FAILED,                         // an error occurred; SDL_GetError() inside the callable has the reason
    };
    struct Result
    {
        Status status = Status::FAILED;
        std::vector<std::string> paths; // UTF-8 paths; non-empty only for CHOSEN
        int filter = -1;                // index into the filters, or -1
    };
    using Callback = std::function<void(Result result)>;
    struct Options                      // the properties form
    {
        std::vector<Filter> filters;    // ignored by SDL for SDL_FILEDIALOG_OPENFOLDER (still validated)
        std::string defaultLocation;    // folder or file to start at; empty = platform default
        bool allowMany = false;         // ignored by SDL for SDL_FILEDIALOG_SAVEFILE
        std::string title;              // empty = platform default
        std::string accept;             // label of the accept button; empty = platform default
        std::string cancel;             // label of the cancel button; empty = platform default
    };
    static bool openFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;
    static bool openFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}, bool allowMany = false) noexcept;
    static bool saveFile(Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;
    static bool saveFile(Window const &parent, Callback callback, std::vector<Filter> const &filters = {},
                         std::string const &defaultLocation = {}) noexcept;
    static bool openFolder(Callback callback, std::string const &defaultLocation = {}, bool allowMany = false) noexcept;
    static bool openFolder(Window const &parent, Callback callback, std::string const &defaultLocation = {},
                           bool allowMany = false) noexcept;
    static bool show(SDL_FileDialogType type, Callback callback, Options const &options) noexcept;
    static bool show(SDL_FileDialogType type, Window const &parent, Callback callback, Options const &options) noexcept;
};
```
- NO default argument for `Options const &options` (a nested struct with default member initializers used in a default argument inside its enclosing class fails to compile on GCC/Clang, CWG 1397). Callers pass `{}` or an `Options`.
- Return value: `false` = Sdlx refused the request before calling SDL: the callable is NOT called and is destroyed before the function returns; `SDL_GetError()` has the reason. `true` = SDL took the request: the callable is called exactly once — possibly before the function returns, on the calling thread (SDL-detected errors), or later on another thread.
- Checks, in this order, shared by all eight functions (one internal function in `src/FileDialog.cpp`'s anonymous namespace):
  1. `!callback` → `SDL_InvalidParamError("callback")` (`"Parameter 'callback' is invalid"`).
  2. Parent overloads only: `!parent` (empty, or destroyed by SDL) → `SDL_InvalidParamError("window")`.
  3. `show` only: `type` not one of `SDL_FILEDIALOG_OPENFILE`, `SDL_FILEDIALOG_SAVEFILE`, `SDL_FILEDIALOG_OPENFOLDER` → `SDL_SetError("Unsupported file dialog type: %d", (int)type)` (SDL's message).
  4. `filters.size() > INT_MAX` → `SDL_SetError("Invalid number of filters")`.
  5. Each filter pattern, checked as SDL's `validate_list` does, PLUS: an empty pattern is refused with `"Empty pattern not allowed"`, and any character outside `[a-zA-Z0-9_.-;]` (including an embedded `'\0'`) is invalid. On the first bad pattern → `SDL_SetError("Invalid dialog file filters: %s", msg)` with msg exactly `Empty pattern not allowed` or `Invalid character in pattern (Only [a-zA-Z0-9_.-] allowed, or a single *)`. Validate for every type, including `SDL_FILEDIALOG_OPENFOLDER` in `show` (SDL does).
  6. Build the request; catch `std::bad_alloc` → `SDL_OutOfMemory()`, return false.
  7. `show` only: create the SDL property set (`SDL_CreateProperties`; 0 → return false, the record is destroyed uncalled), set the filters pointer and count (only when there are filters), the window pointer (parent overload), location/title/accept/cancel strings (only when non-empty), and the many-boolean.
  8. `void *userdata = record.release();` then call the SDL function (`SDL_ShowOpenFileDialog` / `SDL_ShowSaveFileDialog` / `SDL_ShowOpenFolderDialog` / `SDL_ShowFileDialogWithProperties`) with `OneShotCallback<...>::trampoline`, `userdata`, the parent's `get()` or `nullptr`, `request->sdlFilters.data()` or `nullptr` when there are none, the filter count as `int`, `defaultLocation.c_str()` or `nullptr` when empty, `allowMany`. `show`: destroy the property set after the call returns. Return true.
- Request record: an internal struct (anonymous namespace in `src/FileDialog.cpp`) owning the `Callback`, a copy of the `std::vector<Filter>`, and `std::vector<SDL_DialogFileFilter> sdlFilters` whose `name`/`pattern` point into that copy, built AFTER the copy is in its final heap place; held by `std::shared_ptr<Request>`; the `detail::OneShotCallback<void(const char *const *, int)>`'s callable is a lambda capturing that `shared_ptr` (sole owner), so filters and callable live until SDL calls back, then are freed by the trampoline on the calling thread.
- The lambda converts SDL's arguments: `filelist == nullptr` → `{FAILED, {}, filter}`; `filelist[0] == nullptr` → `{CANCELLED, {}, filter}`; else `{CHOSEN, every path copied into std::string, filter}`; then calls the user callable with the `Result` (moved).
- Doxygen must state: the callable may run on any thread (on the calling thread before the function returns when SDL fails early; on Windows on a thread SDL creates; on Linux possibly from the event loop — apps that don't use SDL events must call `SDL_PumpEvents`); read `SDL_GetError()` inside the callable for a FAILED result; call the functions on the main thread; a callable that throws terminates the program; if SDL accepts a request and never calls back (e.g. the process exits with the dialog open), the record and callable leak deliberately rather than risk a call into freed memory. `@warning` on the parent overloads: the parent window must stay alive until the callable runs (SDL keeps the raw window pointer on its dialog thread); Sdlx cannot enforce it. Not every platform honors parent, filters, default location or allow-many.

### Documentation to update (one step)
- `README.md` `## Status` list (near line 48, after the Filesystem/Clipboard item): one item for message boxes (`MessageDialog`: a builder that owns title, message, buttons and color scheme, optional parent `Window`; `show()` returns the chosen button ID; `showSimple`) and file dialogs (`FileDialog`: open file, save file, open folder and a properties form; filters as C++ values; the result arrives in a `std::function` that gets the paths as `std::vector<std::string>`, the filter index and whether the user chose, cancelled or it failed).
- `AGENTS.md` first paragraph (line 5): add `FileDialog` to the list that "have only static functions" (`... Filesystem`, `Clipboard` and `FileDialog` have only static functions) and add `MessageDialog` as a value class (a builder), not an RAII wrapper. Add ONE "Things that aren't obvious" bullet starting `- **\`MessageDialog\` and \`FileDialog\` (\`MessageDialog.h\`, \`FileDialog.h\`, \`SDL_messagebox.h\`, \`SDL_dialog.h\`):**` covering: name avoids Windows' `MessageBox` macro; builder copyable, parent stored as `SDL_WindowID`; `show()` blocks, `-1` = closed without a button, `std::nullopt` = failure; file dialogs: `false` = Sdlx refused (callable not called), `true` = callable called exactly once, maybe synchronously, maybe on another thread; request record = `OneShotCallback` owning callable + filter copies, leaks if SDL never calls back; Sdlx validates patterns itself (SDL reads out of bounds on an empty pattern); parent must outlive the callback; tests reach only failures before UI: message-box tests never call SDL with accepted arguments (with the video-driver hint unset or the environment naming a real driver SDL shows a real blocking box), file-dialog tests reach SDL only on Windows with `SDL_HINT_FILE_DIALOG_DRIVER` set (SDL then fails before any UI).
- `DEVELOPMENT.md` Architecture list (near lines 128-129, after `- **Clipboard** ...`): one line each, `- **MessageDialog** (\`MessageDialog.h\`): ...` and `- **FileDialog** (\`FileDialog.h\`): ...`, describing what the class is; nothing about progress.
- `docs/sdl-exclusions.txt`: delete the two lines `deferred SDL_dialog.h      2.3` and `deferred SDL_messagebox.h  2.3`; add nothing (all six functions are wrapped). Keep CRLF endings.

## Constraints
- C++17, no compiler extensions. MSVC `/W4` and GCC 11 `-Wall -Wextra -Wpedantic` with zero warnings (CI builds with warnings as errors): cast `size_t` → `int` explicitly after the `INT_MAX` check, no unused parameters, no sign-compare.
- `cmake_minimum_required(VERSION 3.24...4.5)`; do not change `project(... VERSION 0.0.1 ...)` (a change triggers a release tag). Do not touch `CMakePresets.json`, CI workflows, or anything under `build/` or `out/`.
- Every public header compiles on its own: `MessageDialog.h` and `FileDialog.h` include everything they use (`"Window.h"`, `<SDL3/SDL.h>`, `<functional>`, `<optional>`, `<string>`, `<vector>` as needed).
- Public/private separation: no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` or any other header in `src/`, directly or indirectly. `OneShotCallback` is used only in `src/FileDialog.cpp` (`#include "Callbacks.h"`). If a public header ever had to name an internal type, it would forward-declare it in its own `namespace detail { ... }` block and hold it behind `std::shared_ptr` — these two headers need no internal type at all.
- No exceptions escape: functions marked `noexcept` catch `std::bad_alloc` (→ `SDL_OutOfMemory()`, failure return). Errors are reported by return value plus `SDL_GetError`; never overwrite `SDL_GetError` in a cleanup path.
- No raw pointer to another wrapped object is stored (the builder stores an `SDL_WindowID`); raw SDL pointers appear in the API only where existing classes already have them (none here).
- SDL 3.4.20 pinned, minimum 3.4. SDL3_image stays private (no `<SDL3_image/...>` in public headers).
- Style: Doxygen `//!` on every public type, member, enum value and function, with `@param` for every parameter and `@return` for non-void; zero Doxygen warnings. PascalCase types, camelCase functions, class members camelCase with `_` suffix (`buttons_`), fields of plain structs (`Button`, `Filter`, `Result`, `Options`) without suffix, file-scope variables `g_` prefix, static locals/class statics `s_` prefix, enum values and `constexpr` constants UPPER_SNAKE_CASE. Clang-format Microsoft style, 120 columns (not a gate).
- Tests: headless; NO test may display a message box or file dialog, block, or open hardware. Allowed:
  - Sdlx refusals (each of the checks listed in the designs).
  - Builder state of `MessageDialog` (no SDL UI call).
  - `FileDialogSdlBehavior` raw-SDL tests of the cross-platform synchronous validation errors (invalid pattern such as `"*.png"`; never an empty pattern).
  - Windows only (`#ifdef _WIN32`, else `GTEST_SKIP()` with a reason): requests Sdlx accepts, made with `SDL_HINT_FILE_DIALOG_DRIVER` set to a non-empty value (e.g. `"sdlx-test-none"`) so SDL fails with `"File dialog driver unsupported"` and calls back synchronously before any UI.
- Test safety nets (mandatory): every `MessageDialog` test sets `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` first, and a `MessageDialog` test that calls `show()`/`showSimple()` `GTEST_SKIP()`s when the environment variable `SDL_VIDEO_DRIVER` is set to anything other than `dummy`. Every `FileDialog` test sets `SDL_SetHint(SDL_HINT_FILE_DIALOG_DRIVER, "sdlx-test-none")` first and never resets it to unset (each ctest test runs in its own process; on Linux resetting it re-runs backend detection).
- Tests that need a window use the `dummy` video driver (`SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` before `SDL_InitSubSystem(SDL_INIT_VIDEO)`, `GTEST_SKIP()` if init fails) and quit what they init.
- A file-dialog test asserts the callable's fate: capture a `std::shared_ptr<int>` sentinel and a call counter; after a refusal, counter 0 and `sentinel.use_count() == 1` (record destroyed); after an accepted Windows request, counter 1 before the function returned, `Status::FAILED`, empty paths, filter -1, `SDL_GetError()` inside the callable equals `"File dialog driver unsupported"`, `use_count() == 1` afterwards. Any wait for a callback has a timeout (none is expected to be needed).
- Test suite names start with `MessageDialog` (e.g. `MessageDialogTest`) or `FileDialog` (`FileDialogTest`, `FileDialogSdlBehavior`) so `ctest -R '^(MessageDialog|FileDialog)'` selects them. No existing test is weakened or deleted.
- An SDL behavior that contradicts a fact stated in this brief is a finding: stop and report it (step `status: fail` with the evidence), do not work around it.
- Git: nothing is pushed; no `sudo`.

## Assumptions
- SDL `release-3.4.20` sources are present at `build/_deps/sdl3-src/` of the primary checkout, and the WSL dependency cache is filled (milestones 1-4 ran both gates).
- Milestones 1-4 (Hints/Log/ErrorSaver, Renderer and Surface guards, texture sprites and atlas, Filesystem and Clipboard) are merged; the tree builds and passes both gates at `56c957a`.
- Platform success paths of the dialog backends (unread) call back exactly once; if not, the documented leak applies.
- Only the Windows dialog backend's hint check is relied on for an accepted request in tests.

## Out of scope
- Showing any real dialog in tests or a manual UI check.
- A `MessageDialog` that runs asynchronously, button-ID validation beyond the checks listed, file-dialog cancellation APIs (SDL has none).
- Changing SDL's backends, the dialog hint semantics, other headers' wrappers, existing tests, `CMakePresets.json`, CI, the version.
- Converting existing tests to new helpers; anything in other milestones (GPU, storage, async I/O, sensor, haptic, camera, application).

## Definition of Done (project)
```dod
# Reconfigure the primary build tree so the test glob sees the new test files
cmd: cmake -S . -B build > /dev/null
expect: exit 0
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Headers are no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(dialog|messagebox)\.h' docs/sdl-exclusions.txt
expect: exit 0
# Headers are wrapped or excluded
cmd: cmake -DHEADERS=SDL_dialog.h,SDL_messagebox.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^(MessageDialog|FileDialog)' --no-tests=error
expect: exit 0
# Classes are documented
cmd: grep -q 'MessageDialog' README.md && grep -q 'FileDialog' README.md && grep -q 'MessageDialog' AGENTS.md && grep -q 'FileDialog' AGENTS.md
expect: exit 0
# New public headers are in PUBLIC_HEADERS
cmd: grep -cE '^[[:space:]]+include/Sdlx/(MessageDialog|FileDialog)\.h' CMakeLists.txt
expect: 2
# New sources are in SOURCES
cmd: grep -cE '^[[:space:]]+src/(MessageDialog|FileDialog)\.cpp' CMakeLists.txt
expect: 2
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
```
