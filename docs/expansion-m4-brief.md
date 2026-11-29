# expansion-m4 — Brief

## Goal
Wrap the four platform-path functions of `SDL_filesystem.h` as static class `Filesystem` and the whole of `SDL_clipboard.h` as static class `Clipboard`, both returning owned C++ values (`std::string`, `std::vector`, `SdlPtr`), so callers never free SDL memory. Milestone 4 of project `expansion` (design reference items 2.4 paths, 2.2 clipboard).

## Context

### Repository
- repo root: `C:\Users\John\Projects\Sdlx` (Git Bash path `C:/Users/John/Projects/Sdlx`; WSL path `/mnt/c/Users/John/Projects/Sdlx`).
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping the SDL3 C API in RAII / static classes. SDL pinned at `release-3.4.20` (source: `build/_deps/sdl3-src/`; headers `build/_deps/sdl3-src/include/SDL3/`). Read-only: never edit anything under `build/` or `out/`.
- working branch: `milestone/4-filesystem-clipboard`. Facts below were read at commit `3053af1343652a2c2add4a9b093df7ee8940244a`; SDL line numbers were read in SDL `release-3.4.20` and edits do not shift them, but repo line numbers shift with edits — re-verify against live source.
- layout:
  | Path | Contents |
  |---|---|
  | `include/Sdlx/X.h` | public header of class `X` (installed). Public headers include each other by bare name (`#include "Memory.h"`), SDL as `#include <SDL3/SDL.h>`. First line is a one-line `//` comment describing the file, second line `#pragma once`. |
  | `src/X.cpp` | implementation; includes its header first by bare name (`#include "Filesystem.h"`), then internal headers by bare name (`#include "Take.h"`, `#include "Callbacks.h"`), then std headers. |
  | `src/Callbacks.h`, `src/Take.h`, `src/Lifetime.h`, `src/GPUCommandBufferState.h`, `src/GPURenderStateRegistry.h` | INTERNAL headers (namespace `Sdlx::detail`), listed in `PRIVATE_HEADERS` in `CMakeLists.txt`, not installed |
  | `test/XTest.cpp` | GoogleTest file; every `test/*.cpp` is globbed into its own executable `Sdlx_<filename>` (`build/test/Release/Sdlx_XTest.exe` on Windows); ctest name is `<Suite>.<Test>` (`gtest_discover_tests`); tests include public headers as `#include <Sdlx/X.h>` and have `src/` on their include path |
  | `CMakeLists.txt` | `set(PUBLIC_HEADERS ...)` list (alphabetical, entries like `    include/Sdlx/Hints.h`), `set(SOURCES ...)` list (alphabetical, entries like `    src/Hints.cpp`), `set(PRIVATE_HEADERS ...)` |
  | `docs/sdl-exclusions.txt` | coverage accounting (format below) |
  | `README.md`, `AGENTS.md`, `DEVELOPMENT.md` | documentation (edits specified under Constraints § Documentation) |
  | `tools/build-and-test.sh`, `tools/check-linux.sh`, `tools/SdlCoverage.cmake` | gates |
