# expansion-m8 — Brief

## Goal
Wrap SDL 3.4's `SDL_storage.h` (all 17 functions) in Sdlx: a move-only owner `Storage` (factories `openTitle`, `openUser`, `openFile`, `open`) plus `StorageInterface`, an abstract C++ base for custom storage backends adapted to `SDL_StorageInterface` the way `IOStreamInterface` is adapted to `SDL_IOStreamInterface`. Then delete `deferred SDL_storage.h` from `docs/sdl-exclusions.txt` and document the class.

## Context

### Repository facts
- repo root: `C:\Users\John\Projects\Sdlx`; working branch `milestone/8-storage`; facts read at commit `ed9e9b3` (line numbers shift with edits; re-verify with `grep -n`).
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping SDL3 in RAII classes. SDL pinned at `release-3.4.20`; SDL sources are under `build/_deps/sdl3-src/` (read-only: never edit anything under `build/` or `out/`).
- layout: class `X` = `include/Sdlx/X.h` (public, installed) + `src/X.cpp` + `test/XTest.cpp`. Sources include headers by bare name (`#include "Storage.h"`); consumers use `<Sdlx/Storage.h>`.
- `CMakeLists.txt` lists (alphabetical):
  - `set(PUBLIC_HEADERS` (line 140): add `    include/Sdlx/Storage.h` between `    include/Sdlx/Sprite.h` (line 184) and `    include/Sdlx/Subsystem.h` (line 185).
  - `set(SOURCES` (line 195): add `    src/Storage.cpp` between `    src/Sprite.cpp` (line 240) and `    src/Subsystem.cpp` (line 241).
  - `set(PRIVATE_HEADERS` (line 253): internal headers in `src/`; this milestone adds none.
- tests: every `test/*.cpp` is globbed (no CONFIGURE_DEPENDS) into its own executable `Sdlx_<filename>`, registered with `gtest_discover_tests`; a ctest name is `<Suite>.<Test>`. Tests get `src/` on their include path. A test-only helper header in `test/` (`*.h`) is not globbed (precedent: `test/IOStreamTestInterface.h`).
- internal headers (`src/`, not installed): `Lifetime.h` (kernel), `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`. RULE: no file in `include/Sdlx/` includes any header from `src/`, directly or indirectly. A public header names an internal type only by forward declaration in its own `namespace detail { ... }` block, stored behind `std::shared_ptr<...>`. `Storage` needs no kernel type at all (see Lifetime below), so `include/Sdlx/Storage.h` declares nothing in `detail`. `src/Storage.cpp` may include `Take.h`.
- `src/Take.h`: `template <typename Count> std::vector<std::string> detail::takeStrings(char **items, Count const &count) noexcept` copies an SDL-allocated string array into a vector and always `SDL_free`s it (empty vector if `items` is null). Precedent call, `src/Filesystem.cpp`: `int count = 0; return detail::takeStrings(SDL_GlobDirectory(path, pattern, flags, &count), count);`.
- model to follow: `include/Sdlx/IOStream.h` + `src/IOStream.cpp` (`IOStreamInterface`, `IOStream::open`):
  - `class IOStreamInterface`: default constructor, copy deleted, `virtual ~IOStreamInterface() = 0;` (pure, defined `= default` in the .cpp, so the class is abstract), every operation virtual with a default that behaves exactly as SDL does when the slot is NULL.
  - `IOStream::open(std::unique_ptr<IOStreamInterface> iface) noexcept`: `iface == nullptr` → `SDL_InvalidParamError("iface")`, empty result; else fills an `SDL_IOStreamInterface` (`SDL_INIT_INTERFACE`) with static noexcept trampolines that `static_cast` userdata to the interface, calls `SDL_OpenIO(&adapter, iface.get())`; on failure the `unique_ptr` deletes the object WITHOUT calling close; on success `iface.release()`. The close trampoline: `auto *object = static_cast<IOStreamInterface *>(userdata); bool result = object->close(); delete object; return result;`.
  - owner members: `explicit` adopting constructor, `borrow`, destructor (closes, ignores result), deleted copy, move constructor/assignment (assignment closes the old), `get()`, `owns()`, `release()`, `reset(raw = nullptr)`, `close()` returning the SDL close result (true if nothing closed), member `swap` and `friend void swap(X &a, X &b) noexcept { a.swap(b); }`, `explicit operator bool`.