- closest existing classes to copy the shape from: `include/Sdlx/Keyboard.h` + `src/Keyboard.cpp` (static-only class: `Keyboard() = delete;`, statics returning copies via `detail::takeString` / `takeArray`); `src/VirtualJoystick.cpp` (callables stored with `detail::registerCallback`, looked up in trampolines with `detail::findCallback`, freed by SDL's Cleanup callback through `detail::unregisterCallback`); `test/KeyboardTest.cpp` (fixture that initializes video with the dummy driver).

### Build and test commands (run from the repository root or a worktree root, Git Bash)
- full gate, Windows: `bash tools/build-and-test.sh [<build-dir>]` — configures with CI settings if needed (preset `ci`: warnings as errors, tests on, `CMAKE_VERIFY_INTERFACE_HEADER_SETS`), builds Release in parallel, builds `Sdlx_verify_interface_header_sets` (each public header compiled alone with only `include/` on the path), runs all tests with `ctest --output-on-failure --no-tests=error`. Exit 0 only if everything passes. Default build dir `build/` of the checkout.
- worker build trees: a worktree has no build tree, and the test glob has no `CONFIGURE_DEPENDS` (a new `test/*.cpp` is only seen by a fresh configure). Every step uses a FRESH, short build dir outside the worktree: `bash tools/build-and-test.sh ~/sb/expansion-m4-<step-id>` (delete that dir first if it exists). In a worktree the script reuses the primary checkout's fetched sources (`C:/Users/John/Projects/Sdlx/build/_deps/*-src`) and never downloads. Long build paths break the SDL3_image clone on Windows ("Filename too long").
- Linux gate: `bash tools/check-linux.sh` — runs `tools/build-and-test.sh` inside WSL distro `Ubuntu` (preset `ci-linux`, headless), build tree `~/sdlx-wsl/build/<checkout name>-<hash>`. Exit 0 only if all passes.
- single test: `ctest --test-dir <build-dir> -C Release -R '<Suite>.<Test>' --output-on-failure`, or `<build-dir>/test/Release/Sdlx_<File>.exe --gtest_filter=<Suite>.<Test>`.
- coverage: `cmake -DHEADERS=SDL_filesystem.h,SDL_clipboard.h -P tools/SdlCoverage.cmake` — lists every function the headers declare; a function is `wrapped` if `name(` appears anywhere under `src/` or `include/Sdlx/`, else `excluded`/`deferred` per `docs/sdl-exclusions.txt`, else `missing`; exits 1 if any is missing.
- memory hazard: the host runs out of memory when two builds overlap. Only one build (worker build, gate script, or DoD run) may run at a time.
- clang-format (not a gate, not on PATH): `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <changed .h/.cpp files>` (repo `.clang-format`: Microsoft style, 120 columns). Use on source files only, never on Markdown or `docs/`.

### Internal helpers (namespace `Sdlx::detail`; include only from `src/*.cpp` and tests)
- `src/Take.h`:
  - `std::string takeString(char *text) noexcept;` copies and always `SDL_free`s a non-null pointer; returns "" for nullptr.
  - `template <typename Count> std::vector<std::string> takeStrings(char **items, Count const &count) noexcept;` copies `count` strings of an array whose strings are in the same allocation, frees the array with one `SDL_free`; count by reference so `takeStrings(SDL_GlobDirectory(path, pattern, flags, &count), count)` is safe whatever the argument evaluation order. Overload `takeStrings(char **items)` for a NULL-terminated array.
  - all accept only non-const pointers (SDL returns caller-freed memory as non-const, memory it keeps as const).
- `src/Callbacks.h`:
  - `void *registerCallback(std::shared_ptr<void> callable) noexcept;` stores a callable under a new key (never reused); returns nullptr on nullptr input (`SDL_InvalidParamError`) or allocation failure (`SDL_OutOfMemory`).
  - `std::shared_ptr<void> findCallback(void *key) noexcept;` returns a copy of the stored pointer, nullptr if not registered; makes no SDL call. The copy keeps the record alive for the duration of a call even if it is unregistered meanwhile.
  - `bool unregisterCallback(void *key) noexcept;` removes the key without waiting. The registry is never destroyed and uses no SDL lock, so it is safe inside `SDL_Quit`.
- public `include/Sdlx/Memory.h`: `struct SdlDeleter` (calls `SDL_free`) and `template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;`. Existing usage: `static SdlPtr<Uint8[]> IOStream::loadFile(char const *file, std::size_t &size) noexcept;`.

### SDL facts (verified in SDL release-3.4.20 source)
Filesystem (`src/filesystem/SDL_filesystem.c`):
- `const char *SDL_GetBasePath(void)` (line 487): returns a CACHED string SDL keeps (`CachedBasePath`); `NULL` on failure with error set. Ends with the platform path separator (`\` Windows, `/` Linux). Needs no `SDL_Init`. Not thread-safe (lazy cache).
- `const char *SDL_GetUserFolder(SDL_Folder folder)` (line 498): CACHED per folder (`CachedUserFolders[SDL_FOLDER_COUNT]`); folder range checked ONLY with `CHECK_PARAM((idx < 0) || (idx >= SDL_FOLDER_COUNT))` → `SDL_InvalidParamError("folder")`; without the check it indexes out of bounds. `NULL` on failure. Enum `SDL_Folder`: `SDL_FOLDER_HOME` (0) … `SDL_FOLDER_VIDEOS` (10), `SDL_FOLDER_COUNT` (11, not a folder).
- `SDL_Quit` frees both caches: `SDL_Quit` → `SDL_QuitMainThread` (`src/SDL.c` line 321) → `SDL_QuitFilesystem` (SDL_filesystem.c line 546) `SDL_free`s `CachedBasePath` and every `CachedUserFolders[i]`. So a pointer from either function dangles after `SDL_Quit`; Sdlx copies into `std::string` immediately and never stores the pointer. The next call after `SDL_Quit` recomputes.
- `char *SDL_GetPrefPath(const char *org, const char *app)` (line 522): caller frees (`SDL_free`). `app` checked ONLY with `CHECK_PARAM(!app)` → `SDL_InvalidParamError("app")`; null `org` becomes "" (no org level). CREATES the directory: Windows `%APPDATA%\<org>\<app>\` via `SHGetFolderPathW(CSIDL_APPDATA | CSIDL_FLAG_CREATE)` + `CreateDirectoryW` for org then app (`src/filesystem/windows/SDL_sysfilesystem.c` line 76; the location cannot be redirected by an environment variable); Linux `$XDG_DATA_HOME/<org>/<app>/` or `$HOME/.local/share/<org>/<app>/`, `mkdir 0700` each level (`src/filesystem/unix/SDL_sysfilesystem.c` line 274). Returned path ends with the separator.
- `char **SDL_GlobDirectory(const char *path, const char *pattern, SDL_GlobFlags flags, int *count)` (line 478 → `SDL_InternalGlobDirectory` line 360): `path` checked ONLY with `CHECK_PARAM(!path)` → `SDL_InvalidParamError("path")` (otherwise `SDL_strlen(NULL)`); `pattern` may be NULL (matches everything, recursing into subdirectories); `*` and `?` never match `/`; subdirectory matches are reported as relative paths with `/`. `flags`: 0 or `SDL_GLOB_CASEINSENSITIVE`. Result is ONE allocation (pointer array followed by the strings), NULL-terminated, freed with one `SDL_free`; NULL on failure. Thread-safe.
- Already `excluded` in `docs/sdl-exclusions.txt` (lines 48-55, "covered by std::filesystem") and staying so: `SDL_CreateDirectory`, `SDL_EnumerateDirectory`, `SDL_RemovePath`, `SDL_RenamePath`, `SDL_CopyFile`, `SDL_GetPathInfo`, `SDL_GetCurrentDirectory`.

Clipboard (`src/video/SDL_clipboard.c`, `src/video/SDL_video.c`):
- every function first checks the video device; with video not initialized it fails with `SDL_UninitializedVideo()` = `SDL_SetError("Video subsystem has not been initialized")` (a plain check, not `CHECK_PARAM`). `SDL_GetClipboardText` and `SDL_GetPrimarySelectionText` then return `SDL_strdup("")`; `SDL_GetClipboardData` returns NULL; `SDL_GetClipboardMimeTypes` returns NULL with `*num_mime_types = 0`.
- SDL docs: all clipboard functions are main-thread only.
- `char *SDL_GetClipboardText(void)`, `char *SDL_GetPrimarySelectionText(void)`: caller frees; never NULL ("" when empty or failed).
- `bool SDL_SetClipboardText(const char *text)` (line 354): NULL or "" → `SDL_ClearClipboardData()`; otherwise `SDL_SetClipboardData(SDL_ClipboardTextCallback, SDL_free, SDL_strdup(text), text_mime_types, n)` — so setting text REPLACES (and cleans up) any provider installed by `SDL_SetClipboardData`. Text MIME type list without a native driver: `{"text/plain;charset=utf-8"}`.
- `bool SDL_SetPrimarySelectionText(const char *text)` (line 421): NULL treated as ""; stored separately from clipboard data (`primary_selection_text`); does not touch the provider.
- `bool SDL_HasClipboardText(void)`, `bool SDL_HasPrimarySelectionText(void)` ("" counts as no text).
- `bool SDL_SetClipboardData(SDL_ClipboardDataCallback callback, SDL_ClipboardCleanupCallback cleanup, void *userdata, const char *const *mime_types, size_t num_mime_types)` (line 96):
  1. no video → returns false, userdata NOT taken (cleanup never called);
  2. invalid combination (must be `callback && mime_types && num_mime_types > 0`, or all null/0) → `SDL_SetError("Invalid parameters")`, false, userdata NOT taken;
  3. `SDL_CancelClipboardData(0)` → calls the PREVIOUS cleanup synchronously on the calling thread (line 54), then clears the previous callback;
  4. installs the new callback/cleanup/userdata; from here SDL owns userdata and calls `cleanup(userdata)` exactly once later, even if this call returns false (MIME copy OOM → `SDL_ClearClipboardData()` calls it immediately; driver failure → it stays installed and is cleaned up later);
  5. SDL copies the MIME strings with `SDL_strdup` (a NULL entry would crash).
  Sends `SDL_EVENT_CLIPBOARD_UPDATE`.
- `typedef const void *(SDLCALL *SDL_ClipboardDataCallback)(void *userdata, const char *mime_type, size_t *size);` — returned data is not freed by SDL, must stay valid after return ("retained and dealt with internally"); NULL or size 0 means zero-length data. `typedef void (SDLCALL *SDL_ClipboardCleanupCallback)(void *userdata);`.
- the cleanup callback runs (always on the calling thread): on the next `SDL_SetClipboardData` / `SDL_SetClipboardText` (non-empty) / `SDL_ClearClipboardData` / `SDL_SetClipboardText(NULL or "")`; at video quit (`SDL_VideoQuit`, `SDL_video.c` line 4718 `SDL_CancelClipboardData(0)`), hence at `SDL_QuitSubSystem(SDL_INIT_VIDEO)` of the last video hold and inside `SDL_Quit`. Video quit happens before `SDL_Quit`'s final properties sweep.
- the data callback runs on the thread that requests the data. Without a native clipboard driver (the `dummy` driver has none: no clipboard functions in `src/video/dummy/`), SDL uses its internal store: `SDL_GetClipboardData` → `SDL_GetInternalClipboardData` (line 171) calls the callback only if `mime_type` is one of the installed MIME types, then copies the data into a new allocation of `size + 4` bytes with 4 trailing zero bytes (always NUL-terminated); `SDL_GetClipboardText` calls `SDL_GetClipboardData` for each text MIME type. With a native driver SDL calls it while handling the OS request (event processing or inside `SDL_SetClipboardData`), normally on the main thread.
- `bool SDL_ClearClipboardData(void)` = `SDL_SetClipboardData(NULL, NULL, NULL, NULL, 0)`.
- `void *SDL_GetClipboardData(const char *mime_type, size_t *size)` (line 196): caller frees; `mime_type` checked ONLY with `CHECK_PARAM(!mime_type)` → `SDL_InvalidParamError("mime_type")` (= `SDL_SetError("Parameter '%s' is invalid", "mime_type")`); `*size` set to 0 first; NULL if not available.
- `bool SDL_HasClipboardData(const char *mime_type)` (line 247): `mime_type` checked ONLY with `CHECK_PARAM` → `SDL_InvalidParamError("mime_type")`; internal store: true iff `mime_type` exactly equals an installed MIME type.
- `char **SDL_GetClipboardMimeTypes(size_t *num_mime_types)` (line 303): one allocation (array + strings, NULL-terminated), caller frees with one `SDL_free`; with nothing installed returns a non-NULL array holding only the terminator and count 0.
- `CHECK_PARAM` blocks are compiled out when SDL is built with `SDL_DISABLE_INVALID_PARAMS`; Sdlx must make those checks itself, before the SDL call, with SDL's exact message.
- the dummy driver round-trips clipboard text, data and primary-selection text through SDL's internal store and never touches the real OS clipboard. The environment variable `SDL_VIDEO_DRIVER` OVERRIDES the `SDL_HINT_VIDEO_DRIVER` hint, so a person running tests with `SDL_VIDEO_DRIVER=windows` would get the real clipboard.

### Design: `Filesystem` (`include/Sdlx/Filesystem.h`, `src/Filesystem.cpp`)
```cpp
// Platform paths: the application's base and preference directories, user folders, and directory globbing.
#pragma once
#include <SDL3/SDL.h>
#include <string>
#include <vector>
namespace Sdlx {
class Filesystem {
  public:
    Filesystem() = delete;                       // static-only
    static std::string getBasePath() noexcept;   // copy of SDL_GetBasePath; "" on failure
    static std::string getPrefPath(char const *org, char const *app) noexcept; // takeString(SDL_GetPrefPath); "" on failure; creates the directory
    static std::string getUserFolder(SDL_Folder folder) noexcept;               // copy of SDL_GetUserFolder; "" on failure
    [[nodiscard]] static std::vector<std::string> globDirectory(char const *path, char const *pattern = nullptr, SDL_GlobFlags flags = 0) noexcept; // takeStrings; empty on failure or no match
};
}
```
- Sdlx checks, before the SDL call, each setting SDL's message and returning ""/empty: `getPrefPath` with `app == nullptr` → `SDL_InvalidParamError("app")`; `getUserFolder` with `static_cast<int>(folder) < 0 || static_cast<int>(folder) >= SDL_FOLDER_COUNT` → `SDL_InvalidParamError("folder")`; `globDirectory` with `path == nullptr` → `SDL_InvalidParamError("path")`. Null `org` and null `pattern` are passed through (SDL's meaning).
- `getBasePath` / `getUserFolder`: copy the `const char *` into a `std::string` at once (`text ? std::string(text) : std::string()`), catching `std::bad_alloc` → `SDL_OutOfMemory()`, ""; never free it (SDL owns it); never cache it. Doxygen states SDL keeps the string and `SDL_Quit` frees it, which is why a copy is returned.
- Doxygen: `getPrefPath` documents that SDL creates the directory (and org level) if missing, location per platform, result ends with a separator; `getBasePath` result ends with a separator; `globDirectory` documents `*`/`?`, `/` for subdirectories, NULL pattern = everything recursively, `SDL_GLOB_CASEINSENSITIVE`, empty on failure (check `SDL_GetError`) or when nothing matches. File operations: point to `std::filesystem` in the class comment.
- takes no subsystem hold, no session check (nothing to own).

### Design: `Clipboard` (`include/Sdlx/Clipboard.h`, `src/Clipboard.cpp`)
```cpp
// The clipboard: text, primary-selection text, and data offered in several MIME types by a provider callable.
#pragma once
#include "Memory.h"
#include <SDL3/SDL.h>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>
namespace Sdlx {
class Clipboard {
  public:
    //! Provides the clipboard data for one of the offered MIME types; an empty vector means zero-length data.
    using DataProvider = std::function<std::vector<Uint8>(std::string const &mimeType)>;
    Clipboard() = delete;
    static bool setText(char const *text) noexcept;                    // SDL_SetClipboardText; nullptr or "" clears
    static std::string getText() noexcept;                             // takeString(SDL_GetClipboardText)
    static bool hasText() noexcept;                                    // SDL_HasClipboardText
    static bool setPrimarySelectionText(char const *text) noexcept;    // SDL_SetPrimarySelectionText; nullptr = ""
    static std::string getPrimarySelectionText() noexcept;             // takeString(SDL_GetPrimarySelectionText)
    static bool hasPrimarySelectionText() noexcept;                    // SDL_HasPrimarySelectionText
    static bool setData(DataProvider provider, std::vector<std::string> const &mimeTypes) noexcept; // SDL_SetClipboardData
    static bool clear() noexcept;                                      // SDL_ClearClipboardData
    [[nodiscard]] static SdlPtr<Uint8[]> getData(char const *mimeType, std::size_t &size) noexcept; // SDL_GetClipboardData
    static bool hasData(char const *mimeType) noexcept;                // SDL_HasClipboardData
    [[nodiscard]] static std::vector<std::string> getMimeTypes() noexcept; // takeStrings(SDL_GetClipboardMimeTypes(&n), n)
};
}
```
- `getData`: `mimeType == nullptr` → `size = 0`, `SDL_InvalidParamError("mime_type")`, empty `SdlPtr`. Else `size = 0;` then `SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_GetClipboardData(mimeType, &size)))`. Doxygen: the data is followed by 4 zero bytes not counted in `size` (so text is NUL-terminated); empty on failure or when the type is not offered.
- `hasData`: `mimeType == nullptr` → `SDL_InvalidParamError("mime_type")`, false.
- `setData` lifetime (mechanism "Registration", freed in SDL's cleanup callback; no subsystem hold, no observation, no session check — SDL itself frees the callable on replace, clear, video quit and `SDL_Quit`):
  1. refuse, returning false and destroying `provider` locally (it is never registered): `!provider || mimeTypes.empty()` → `SDL_SetError("Invalid parameters")`; `SDL_WasInit(SDL_INIT_VIDEO) == 0` → `SDL_SetError("Video subsystem has not been initialized")`. These pre-checks are what make step 2 safe: past them SDL always takes ownership of the userdata.
  2. build `std::vector<char const *>` of `mimeTypes[i].c_str()` (catch `std::bad_alloc` → `SDL_OutOfMemory()`, false); make a `std::shared_ptr<ProviderRecord>` where `struct ProviderRecord { Clipboard::DataProvider provider; std::vector<Uint8> last; };` (file-local in `src/Clipboard.cpp`, anonymous namespace; no new internal header — only this source uses it); `void *key = detail::registerCallback(record)`; null key → false.
  3. `return SDL_SetClipboardData(s_provide, s_cleanup, key, pointers.data(), pointers.size());` — NEVER unregister the key after this call, whatever it returns: SDL already called or will call `s_cleanup`.
  4. `s_provide(void *userdata, char const *mime_type, size_t *size) noexcept`: `auto rec = detail::findCallback(userdata)`; none → `*size = 0; return nullptr;`. Else `record->last = record->provider(std::string(mime_type ? mime_type : ""))` inside `try { } catch (std::bad_alloc const &) { SDL_OutOfMemory(); *size = 0; return nullptr; }`; `*size = last.size()`; return `last.empty() ? nullptr : last.data()`. The buffer stays alive in the record (held by the registry) until the next call or the cleanup.
  5. `s_cleanup(void *userdata) noexcept`: `(void)detail::unregisterCallback(userdata);` — plain C++ only, no SDL call (it can run inside video quit and `SDL_Quit`).
- Doxygen on `setData`/`DataProvider` must state: the provider runs on the thread that requests the data (with SDL's internal store, e.g. the dummy driver: the thread calling `getData` or `getText`; with a native driver normally the main thread, while SDL pumps events or inside `setData`); SDL's clipboard functions are main-thread only; a provider that throws terminates the program (noexcept trampoline); it is destroyed (on the calling thread) when the clipboard is replaced (`setData`, `setText`), cleared (`clear`, `setText(nullptr)`), when video quits, or at `SDL_Quit`, so its destructor should make no SDL call; `@warning` the provider must not set or clear the clipboard from inside a call (the returned buffer would be freed before SDL copies it).
- other members: plain forwards (text getters via `detail::takeString`). Doxygen on each: needs video initialized (fails with "Video subsystem has not been initialized"); `setText(nullptr or "")` clears clipboard data and destroys an installed provider.

### Tests
- dummy-video fixture, required in every test that initializes video (copy `test/KeyboardTest.cpp`'s fixture): `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");` then `SDL_InitSubSystem(SDL_INIT_VIDEO)`, `GTEST_SKIP()` if that fails; then, CLIPBOARD TESTS ONLY, `if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0) GTEST_SKIP() << "would touch the real clipboard";` (the env var beats the hint) — the real user clipboard must never be touched. TearDown: `SDL_QuitSubSystem(SDL_INIT_VIDEO)` if initialized. Clipboard tests start each test by `Clipboard::clear()` and `Clipboard::setPrimarySelectionText("")` so order does not matter.
- detect callable destruction with a sentinel: `auto alive = std::make_shared<int>(0); std::weak_ptr<int> watch = alive;` captured by value in the provider lambda, then `alive.reset()`; `watch.expired()` tells whether SDL freed the provider.
- suite names (the DoD runs `ctest -R '^(Filesystem|Clipboard)' --no-tests=error`, so EVERY new suite name starts with `Filesystem` or `Clipboard`): `FilesystemTest`, `FilesystemSdlBehavior` (SDL facts Filesystem relies on, e.g. `SDL_GetPrefPath` creates the directory, the base-path copy survives `SDL_Quit`), `ClipboardTest`, `ClipboardLifetime` (provider freed on replace by `setData`, by `setText`, on `clear`, at video quit via `SDL_QuitSubSystem(SDL_INIT_VIDEO)`, at `SDL_Quit()`; provider destroyed, not leaked, when `setData` is refused without video or with bad arguments), `ClipboardLifetimeSdlBehavior` (raw SDL: `SDL_SetClipboardData` cleanup called exactly once on replace / clear / video quit / `SDL_Quit`, never when it fails for no video; dummy-driver data round trip with the 4 trailing zero bytes).
- `getPrefPath` tests create nothing outside a temp dir or delete what they create: use a unique org name (`"SdlxTest-" + std::to_string(<pid or steady_clock count>)`), assert with `std::filesystem` that the org directory did not exist before the call and that the returned directory exists after it. The org directory is `std::filesystem::path(result).parent_path().parent_path()`: the result ends with a separator, so the first `parent_path()` drops the empty last element and yields `<base>/<org>/<app>`, the second yields `<base>/<org>`; assert its filename equals the unique org name before deleting anything, and delete nothing if it does not. then `std::filesystem::remove_all(<org dir>)` in all paths (use a scope guard or fixture TearDown). Never call `getPrefPath` with a null org and a valid app (it would create a top-level app directory). The null-app refusal creates nothing.
- `globDirectory` tests: create a unique dir under `std::filesystem::temp_directory_path()` with files (`a.txt`, `b.txt`, `c.dat`), remove it at the end; sort results before comparing (order is unspecified); cover pattern, `SDL_GLOB_CASEINSENSITIVE`, a missing directory (empty + error), null path refusal.
- `getUserFolder`: `SDL_FOLDER_HOME` non-empty on both platforms; do not assert other folders (may be unset in WSL); invalid folder test uses `SDL_FOLDER_COUNT` only (casting -1 to `SDL_Folder` is undefined behavior in C++17).
- refusal tests assert the exact `SDL_GetError()` text, e.g. `EXPECT_STREQ(SDL_GetError(), "Parameter 'mime_type' is invalid");` (call `SDL_ClearError()` first).
- every cross-thread wait has a timeout (none expected in this milestone).
- `static_assert(!std::is_default_constructible_v<Sdlx::Filesystem>);` and the same for `Clipboard`, as `KeyboardTest.cpp` does.