- `Properties` (`include/Sdlx/Properties.h`): move-only owner of an `SDL_PropertiesID`; `get()` returns the ID. Factories that take SDL props take `Properties const &` (precedent `GPUDevice(Properties const &props)`).
- `Filesystem` (`include/Sdlx/Filesystem.h`): paths are `char const *`; `globDirectory(char const *path, char const *pattern = nullptr, SDL_GlobFlags flags = 0)` returns `std::vector<std::string>` (empty on failure).
- `ScopedHint` (`include/Sdlx/Hints.h`) sets a hint and restores it when it ends; tests may use it.

### SDL facts (verified in `build/_deps/sdl3-src` at `release-3.4.20`)
- `src/storage/SDL_storage.c`:
  - `struct SDL_Storage { SDL_StorageInterface iface; void *userdata; }`. No global list, no properties, no subsystem.
  - `CHECK_STORAGE_MAGIC()` (lines 51-60): `CHECK_PARAM(!storage)` → `SDL_SetError("Invalid storage container")`. Every function except the open functions and `SDL_GetStorageFileSize` starts with it. `CHECK_PARAM` is compiled out under `SDL_DISABLE_INVALID_PARAMS`, so these checks may be absent.
  - `ValidateStoragePath(path)` (lines 66-87): if the path contains a backslash character, error text (runtime string, one backslash) is `Windows-style path separators ('\') not permitted, use '/' instead.` — written in C/C++ source as the literal `"Windows-style path separators ('\\') not permitted, use '/' instead."`. Else `Relative paths not permitted` if any path element is `.` or `..`: scanning each `/`, the text starting at the previous element begins with `./` or `../`; or the last element equals `.` or `..`. Else valid. Copy the C function's logic exactly (lines 66-87).
  - Read/Write/CreateDirectory/Remove/GetPathInfo check `CHECK_PARAM(!path)` → `SDL_InvalidParamError("path")` and `CHECK_PARAM(!ValidateStoragePath(path))` (CHECK_PARAM only). Read: `CHECK_PARAM(length > 0 && !destination)` → `SDL_InvalidParamError("destination")`. Write: `CHECK_PARAM(length > 0 && !source)` → `SDL_InvalidParamError("source")`. Rename/Copy: `CHECK_PARAM(!oldpath)` → `"oldpath"`, `CHECK_PARAM(!newpath)` → `"newpath"`, then ValidateStoragePath on both unconditionally. Enumerate/Glob: NULL path means `""` (the root), ValidateStoragePath unconditional.
  - `SDL_InvalidParamError("x")` sets `Parameter 'x' is invalid`. `SDL_Unsupported()` sets `That operation is not supported` and returns false.
  - A NULL interface slot: functions return `SDL_Unsupported()` (space_remaining: sets it and returns 0); `ready` NULL → true; `close` NULL → nothing.
  - `SDL_OpenStorage(iface, userdata)` (lines 182-202): `CHECK_PARAM(!iface)` → `"iface"`; `CHECK_PARAM(iface->version < sizeof(*iface))` → `Invalid interface, should be initialized with SDL_INIT_INTERFACE()`; copies the interface; returns NULL only if calloc fails (then close is never called).
  - `SDL_CloseStorage` (lines 204-215): calls `iface.close(userdata)` if set, then ALWAYS `SDL_free(storage)`, returns close's result. A failed close still frees; the handle is invalid afterwards either way.
  - `SDL_GetStorageFileSize` (lines 227-242) = `SDL_GetStoragePathInfo` then `*length = info.size` (0 on failure; `length` may be NULL).
  - `SDL_GetStoragePathInfo` (lines 387-410): zeroes `*info` (or a dummy if `info` is NULL) BEFORE any check.
  - `SDL_GlobStorageDirectory` (lines 434-447): returns a single allocation the caller frees with `SDL_free`; `count` gets the item count; results are paths relative to `path`, `/`-separated; built on the storage's enumerate + info.
  - `SDL_OpenTitleStorage(override, props)` / `SDL_OpenUserStorage(org, app, props)`: the driver list is chosen by hint `SDL_HINT_STORAGE_TITLE_DRIVER` / `SDL_HINT_STORAGE_USER_DRIVER`; with a hint naming no driver, error is `<hint value> not available` (e.g. `sdlx-test-none not available`); without a hint and with every driver failing: `No available title storage driver` / `No available user storage driver`. User drivers in this build: `steam` (compiled in: `SDL_STORAGE_STEAM 1`; fails harmlessly without the Steam library), then `generic`. Title drivers: `generic` only.
- `src/storage/generic/SDL_genericstorage.c` (the only backend tests reach):
  - title (`GENERIC_Title_Create`): base = `override` (+ `/` if it lacks a trailing separator; `""` stays empty), or `SDL_GetBasePath()` (strdup'd copy) when `override` is NULL. Title interface supports ONLY close, enumerate, info, read_file; write/mkdir/remove/rename/copy/space_remaining fail with `That operation is not supported`.
  - user (`GENERIC_User_Create`): base = `SDL_GetPrefPath(org, app)`, which CREATES the org/app directories. `SDL_GetPrefPath` checks `app` only with `CHECK_PARAM(!app)` → `Parameter 'app' is invalid`; NULL `org` means `""`.
  - file (`GENERIC_OpenFileStorage(path)`): NULL or `""` path → filesystem ROOT (`C:/` on Windows, `/` elsewhere); a relative path is prefixed with `SDL_GetCurrentDirectory()`; a `/` is appended if missing. The directory is not checked for existence: open succeeds, later operations fail.
  - read (lines 117-140): opens with `SDL_IOFromFile(fullpath, "rb")` and succeeds iff `SDL_ReadIO(stream, destination, length) == length`; a length LARGER than the file fails with `File length did not exactly match the destination length`; a SMALLER length reads a prefix and succeeds. `length > SDL_SIZE_MAX` → `Read size exceeds SDL_SIZE_MAX`. SDL documents that `length` must equal the file size exactly (get it with `SDL_GetStorageFileSize`).
  - write: creates/truncates the file (`"wb"`), does NOT create parent directories. mkdir is not recursive.
  - enumerate (lines 58-102): calls `SDL_EnumerateDirectory(base + path, ...)` synchronously and hands the callback `dirname` with the storage base stripped (a trailing `\` turned into `/` on Windows) and `fname`. `SDL_EnumerateDirectory` checks the callback only with `CHECK_PARAM(!callback)` → `Parameter 'callback' is invalid`. Callback returns `SDL_ENUM_CONTINUE`, `SDL_ENUM_SUCCESS` (stop, result true) or `SDL_ENUM_FAILURE` (stop, result false).
  - space remaining: always `SDL_MAX_UINT64`.
  - none of it needs `SDL_Init`: it calls only filesystem and I/O-stream functions.
- `SDL_Quit` (`src/SDL.c`) never mentions storage: it does not close, free or invalidate storages, and a storage opened before it keeps working afterwards. Hence (deliverable 3) `Storage` has NO session check, NO observation and NO subsystem hold: only its owner closes a storage (same reasoning as `IOStream`'s owner).
- `SDL_StorageReady` header doc: poll it at intervals until true; spin-waiting is discouraged because a backend may depend on a synchronous message loop. SDL offers no readiness event.

### Commands
- Windows gate (Git Bash, repo root): `bash tools/build-and-test.sh` — configures `build/` with CI settings if needed (preset `ci`, warnings as errors, tests on, header verification), builds Release, builds `Sdlx_verify_interface_header_sets` (each public header compiles alone), runs all tests serially. Exit 0 = pass. Takes several minutes.
- worker build (inside a worktree, which has no build tree): `bash tools/build-and-test.sh <short absolute build dir outside the worktree, e.g. C:/Users/John/sb/m8-<step>>` — reuses the primary checkout's fetched sources; use a FRESH build dir per step (the test glob has no CONFIGURE_DEPENDS, so an old tree misses new test files).
- Linux gate: `bash tools/check-linux.sh` (builds and tests in WSL Ubuntu; exit 0 = pass).
- coverage: `cmake -DHEADERS=SDL_storage.h -P tools/SdlCoverage.cmake` exits 1 listing `missing SDL_storage.h <function>` for any function neither called (`name(` appearing under `src/` or `include/Sdlx/`) nor listed in `docs/sdl-exclusions.txt`.
- single test: `ctest --test-dir <build dir> -C Release -R '^Storage' --output-on-failure`; executable `<build dir>/test/Release/Sdlx_StorageTest.exe --gtest_filter=Suite.Test`.

## Constraints

### Public API (decided; implement exactly)
`include/Sdlx/Storage.h` declares two classes in namespace `Sdlx`; it includes `<SDL3/SDL.h>`, `"Properties.h"`, `<cstddef>`, `<functional>`, `<memory>`, `<optional>`, `<string>`, `<vector>` (everything it uses).

`class StorageInterface` (abstract base for custom storage; model `IOStreamInterface`):
- `StorageInterface() = default;` copy constructor and copy assignment `= delete`; `virtual ~StorageInterface() = 0;` defined `= default` in `src/Storage.cpp`.
- virtuals, each with a default that behaves exactly as SDL does when the slot is NULL:
  - `virtual bool close();` — default returns true. Called once when SDL closes the storage; Sdlx deletes the object right after. Its result is `SDL_CloseStorage`'s.
  - `virtual bool ready();` — default returns true.
  - `virtual bool enumerateDirectory(char const *path, SDL_EnumerateDirectoryCallback callback, void *userdata);` — default `return SDL_Unsupported();`. Must call `callback(userdata, dirname, fname)` only before it returns (`@warning`).
  - `virtual bool getPathInfo(char const *path, SDL_PathInfo *info);` — default unsupported.
  - `virtual bool readFile(char const *path, void *destination, Uint64 length);` — default unsupported.
  - `virtual bool writeFile(char const *path, void const *source, Uint64 length);` — default unsupported.
  - `virtual bool createDirectory(char const *path);` — default unsupported.
  - `virtual bool removePath(char const *path);` — default unsupported.
  - `virtual bool renamePath(char const *oldpath, char const *newpath);` — default unsupported.
  - `virtual bool copyFile(char const *oldpath, char const *newpath);` — default unsupported.
  - `virtual Uint64 getSpaceRemaining();` — default `SDL_Unsupported(); return 0;`.
- class doc: called on the thread that calls the `Storage` function; paths arrive already validated by SDL (`/`-separated, relative, never NULL); behind noexcept trampolines, so a throwing override terminates the program (`@warning`).

`class Storage` (move-only owner; also a borrowed handle; or empty). Members `SDL_Storage *storage_ = nullptr;` and `bool owns_ = false;`. All functions `noexcept`.
- factories (`[[nodiscard]] static Storage ...`), each empty on failure (`SDL_GetError`):
  - `openTitle(char const *override = nullptr)` and `openTitle(char const *override, Properties const &props)` → `SDL_OpenTitleStorage(override, props or 0)`. `override` nullptr = the application's base path. Read-only storage.
  - `openUser(char const *org, char const *app)` and `openUser(char const *org, char const *app, Properties const &props)` → `SDL_OpenUserStorage`. Sdlx refuses `app == nullptr` first with `SDL_InvalidParamError("app")` (SDL checks it only with CHECK_PARAM, deep in `SDL_GetPrefPath`). Doc: the generic backend creates the preference directory.
  - `openFile(char const *path)` → `SDL_OpenFileStorage(path)`. Doc (`@warning`): nullptr or `""` opens the filesystem root; a relative path is relative to the current directory; the directory need not exist.
  - `open(std::unique_ptr<StorageInterface> iface)` → `iface == nullptr`: `SDL_InvalidParamError("iface")`, empty. Else an `SDL_StorageInterface adapter; SDL_INIT_INTERFACE(&adapter);` with every slot set to a static noexcept trampoline in `src/Storage.cpp` (anonymous namespace) that casts userdata to `StorageInterface *` and forwards; close trampoline = call `close()`, `delete` the object, return the result. `SDL_OpenStorage(&adapter, iface.get())`: on failure let the `unique_ptr` delete the object (close NOT called); on success `iface.release()`. Net guarantee: the object is closed and deleted exactly once, or (open failure) deleted without close.
  - `borrow(SDL_Storage *storage)` → non-owning handle; never closes. No observation is possible (a storage has no properties): `@warning` the storage must stay open while the handle is used.
- `explicit Storage(SDL_Storage *storage = nullptr) noexcept` adopts (owns if non-null); destructor closes if owning (result ignored); copy deleted; move constructor; move assignment closes the old storage; `SDL_Storage *get() const noexcept`; `bool owns() const noexcept`; `SDL_Storage *release() noexcept` (caller must `SDL_CloseStorage`); `void reset(SDL_Storage *storage = nullptr) noexcept` (closes the owned one, result ignored, then adopts); `bool close() noexcept` (owning: returns `SDL_CloseStorage`'s result and leaves the Storage empty even when it returns false; borrowed: forgets without closing, returns true; empty: true); `void swap(Storage &other) noexcept`; `friend void swap(Storage &a, Storage &b) noexcept { a.swap(b); }`; `explicit operator bool() const noexcept { return storage_ != nullptr; }`. `get()` may be inline (no kernel).
- operations (const = does not modify the stored data):
  - `bool isReady() const` → `SDL_StorageReady`.
  - `bool waitUntilReady(Sint32 timeoutMS) const` — polls `SDL_StorageReady` every 1 ms with `std::this_thread::sleep_for(std::chrono::milliseconds(1))`, measuring with `std::chrono::steady_clock`; returns true as soon as ready; `timeoutMS == 0` checks once; `timeoutMS < 0` waits without limit; on timeout returns false with `SDL_SetError("The storage is not ready")`. Do NOT use `SDL_Delay` or `SDL_GetTicks` (standard-library-covered functions are excluded). Doc: SDL has no readiness event; a backend that needs the event loop never becomes ready while the calling thread waits here (`@warning`).
  - `bool getFileSize(char const *path, Uint64 *length) const` → `SDL_GetStorageFileSize` (`length` may be nullptr; set to 0 on any failure, Sdlx's checks included).
  - `bool getPathInfo(char const *path, SDL_PathInfo *info = nullptr) const` → `SDL_GetStoragePathInfo` (zero `*info` before Sdlx's own checks, as SDL does).
  - `bool readFile(char const *path, void *destination, Uint64 length) const` → `SDL_ReadStorageFile`. Doc: `length` must be the file's exact size.
  - `std::optional<std::vector<Uint8>> readFile(char const *path) const` — `SDL_GetStorageFileSize`, then refuse a size above `std::vector<Uint8>().max_size()` or `SIZE_MAX` with `SDL_SetError("Read size exceeds SDL_SIZE_MAX")`, allocate (catch `std::bad_alloc` → `SDL_OutOfMemory()`, `std::nullopt`), then `SDL_ReadStorageFile` with that exact size; `std::nullopt` on any failure. An empty file gives an empty vector (pass length 0). Doc: a file that changes size between the query and the read fails or reads a prefix.
  - `bool writeFile(char const *path, void const *source, Uint64 length)` → `SDL_WriteStorageFile`; `bool writeFile(char const *path, std::vector<Uint8> const &data)` → same with `data.data(), data.size()`. Doc: parent directories are not created.
  - `bool createDirectory(char const *path)` → `SDL_CreateStorageDirectory` (not recursive).
  - `using EnumerateCallback = std::function<SDL_EnumerationResult(char const *dirname, char const *fname)>;` `bool enumerateDirectory(char const *path, EnumerateCallback const &callback) const` → `SDL_EnumerateStorageDirectory(get(), path, trampoline, const_cast<EnumerateCallback *>(&callback))` (the trampoline casts userdata back to `EnumerateCallback const *` and calls it). nullptr or `""` path = root. Sdlx refuses an empty `callback` with `SDL_InvalidParamError("callback")`. The trampoline is `noexcept` and the callback runs synchronously on the calling thread, before `enumerateDirectory` returns (so userdata may point at the caller's `std::function`; nothing is stored). Return values: `SDL_ENUM_CONTINUE` go on, `SDL_ENUM_SUCCESS` stop with true, `SDL_ENUM_FAILURE` stop with false.
  - `bool removePath(char const *path)` → `SDL_RemoveStoragePath`.
  - `bool renamePath(char const *oldpath, char const *newpath)` → `SDL_RenameStoragePath`.
  - `bool copyFile(char const *oldpath, char const *newpath)` → `SDL_CopyStorageFile`.
  - `Uint64 getSpaceRemaining() const` → `SDL_GetStorageSpaceRemaining` (0 on failure).
  - `[[nodiscard]] std::vector<std::string> globDirectory(char const *path = nullptr, char const *pattern = nullptr, SDL_GlobFlags flags = 0) const` → `int count = 0; return detail::takeStrings(SDL_GlobStorageDirectory(get(), path, pattern, flags, &count), count);` (empty on failure). nullptr path = root; nullptr pattern = everything; results relative to `path`, `/`-separated.

### Sdlx checks before SDL (deliverable 4; SDL checks these only with CHECK_PARAM)
Applied in `src/Storage.cpp` in this order, each failing with SDL's exact message and SDL's failure value (false, 0, nullopt, empty vector, empty Storage), making no SDL call:
1. every operation on an empty `Storage` (`get() == nullptr`): `SDL_SetError("Invalid storage container")`.
2. a required path that is nullptr (getFileSize, getPathInfo, both readFile, both writeFile, createDirectory, removePath): `SDL_InvalidParamError("path")`; renamePath/copyFile: `SDL_InvalidParamError("oldpath")` then `SDL_InvalidParamError("newpath")`. Optional paths (enumerateDirectory, globDirectory) accept nullptr.
3. every non-null path argument: a private `validatePath(char const *path)` helper replicating `ValidateStoragePath` exactly (same two messages, same rules) — applied to all functions, including those where SDL validates unconditionally (harmless; one rule).
4. readFile(caller buffer): `length > 0 && destination == nullptr` → `SDL_InvalidParamError("destination")`. writeFile(raw): `length > 0 && source == nullptr` → `SDL_InvalidParamError("source")`.
5. enumerateDirectory: empty `callback` → `SDL_InvalidParamError("callback")`.
6. openUser: `app == nullptr` → `SDL_InvalidParamError("app")`; open: null `iface` → `SDL_InvalidParamError("iface")`.

### Lifetime (deliverable 3)
- No session check, no `ObjectState` observation, no `SubsystemHold`: `SDL_Quit` leaves storages valid (fact above) and only the owner closes one. A `Storage` works with SDL never initialized and keeps working after `SDL_Quit`; its destructor then still calls `SDL_CloseStorage`.
- Never call `SDL_CloseStorage(nullptr)` (it would overwrite `SDL_GetError`).

### Coverage and exclusions
- All 17 `SDL_storage.h` functions must be called from `src/Storage.cpp` (or the header): `SDL_OpenTitleStorage`, `SDL_OpenUserStorage`, `SDL_OpenFileStorage`, `SDL_OpenStorage`, `SDL_CloseStorage`, `SDL_StorageReady`, `SDL_GetStorageFileSize`, `SDL_ReadStorageFile`, `SDL_WriteStorageFile`, `SDL_CreateStorageDirectory`, `SDL_EnumerateStorageDirectory`, `SDL_RemoveStoragePath`, `SDL_RenameStoragePath`, `SDL_CopyStorageFile`, `SDL_GetStoragePathInfo`, `SDL_GetStorageSpaceRemaining`, `SDL_GlobStorageDirectory`. Nothing is excluded.
- `docs/sdl-exclusions.txt`: delete the line `deferred SDL_storage.h     3.2` (line 75); add nothing. The file must not contain `;`, `[` or `]`.

### Tests (deliverable 5)
- files: `test/StorageTest.cpp` (suites `StorageTest`, `StorageInterfaceTest`, ...), `test/StorageLifetimeTest.cpp` (suites `StorageLifetime` and `StorageLifetimeSdlBehavior`), and a shared helper header `test/StorageTestInterface.h` (a `StorageInterface` subclass backed by an in-memory `std::map<std::string, std::vector<Uint8>>` plus a directory set, implementing every virtual, with counters — shared through `std::shared_ptr` so a test reads them after the object is deleted — for `close` calls and destructor runs, a configurable `close` result, and a `ready` that turns true after N calls or never). Every suite name starts with `Storage`.
- temp directories: each test that touches disk creates a unique directory under `std::filesystem::temp_directory_path()` (name `SdlxStorageTest_<test name>_<counter or random>`), passes it to `Storage::openFile` / `openTitle` as `dir.u8string()` (UTF-8), and removes it with `std::filesystem::remove_all` in the fixture's `TearDown` (error_code overload). Tests write ONLY there.
- forbidden: no test opens user storage successfully (it would create the real preference directory): `openUser` is tested only with `app == nullptr` (Sdlx's check; assert `SDL_GetError()` is `Parameter 'app' is invalid`) and with `SDL_HINT_STORAGE_USER_DRIVER` set to `sdlx-test-none` (error `sdlx-test-none not available`; restore the hint, e.g. with `ScopedHint`). `openTitle` is only read from (`openTitle(dir)` over a temp dir filled with `std::ofstream` or a file storage; `openTitle()` over the base path: only `isReady`/`getPathInfo`/`globDirectory`); its unsupported writes may be asserted to fail with `That operation is not supported`. Never `openFile(nullptr)` / `openFile("")` followed by a write.
- coverage to write: every factory (success and failure), every operation's success path on `openFile`, every Sdlx check with its exact message (assert `SDL_GetError()` text), empty and moved-from `Storage`, `borrow` (never closes), `release` (test then calls `SDL_CloseStorage`), `reset`, `close` result, `swap`, `readFile` vector form incl. empty file and missing file, `waitUntilReady` (ready after N polls → true; never ready with a 20 ms timeout → false and `The storage is not ready`; timeout 0), `enumerateDirectory` stopping early (`SDL_ENUM_SUCCESS` → true, `SDL_ENUM_FAILURE` → false), `globDirectory` with pattern and `SDL_GLOB_CASEINSENSITIVE` (compare sorted results; do not assert exact `dirname` strings in enumerate — compare `fname` sets), custom interface: every operation forwarded, defaults return `That operation is not supported`, `open(nullptr)` fails, close called exactly once and destructor exactly once (via destruction, `reset`, `close`, move assignment), `close` returning false is returned by `Storage::close` and the object is still deleted.
- `StorageLifetime`: a `Storage` used with SDL never initialized (`SDL_WasInit(0) == 0`); a file storage and a custom storage opened inside `SDL_Init(0)`…`SDL_Quit()` still read/write after the quit and close cleanly (custom close count 1); destroying after `SDL_Quit` makes the close call.
- `StorageLifetimeSdlBehavior` (raw SDL calls; re-run when the SDL pin moves): `SDL_OpenFileStorage` works without `SDL_Init`; a storage stays usable across `SDL_Quit`; `SDL_CloseStorage` on an `SDL_OpenStorage` storage whose close returns false returns false and calls close exactly once; `SDL_ReadStorageFile` with a length larger than the file fails with `File length did not exactly match the destination length`; the title storage refuses writes with `That operation is not supported`.
- platform edge cases not to assert (they differ or are unverified across Windows/Linux): the result of removing a missing path (Windows returns true), creating an existing directory, removing a non-empty directory, renaming onto an existing file; the exact `dirname` passed to enumerate callbacks; the exact OS error text of a failed open/read (assert only `false`/`nullopt` and a non-empty `SDL_GetError()`).
- any wait loop in a test has a timeout. No windows, no UI, no hardware; tests need no video.

### Code style
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (CI builds warnings as errors). Every public header compiles on its own.
- Doxygen `//!` comments on every public declaration, `@param` for every parameter, `@return` where useful, `@warning` for unenforceable rules; zero Doxygen warnings. A file starts with a one-line `//` comment saying what it is (see `include/Sdlx/IOStream.h` line 1).
- clang-format style: Microsoft, 120 columns (`.clang-format`); braces on their own lines; 4-space indent.
- naming: PascalCase types; camelCase functions; members camelCase with `_` suffix (`storage_`, `owns_`); file-scope variables `g_` prefix, static locals/class statics `s_`; constants/enums UPPER_SNAKE_CASE.
- no exceptions escape (functions are `noexcept`; catch `std::bad_alloc` where allocating). Returned memory: `std::string`, `std::vector`, never a raw pointer to free. No wrapper stores a raw pointer to another wrapped object.
- never run a formatter over `docs/`.

### Documentation (per milestone)
- `README.md` `## Status` list: one bullet after the `- Filesystem (...)` bullet (line 48): storage containers (`Storage`: title, user, file or custom `StorageInterface` storage; ready wait; read into a vector or buffer, write, directories, enumerate, glob, rename, copy, path info, space).
- `AGENTS.md`: add `Storage` to the RAII wrapper list in the first paragraph and say `StorageInterface` is the abstract base for custom storage (like `IOStreamInterface`); add one "Things that aren't obvious" bullet `- **`Storage` and `StorageInterface` (`Storage.h`, `SDL_storage.h`):** ...` covering: no session check/observation/hold because `SDL_Quit` leaves storages alone and only the owner closes; `SDL_CloseStorage` always frees, even when close fails; `open` deletes the interface once after `close`, or without `close` if SDL refuses; the Sdlx checks (with messages) and why (CHECK_PARAM); `readFile` needs the exact size; title storage is read-only; `openFile(nullptr/"")` is the root; `openUser` creates the pref directory, so tests never open it successfully; `waitUntilReady` polls; enumerate callback is synchronous; test files and suites.
- `DEVELOPMENT.md` `## Architecture`: one line `- **Storage** (`Storage.h`): ...` next to the `- **Filesystem**` line (line 136). Nothing about progress.
- `CMakeLists.txt` `project(... VERSION 0.0.1 ...)` is NOT changed.

### Process
- the host runs low on memory with concurrent builds: only one build at a time.
- git: never push; never `sudo`.
- an SDL behavior contradicting this brief is a finding: stop and report it with evidence; do not work around it.

## Assumptions
- SDL stays pinned at `release-3.4.20`; the SDL facts above hold for it.
- The Steam library is absent on the test hosts, so the `steam` user driver fails and tests never reach it (they set `SDL_HINT_STORAGE_USER_DRIVER` or fail Sdlx's `app` check first).
- `std::filesystem::temp_directory_path()` is writable on Windows and in WSL.

## Out of scope
- `SDL_asyncio.h` and every other deferred header; the file operations of `SDL_filesystem.h` (stay excluded).
- recursive directory creation, path-separator conversion, or any behavior SDL does not provide.
- changing CI workflows, `CMakePresets.json`, the version, or converting existing tests.
- testing a real Steam or user storage.

## Definition of Done (project)
```dod
# Re-configure build so new test files are globbed
cmd: cmake -S . -B build > /dev/null
expect: exit 0
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Header is no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_storage\.h' docs/sdl-exclusions.txt
expect: exit 0
# Header is wrapped or excluded
cmd: cmake -DHEADERS=SDL_storage.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Storage' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Storage\.h' CMakeLists.txt && grep -q 'Storage' README.md && grep -q 'StorageInterface' AGENTS.md
expect: exit 0
```