### Coverage file format (`docs/sdl-exclusions.txt`)
One entry per line: `excluded <entry> <reason>` or `deferred <entry> <item>`; `#` comments; no `;`, `[`, `]`. Current lines to delete (under `# Deferred headers`): `deferred SDL_clipboard.h   2.2` and `deferred SDL_filesystem.h  2.4`. After deletion every function of both headers must be wrapped (called in `src/` or `include/Sdlx/`) or already excluded; this milestone wraps all 11 clipboard functions and the 4 path functions (`SDL_GetBasePath`, `SDL_GetPrefPath`, `SDL_GetUserFolder`, `SDL_GlobDirectory`) and adds no new `excluded` line.

## Constraints
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`, zero warnings (CI builds with warnings as errors).
- public/private separation: no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` or any header in `src/`, directly or indirectly. `Filesystem.h` and `Clipboard.h` include only `<SDL3/SDL.h>`, std headers and (Clipboard) `"Memory.h"`. If a public header ever needs to name an internal type, it does so only by forward declaration in its own `namespace detail { ... }` block, stored behind a `std::shared_ptr` (`std::shared_ptr<void>` for a callback token) — not needed here.
- every public header compiles on its own (includes everything it uses); checked by `Sdlx_verify_interface_header_sets` in `tools/build-and-test.sh`.
- `CMakeLists.txt`: add `include/Sdlx/Filesystem.h` and `include/Sdlx/Clipboard.h` to `PUBLIC_HEADERS`, `src/Filesystem.cpp` and `src/Clipboard.cpp` to `SOURCES`, alphabetically. Do not change `project(... VERSION 0.0.1)` (a change triggers a release tag). Do not touch `CMakePresets.json` or CI workflows.
- errors: no exceptions escape (`noexcept` members; catch `std::bad_alloc` → `SDL_OutOfMemory()`); failures return false / "" / empty and leave `SDL_GetError` set; never overwrite `SDL_GetError` in a cleanup path.
- returned memory: `std::string` for strings, `std::vector` for lists, `SdlPtr<Uint8[]>` for the data buffer; never a raw pointer the caller frees.
- callbacks: `std::function` behind a `noexcept` trampoline; a callable is never deleted while SDL may still call it; the Doxygen comment names the thread.
- naming: drop `SDL_` and the entity noun, camelCase (`SDL_GetClipboardText` → `Clipboard::getText`). Types PascalCase; functions camelCase; class members camelCase with `_` suffix; file-scope variables `g_` prefix; function/class static variables `s_` prefix (file-scope static FUNCTIONS such as trampolines follow existing sources: `s_cleanup` in `src/VirtualJoystick.cpp`); constants UPPER_SNAKE_CASE; plain struct fields (`ProviderRecord`) no suffix.
- Doxygen: `//!` comments with `@param` for every parameter and `@return`; zero Doxygen warnings (Doxygen reads `src/` and `include/Sdlx/`). Unenforceable rules are stated with `@warning` only.
- tests headless: dummy video driver only; never show UI; never touch the real clipboard (skip if the current driver is not `dummy`); never assert device counts; `getPrefPath` tests leave no directory behind; no existing test is weakened or deleted.
- one build at a time on the host (memory); building steps are chained with `depends_on`; a worker uses a fresh build dir per step (see Context).
- `docs/sdl-exclusions.txt` keeps the seven std::filesystem exclusions; the two `deferred` lines are deleted.
- Documentation (same milestone):
  - `README.md` `## Status` list: one new bullet (e.g. after the Keyboard/mouse bullet) for `Filesystem` (base, preference and user-folder paths as `std::string`, directory globbing as a vector) and `Clipboard` (text, primary selection, MIME-typed data from a provider `std::function`, results as owned values). Must contain the word `Clipboard`.
  - `AGENTS.md`: first paragraph — change "`Video`, `Keyboard`, `Mouse`, `Hints` and `Log` have only static functions" to "`Video`, `Keyboard`, `Mouse`, `Hints`, `Log`, `Filesystem` and `Clipboard` have only static functions"; add one "Things that aren't obvious" bullet `- **`Filesystem` and `Clipboard` (`Filesystem.h`, `Clipboard.h`, `SDL_filesystem.h`, `SDL_clipboard.h`):** ...` (insert after the Renderer and Surface state guards bullet) recording: base path and user folders are SDL caches freed by `SDL_Quit`, so they are copied; `getPrefPath` creates the directory; the seven file operations stay excluded (std::filesystem); the CHECK_PARAM checks Sdlx makes (app, folder, path, mime_type) with SDL's messages; `setData`'s pre-checks (empty provider/MIME list → "Invalid parameters", no video → SDL's message) after which SDL owns the registry key and frees the provider in its cleanup callback on replace, `setText`, `clear`, video quit and `SDL_Quit`; the provider's thread; tests use the dummy driver and skip if `SDL_VIDEO_DRIVER` selects another driver, so the real clipboard is never touched; `getPrefPath` tests remove what they create.
  - `DEVELOPMENT.md` `## Architecture` component list: one line each, after the `**State guards**` line: `- **Filesystem** (`Filesystem.h`): ...` and `- **Clipboard** (`Clipboard.h`): ...` (static functions; what they return). Nothing about progress.
- git: commit only on the branch given; never push; never `sudo`.
- formatter: never run a formatter on Markdown or anything under `docs/`.

## Assumptions
- SDL stays at `release-3.4.20`; the SDL facts above hold for it.
- The dummy video driver initializes on Windows and in WSL (existing tests rely on it).
- `SDL_WasInit(SDL_INIT_VIDEO) != 0` exactly when SDL's video device exists (SDL3 has no public `SDL_VideoInit`).
- `HOME` is set in WSL, so `getPrefPath` and `getUserFolder(SDL_FOLDER_HOME)` succeed there.
- An SDL behavior that contradicts this brief is a finding: stop and report it (step `status: fail` with evidence) rather than working around it.

## Out of scope
- the seven file operations of `SDL_filesystem.h` (stay `excluded`, covered by `std::filesystem`).
- dialogs, message boxes, storage (later milestones); any other SDL header.
- converting existing tests to new helpers; version bump; CI/preset changes; pushing.
- a subsystem hold or session check for `Clipboard` (SDL frees the provider itself).
- clang-format, clang-tidy, Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Headers are no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_(filesystem|clipboard)\.h' docs/sdl-exclusions.txt
expect: exit 0
# Headers are wrapped or excluded
cmd: cmake -DHEADERS=SDL_filesystem.h,SDL_clipboard.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^(Filesystem|Clipboard)' --no-tests=error
expect: exit 0
# Headers are listed and documented
cmd: grep -q 'Filesystem\.h' CMakeLists.txt && grep -q 'Clipboard\.h' CMakeLists.txt && grep -q 'Clipboard' README.md && grep -q 'Filesystem' AGENTS.md && grep -q 'Clipboard' AGENTS.md
expect: exit 0
```
