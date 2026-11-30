# expansion-m9 — Brief

## Goal
Wrap SDL3's `SDL_asyncio.h` (asynchronous file I/O) in a new public header `include/Sdlx/AsyncIO.h`: a copyable queue share `AsyncIOQueue`, a move-only file handle `AsyncIO` bound to one queue, a result value `AsyncIOOutcome`, and a free function `loadFileAsync`, so that every buffer, user value and SDL handle lives until SDL is done with it. Then delete `deferred SDL_asyncio.h` from `docs/sdl-exclusions.txt` and document the classes.

## Context

### Repository and commands
- repo root: `C:\Users\John\Projects\Sdlx` (Git Bash: `/c/Users/John/Projects/Sdlx`; WSL: `/mnt/c/Users/John/Projects/Sdlx`). Working branch `milestone/9-async-io`.
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping SDL3 (pinned `release-3.4.20`; sources at `build/_deps/sdl3-src/`, read-only) in RAII classes. Version 0.0.1; the public API may break.
- Windows gate (configures with CI settings if needed, builds Release with warnings as errors, builds `Sdlx_verify_interface_header_sets` so every public header compiles alone, runs all tests): `bash tools/build-and-test.sh` (primary tree `build/`). In a worker worktree pass a short build dir outside the worktree: `bash tools/build-and-test.sh ~/sb/<name>`; it reuses the primary checkout's fetched sources.
- Linux gate (same, inside WSL Ubuntu, headless): `bash tools/check-linux.sh`.
- The test glob in `test/CMakeLists.txt` (`file(GLOB SOURCES "*.cpp")`) has no CONFIGURE_DEPENDS: after adding a test file, re-configure (`cmake -S . -B build > /dev/null`, or `touch test/CMakeLists.txt`) before building, or the new file is not built.
- Run one test: `ctest --test-dir build -C Release -R '^AsyncIOTest\.' --output-on-failure`. Test executables: `build/test/Release/Sdlx_<file name>.exe`; ctest names are `<Suite>.<Test>`.
- Coverage check: `cmake -DHEADERS=SDL_asyncio.h -P tools/SdlCoverage.cmake` exits non-zero if a function declared by `SDL_asyncio.h` is neither called in `src/` or `include/Sdlx/` nor listed `excluded` in `docs/sdl-exclusions.txt`.
- Host memory: never run more than one build or test command at a time.
- clang-format is not on PATH: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <files>` (repo `.clang-format`: Microsoft style, 120 columns). Format only the C++ files you changed; never run a formatter on `docs/*.md`.

### File convention
- class files: `include/Sdlx/AsyncIO.h` (public, installed), `src/AsyncIO.cpp`, tests `test/AsyncIOTest.cpp` and `test/AsyncIOLifetimeTest.cpp`.
- `CMakeLists.txt`: add `include/Sdlx/AsyncIO.h` to the `set(PUBLIC_HEADERS` list (line 140 at commit 2b0713d; the list is alphabetical, so it goes first, before `include/Sdlx/AudioDevice.h`) and `src/AsyncIO.cpp` to the `set(SOURCES` list (line 196; alphabetical, before `src/AudioDevice.cpp`). Line numbers shift with edits; re-find with `grep -n 'set(PUBLIC_HEADERS\|set(SOURCES' CMakeLists.txt`.
- sources include headers by bare name (`#include "AsyncIO.h"`, `#include "Lifetime.h"`); tests include public headers as `#include <Sdlx/AsyncIO.h>` and may include internal headers by bare name (`src/` is on the test include path).
- no new internal header is needed: the task-record registry is file-local to `src/AsyncIO.cpp`.

### Public/internal header rule (enforced by `Sdlx_verify_interface_header_sets` and the project DoD)
- Internal headers live in `src/` (`Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`), are not installed, and NO file in `include/Sdlx/` includes them, directly or indirectly.
- A public header names an internal type only by forward declaration in its own block, and stores it behind `std::shared_ptr`:
  ```cpp
  namespace detail
  {
  template <typename T> struct SharedBlock;
  } // namespace detail
  ...
  std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>> shared_; //!< The share; null if empty.
  ```
- In the source, build a share as `detail::Shared<SDL_AsyncIOQueue> shared(queue, destroyQueue);` and move it into the member (`shared_ = std::move(shared);` — an rvalue `Shared` converts to the stored pointer). Read it with `detail::sharedGet(shared_)` (nullptr when empty or when the session changed) and release with `detail::sharedRelease(shared_)`. Any member that needs a complete internal type (`get()`, `operator bool`, anything calling `isCurrentSession`/`sharedGet`) is defined in `src/AsyncIO.cpp`, never inline in the header.
- Public helpers available to the header: `Memory.h` (`SdlPtr<T>` = `std::unique_ptr<T, SdlDeleter>`, deleter calls `SDL_free`; `SdlPtr<Uint8[]>` for byte buffers), `ErrorSaver.h` (`ErrorSaver`: move-only guard that copies `SDL_GetError()` when made and restores it when it ends).

### Kernel facts used (`src/Lifetime.h`, namespace `Sdlx::detail`)
- `std::uint64_t currentSession()`: the current SDL session number; 0 means it could not be determined (treat as failure). `bool isCurrentSession(std::uint64_t)`. The session advances when `SDL_Quit` runs. Works without `SDL_Init`.
- `template <typename T> class Shared`: `Shared(T *object, Destroy destroy)` where `Destroy = void(SDLCALL *)(T *)`; the last copy calls `destroy(object)` unless released or the session changed (then nothing is called: the object leaks). If `currentSession()` is 0 or allocation fails, it calls `destroy(object)` at once and is empty. `SharedBlock<T>` holds `object`, `destroy`, `session`, `released`. `sharedGet(block)`, `sharedRelease(block)` (disowns for every copy).
- Kernel and file-local statics must never be destroyed (allocate with `new`, never delete), so wrappers with static storage duration still work at exit.
- Closest existing classes to copy the shape from: `GPUDevice` (`include/Sdlx/GPUDevice.h`, `src/GPUDevice.cpp`: an Sdlx share stored as `std::shared_ptr<detail::SharedBlock<SDL_GPUDevice>>`) and `Timer` (`include/Sdlx/Timer.h`, `src/Timer.cpp`: a move-only object that records `session_` at creation and whose `get()` returns 0 after `SDL_Quit`).

### SDL facts (read in `build/_deps/sdl3-src` at `release-3.4.20`; line numbers are from that tag)
`SDL_asyncio.h` declares 11 functions; all are wrapped (called from `src/AsyncIO.cpp`):
`SDL_AsyncIOFromFile`, `SDL_GetAsyncIOSize`, `SDL_ReadAsyncIO`, `SDL_WriteAsyncIO`, `SDL_CloseAsyncIO`, `SDL_CreateAsyncIOQueue`, `SDL_DestroyAsyncIOQueue`, `SDL_GetAsyncIOResult`, `SDL_WaitAsyncIOResult`, `SDL_SignalAsyncIOQueue`, `SDL_LoadFileAsync`.

`SDL_AsyncIOOutcome` fields: `asyncio`, `type` (`SDL_AsyncIOTaskType`: `SDL_ASYNCIO_TASK_READ`, `_WRITE`, `_CLOSE`), `result` (`SDL_AsyncIOResult`: `SDL_ASYNCIO_COMPLETE`, `SDL_ASYNCIO_FAILURE`, `SDL_ASYNCIO_CANCELED`), `buffer`, `offset`, `bytes_requested`, `bytes_transferred`, `userdata`.

| # | Fact | Where (`src/io/` unless noted) |
|---|---|---|
| F1 | `SDL_AsyncIOFromFile` checks `file` and `mode` only with `CHECK_PARAM` (compiled out by `SDL_DISABLE_INVALID_PARAMS`), message `Parameter 'file' is invalid` / `Parameter 'mode' is invalid`; modes `r`, `w`, `r+`, `w+` only, else `Unsupported file mode`. | `SDL_asyncio.c:46-60` |
| F2 | `SDL_GetAsyncIOSize`, `SDL_ReadAsyncIO`, `SDL_WriteAsyncIO` check `asyncio`, `ptr` (null even when size is 0), `queue` only with `CHECK_PARAM`, messages `Parameter 'asyncio' is invalid`, `Parameter 'ptr' is invalid`, `Parameter 'queue' is invalid`. `SDL_WriteAsyncIO` takes `void *` but only reads it. | `SDL_asyncio.c:86-111` |
| F3 | A task may complete on another thread before `SDL_ReadAsyncIO`/`SDL_WriteAsyncIO` returns; another thread may take its result from the queue at once. | `SDL_asyncio.c:126`, `generic/SDL_asyncio_generic.c` (threadpool) |
| F4 | After a close was requested, new reads/writes fail with `SDL_AsyncIO is closing, can't start new tasks`; a second close fails with `Already closing`. | `SDL_asyncio.c:121-125, 163-166` |
| F5 | `SDL_CloseAsyncIO` checks `asyncio`, `queue` only with `CHECK_PARAM`. The close is itself a task reported on the given queue (type `SDL_ASYNCIO_TASK_CLOSE`). If other tasks of the handle are pending, the close is queued only when the LAST of their results is TAKEN from a queue (`GetAsyncIOTaskOutcome`), not when they finish; so a close requested with pending tasks never runs until those results are taken (or the queue is destroyed, which takes them). The handle is freed when the close result is taken; the pointer is invalid from the close request on. On failure (allocation, backend refused) the handle stays open. | `SDL_asyncio.c:153-192, 209-260` |
| F6 | `SDL_GetAsyncIOResult(queue, outcome)` and `SDL_WaitAsyncIOResult(queue, outcome, timeoutMS)` return false WITHOUT setting an error for a null queue; when no task is popped they leave `*outcome` untouched. `timeoutMS` -1 waits forever; the wait may return false early (spurious wake, or `SDL_SignalAsyncIOQueue`). Several threads may get/wait on one queue; each result goes to one thread. | `SDL_asyncio.c:263-277`, `include/SDL3/SDL_asyncio.h:416-484` |
| F7 | Hidden close: `SDL_LoadFileAsync` opens a one-shot handle, queues a read into an `SDL_malloc`ed buffer of size+1 (byte `[size]` is `'\0'`), then requests a close on the same queue with the same userdata. When that close result is popped, get/wait fill `*outcome` (`SDL_zerop` then `outcome->asyncio = NULL`, `type = SDL_ASYNCIO_TASK_CLOSE`, `userdata` = the load's userdata) and RETURN FALSE. So a get/wait can consume a task and still return false. A one-shot READ outcome has `asyncio == NULL`; every other outcome has `asyncio != NULL`. The read is always popped before its hidden close (the close is queued only when the read result is taken). | `SDL_asyncio.c:216-252, 310-343` |
| F8 | The buffer of an `SDL_LoadFileAsync` read outcome belongs to the caller, who frees it with `SDL_free` (also on failure). `bytes_requested` is the file size. `SDL_LoadFileAsync` checks `file`, `queue` only with `CHECK_PARAM`; it fails at once if the file cannot be opened. | `SDL_asyncio.c:310-343`, `include/SDL3/SDL_asyncio.h:520-524` |
| F9 | `SDL_DestroyAsyncIOQueue` blocks until every task counted on the queue finishes, takes and discards their outcomes (freeing one-shot load buffers itself), then frees the queue. It must not be called while another thread waits on the queue. A close deferred by F5 is counted only once queued, which taking the earlier results inside the loop does. | `SDL_asyncio.c:283-304`, `include/SDL3/SDL_asyncio.h:386-414` |
| F10 | `SDL_SignalAsyncIOQueue(NULL)` is a no-op; otherwise it wakes every waiter. | `SDL_asyncio.c:279-284` |
| F11 | `SDL_Quit` calls `SDL_QuitAsyncIO()` after quitting subsystems and timers and before `SDL_QuitProperties`. The generic backend's quit marks every not-yet-started task `SDL_ASYNCIO_CANCELED` and moves it to its queue's completed list, waits for running tasks to finish, and stops the threadpool. It does NOT free queues or handles and does NOT close files: open handles keep their OS file open, undelivered results stay on their queues, and calling any async I/O function on them afterwards is unsafe (threadpool state is reset; the Windows IoRing backend zeroes its function table, `windows/SDL_asyncio_windows_ioring.c:86-93`). A later session restarts the threadpool on first use. | `SDL.c:724-741`, `generic/SDL_asyncio_generic.c:233-262` |
| F12 | Async I/O needs no `SDL_Init` and no subsystem flag. | `SDL_asyncio.c` (no init check) |
| F13 | Backend: generic threadpool on Linux here (`HAVE_LIBURING_H` undefined in `build/_deps/sdl3-build/include-config-release/build_config/SDL_build_config.h:222`) and very likely on Windows (`HAVE_IORINGAPI_H` needs `NTDDI_VERSION >= NTDDI_WIN10_NI`, `SDL_sysasyncio.h:27-31`, while `core/windows/SDL_windows.h:69` sets `_WIN32_WINNT` to Win10). The io_uring and IoRing backends were not read; the design must not depend on which backend runs (with a kernel backend, I/O may still write into a buffer after `SDL_Quit`). | as cited |
| F14 | Generic backend results: a short read at end of file is `SDL_ASYNCIO_COMPLETE` with `bytes_transferred < bytes_requested`; a short write is `SDL_ASYNCIO_FAILURE`; reads of one handle are serialized. | `generic/SDL_asyncio_generic.c:68-104` |

## Constraints

### Design (fixed; implement exactly)
- D1 `AsyncIOQueue` (Sdlx share, copyable): stores `std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>> shared_`. The share's destroy function is a file-local `static void SDLCALL destroyQueue(SDL_AsyncIOQueue *queue)` in `src/AsyncIO.cpp` (D6), not `SDL_DestroyAsyncIOQueue` directly. No subsystem hold, no `borrow`/`owns` (a queue has no properties to observe). Session check comes from `Shared` (after `SDL_Quit` every copy reads empty and the queue is never destroyed: it leaks).
- D2 `AsyncIO` (move-only owner): stores the raw `SDL_AsyncIO *handle_`, `std::uint64_t session_` (recorded at open/adoption) and an `AsyncIOQueue queue_` copy (so the queue outlives the handle and its close task). Bound to that one queue: every read, write and close reports there. `get()` returns nullptr when empty or when `!detail::isCurrentSession(session_)`. Its destructor, `reset()` and move assignment request SDL's asynchronous close (`flush` false, empty user value) on `queue_` unless `get()` is nullptr; after `SDL_Quit` they make no SDL call (the handle and its OS file leak, F11). They run the close under an `ErrorSaver` so `SDL_GetError` is unchanged. No `borrow`/`owns`.
- D3 Task records: every task Sdlx starts (read, write, close, load) gets a record in a file-local registry in `src/AsyncIO.cpp`: a never-destroyed heap object holding a `std::mutex` and `std::unordered_map<std::uintptr_t, Record>`; keys come from a counter starting at 1 and are never reused. SDL's `userdata` is the key (`reinterpret_cast<void *>(key)`), never a pointer to a C++ object. `Record`: `SDL_AsyncIOQueue *queue` (compared only, never dereferenced; set to nullptr to orphan), `std::uint64_t session`, `std::vector<Uint8> buffer` (empty unless a vector overload), `std::any userValue`.
- D4 Record order: insert the record BEFORE the SDL call (F3); if the SDL call fails, erase it (a vector overload moves the vector back into the caller's `buffer` argument, which is `std::vector<Uint8> &&`) and return false. A vector overload moves the vector into the record first and passes the record's `buffer.data()` to SDL (moving a `std::vector` keeps its heap buffer, so the pointer stays valid when the record's vector is later moved into the outcome). If inserting fails (`std::bad_alloc`), call `SDL_OutOfMemory()` and return false; in the destructor's close only, fall back to `userdata` nullptr instead.
- D5 Taking a result (`getResult`, `waitResult`, and the drain in D6): before each SDL call set `outcome.asyncio` to a file-local sentinel (`reinterpret_cast<SDL_AsyncIO *>(&s_sentinel)` of a static `char`, never dereferenced). SDL returns true → convert (D7). SDL returns false and `outcome.asyncio == nullptr` → a hidden `SDL_LoadFileAsync` close was consumed (F7): discard it and try again (getResult: immediately; waitResult: with the remaining time, computed from a `std::chrono::steady_clock` deadline; -1 stays -1; when no time remains, return nullopt). SDL returns false and the sentinel is unchanged → no result (timeout, signal or spurious wake): return nullopt, error unchanged.
- D7 Conversion SDL outcome → `AsyncIOOutcome`: copy `type`, `result`, `offset`, `bytes_requested`, `bytes_transferred`, `pointer = outcome.buffer`. Look the key (`userdata`) up; if a record with that key exists, erase it under the lock and move its `buffer` and `userValue` into the outcome (destroy nothing under the lock). A READ outcome with `asyncio == nullptr` is a `SDL_LoadFileAsync` read (F7): `data` takes `outcome.buffer` (`SdlPtr<Uint8[]>`), with or without a record. A key with no record (a task started by a raw SDL call on `get()`) gives an outcome with empty `buffer` and `userValue`.
- D6 `destroyQueue(queue)` (runs when the last `AsyncIOQueue` copy goes, only while the session is current): loop { under the lock, count records with `record.queue == queue && record.session == detail::currentSession()`; if 0 break; `SDL_WaitAsyncIOResult(queue, &outcome, -1)` with the D5 sentinel; on a popped outcome do D7 conversion and destroy the result outside the lock (a one-shot buffer is freed by its `SdlPtr`) }. Then `SDL_DestroyAsyncIOQueue(queue)` (F9) finishes tasks without records (the destructor close of D4's fallback, hidden closes, raw tasks). Records hold user values, so user-value destructors may run on the thread dropping the last share.
- D8 After `SDL_Quit`: records of tasks whose results were not taken are leaked deliberately with their vectors and user values (never destroyed), because SDL leaves the queue and its results allocated (F11) and a kernel backend may still write into the buffer (F13). Stale-session records are never counted by a later drain (D6 compares the session). `AsyncIOQueue::release()` orphans the records of that queue (sets their `queue` to nullptr, under the lock): they leak, and a later queue at the same address never waits for them.
- D9 Sdlx makes the checks SDL makes only with `CHECK_PARAM`, with SDL's messages (`SDL_InvalidParamError(name)` = `SDL_SetError("Parameter '%s' is invalid", name)`), before any SDL call and before registering a record:
  - `AsyncIO(file, mode, queue)`: null `file` → `file`; null `mode` → `mode`; empty `queue` → `queue` (in that order).
  - `AsyncIO(SDL_AsyncIO *, queue)` adopting: an empty `queue` → error `queue`, the `AsyncIO` is empty and does NOT take the handle (the caller still owns it). A null handle → empty, no error.
  - `getSize`, `read`, `write`, `close` on an empty or stale `AsyncIO` → `asyncio`.
  - raw `read`/`write` with a null buffer → `ptr` (even when size is 0); vector `read`/`write` with an empty vector → `ptr` (deterministic, whatever its capacity), vector left in the argument.
  - `getResult`/`waitResult` on an empty or stale queue → `queue` (Sdlx adds this error; SDL sets none) and nullopt. `signal` on an empty queue does nothing.
  - `loadFileAsync`: null `file` → `file`; empty queue → `queue`.
- D10 `close(flush, userValue)`: on success the `AsyncIO` becomes empty (drops `handle_` and `queue_`); on failure (F5) it is unchanged and returns false, so a later destructor retries.

### Public API (exact; `include/Sdlx/AsyncIO.h`, namespace `Sdlx`)
Includes: `"Memory.h"` (public header, included by bare name as `include/Sdlx/Clipboard.h:3` does), `<SDL3/SDL.h>`, `<any>`, `<cstdint>`, `<memory>`, `<optional>`, `<vector>`. Doxygen on every member (see Code conventions).
```cpp
//! The result of one async I/O task, taken from its queue. Move-only (it may own a buffer).
struct AsyncIOOutcome
{
    SDL_AsyncIOTaskType type = SDL_ASYNCIO_TASK_READ; //!< Read, write or close.
    SDL_AsyncIOResult result = SDL_ASYNCIO_FAILURE;   //!< Complete, failure or canceled.
    Uint64 offset = 0;                                //!< The file offset of the task.
    Uint64 bytesRequested = 0;                        //!< Bytes the task asked for (file size for loadFileAsync).
    Uint64 bytesTransferred = 0;                      //!< Bytes actually read or written.
    void *pointer = nullptr;                          //!< The buffer SDL used, as SDL reports it (nullptr for close).
    std::vector<Uint8> buffer;                        //!< A vector overload's vector, handed back unchanged in size.
    SdlPtr<Uint8[]> data;                             //!< loadFileAsync: the file, bytesTransferred bytes + '\0'.
    std::any userValue;                               //!< The value given when the task was started.
};

class AsyncIOQueue
{
  public:
    AsyncIOQueue() noexcept = default;                               // empty
    [[nodiscard]] static AsyncIOQueue create();                      // SDL_CreateAsyncIOQueue; empty on failure
    explicit AsyncIOQueue(SDL_AsyncIOQueue *queue) noexcept;         // adopt (nullptr -> empty)
    // copyable and movable (defaulted): copies share one queue
    SDL_AsyncIOQueue *get() const noexcept;                          // nullptr if empty or after SDL_Quit
    explicit operator bool() const noexcept;                         // get() != nullptr
    SDL_AsyncIOQueue *release() noexcept;                            // disown for every copy (D8); this copy empty
    void reset() noexcept;                                           // drop this copy
    void swap(AsyncIOQueue &other) noexcept;
    std::optional<AsyncIOOutcome> getResult();                       // non-blocking (D5)
    std::optional<AsyncIOOutcome> waitResult(Sint32 timeoutMS);      // -1 waits forever (D5)
    void signal() const noexcept;                                    // SDL_SignalAsyncIOQueue
  private:
    std::shared_ptr<detail::SharedBlock<SDL_AsyncIOQueue>> shared_;
};

class AsyncIO
{
  public:
    AsyncIO() noexcept;
    AsyncIO(char const *file, char const *mode, AsyncIOQueue const &queue);  // SDL_AsyncIOFromFile
    AsyncIO(SDL_AsyncIO *asyncio, AsyncIOQueue const &queue) noexcept;      // adopt (D9)
    AsyncIO(AsyncIO &&other) noexcept;
    AsyncIO &operator=(AsyncIO &&other) noexcept;                           // closes the current handle first (D2)
    AsyncIO(AsyncIO const &) = delete;
    AsyncIO &operator=(AsyncIO const &) = delete;
    ~AsyncIO();                                                             // requests close (D2)
    SDL_AsyncIO *get() const noexcept;
    explicit operator bool() const noexcept;
    AsyncIOQueue getQueue() const;                                          // copy of the bound queue (empty if empty)
    SDL_AsyncIO *release() noexcept;                                        // caller must SDL_CloseAsyncIO it; drops queue_
    void reset() noexcept;                                                  // requests close (D2); empty afterwards
    void swap(AsyncIO &other) noexcept;
    Sint64 getSize() const;                                                 // SDL_GetAsyncIOSize; -1 on failure
    bool read(void *buffer, Uint64 offset, Uint64 size, std::any userValue = {});
    bool read(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});       // reads buffer.size() bytes
    bool write(void const *buffer, Uint64 offset, Uint64 size, std::any userValue = {});
    bool write(std::vector<Uint8> &&buffer, Uint64 offset, std::any userValue = {});      // writes buffer.size() bytes
    bool close(bool flush, std::any userValue = {});                        // D10
  private:
    SDL_AsyncIO *handle_ = nullptr;
    std::uint64_t session_ = 0;
    AsyncIOQueue queue_;
};

bool loadFileAsync(char const *file, AsyncIOQueue const &queue, std::any userValue = {});  // SDL_LoadFileAsync
```
- The opening and adopting constructors read `detail::currentSession()` FIRST, after the D9 checks and before `SDL_AsyncIOFromFile`, and fail (empty, nothing opened or taken) when it is 0, as `src/Timer.cpp:28-32` does; on success they store it in `session_`. `create()` relies on `Shared` for the session.
- `write(void const *)` passes `const_cast<void *>(buffer)` (F2: SDL only reads it).
- `@warning` texts required (residual rules that cannot be enforced): a caller buffer given to raw `read`/`write` must stay valid until that task's result is taken from the queue (or the queue is destroyed, or forever after `SDL_Quit`); a user value must not hold a copy of its own queue or an `AsyncIO` bound to it (the queue would never be destroyed); tasks must be started through Sdlx — a raw SDL call on `get()` gets no record, and its `userdata` may be misread as a key; `release()` of a queue orphans its records (D8); do not adopt a handle that another `AsyncIO` owns.
- Doxygen must state: a close requested with pending tasks runs only after their results are taken (F5); destroying the last queue copy blocks until every task on it finishes (F9, D6) and destroys untaken results; after `SDL_Quit` handles and queues read as empty, make no SDL call, keep their files open and leak, and untaken results with their buffers and user values leak (D8); `waitResult` may return nullopt before the timeout (F6); the result of the destructor's close arrives on the queue as a `SDL_ASYNCIO_TASK_CLOSE` outcome with an empty user value.

### Code conventions
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (CI builds with warnings as errors).
- Errors: no exceptions escape; failures return `false`, `-1`, `std::nullopt` or an empty object, and the caller reads `SDL_GetError()`. A cleanup path never overwrites `SDL_GetError()` (no SDL call with nullptr; `ErrorSaver` around cleanup SDL calls that may fail).
- Raw pointers only in adopting constructors, `get()`, `release()` and the `pointer` field of a result. No wrapper stores a raw pointer to another wrapper.
- Naming: types PascalCase; functions and members camelCase; class member variables camelCase with `_` suffix (`handle_`); plain-struct fields no suffix (`bytesRequested`); file-scope variables `g_` prefix; class- and function-scope statics `s_` prefix; compile-time constants and enum values UPPER_SNAKE_CASE.
- Doxygen: `//!` comments, `@param` for every parameter, `@return` where non-void, `@warning` only for rules that cannot be enforced; zero Doxygen warnings. Each function's comment names the SDL function it wraps.
- Version in `CMakeLists.txt` (`VERSION 0.0.1`) is never changed. Never edit anything under `build/` or `out/`. Nothing is pushed. No `sudo`.

### Test conventions
- GoogleTest. Files: `test/AsyncIOTest.cpp` (suites `AsyncIOQueueTest`, `AsyncIOTest`, `AsyncIOLoadFileTest`), `test/AsyncIOLifetimeTest.cpp` (suites `AsyncIOLifetime`, `AsyncIOLifetimeSdlBehavior`). Every suite name starts with `AsyncIO`.
- Headless: no window, no device, no `SDL_Init` needed (F12).
- Files only under a unique temporary directory per test, made in `SetUp` as `test/StorageTest.cpp:25-45` does (`std::filesystem::temp_directory_path() / ("SdlxAsyncIO_" + <test name> + "_" + std::to_string(std::random_device{}()))`) and removed in `TearDown` with `std::filesystem::remove_all(dir, ec)` ignoring the error (a file left open after `SDL_Quit` cannot be removed on Windows).
- Every wait has a timeout: never `waitResult(-1)` or `SDL_WaitAsyncIOResult(..., -1)` in a test; loop on `waitResult(100)` (or the SDL call) until a `std::chrono::steady_clock` deadline of 10 s and `FAIL()`/`ASSERT` when it passes. Dropping the last queue copy blocks (D6) — only do it when every task on it can finish.
- Observe user-value destruction with `std::any` holding a `std::shared_ptr<int>` and a `std::weak_ptr<int>` in the test.
- `AsyncIOLifetimeSdlBehavior` asserts with raw SDL calls each SDL behavior the design relies on, so a later SDL pin move re-checks it: F5 (close deferred until earlier results are taken; read result then close result), F7 (get/wait returns false with `asyncio == NULL`, type CLOSE after the load's read result is taken — detect with a preset non-null `outcome.asyncio`), F8 (load buffer `'\0'`-terminated at `bytes_requested`, freed by the caller with `SDL_free`), F9 (`SDL_DestroyAsyncIOQueue` with a pending read returns only after the read filled the buffer), F11 (a queue made after `SDL_Quit` works: a new session runs tasks).
- Lifetime tests (`AsyncIOLifetime`) call `SDL_Quit()` directly with objects alive and assert: queue copies and handles read as empty (`get()` nullptr, `operator bool` false), `getResult` returns nullopt with `Parameter 'queue' is invalid`, destruction makes no SDL call (no crash), an untaken vector task's user value is NOT destroyed after every wrapper is gone (leaked, D8). While the session is current they assert: dropping the last queue copy with untaken results destroys their user values (D6); an `AsyncIO` keeps its queue alive after every user copy is gone, and destroying it then closes the file (the file can be removed afterwards); `release()` of a queue leaks its records' user values.

### Documentation edits (exact targets)
- `docs/sdl-exclusions.txt`: delete the line `deferred SDL_asyncio.h     3.3` (line 75 at 2b0713d). Add no `excluded` line (all 11 functions are wrapped).
- `README.md` § Status (bullets start at line 17): add one bullet after the `Storage containers` bullet (line 51), describing `AsyncIOQueue`, `AsyncIO`, `AsyncIOOutcome` and `loadFileAsync` (owned vectors handed back, `SdlPtr` for loaded files, user values as `std::any`).
- `AGENTS.md`: in the first paragraph's list of RAII wrappers add `AsyncIO` and `AsyncIOQueue` (and mention `AsyncIOOutcome` as a move-only result value); add one bullet to "Things that aren't obvious from one file" headed `**\`AsyncIO\` and \`AsyncIOQueue\` (\`AsyncIO.h\`, \`SDL_asyncio.h\`):**` stating D1-D10 and F5, F7, F9, F11 in the file's dense style, plus the test files and suites. It must contain the string `AsyncIOQueue`.
- `DEVELOPMENT.md` § Architecture component list (lines 128-140; the `- **Storage** (\`Storage.h\`)` line is 137): add one line `- **AsyncIO** (\`AsyncIO.h\`): ...` describing the components. Nothing about progress.

## Assumptions
- The generic threadpool backend runs on both hosts (F13); tests still assert only backend-independent behavior.
- Async I/O works without `SDL_Init` in a fresh process and again after `SDL_Quit` (F11, F12).
- `std::any` and `std::optional` (C++17) are acceptable in the public API.

## Out of scope
- Any SDL header other than `SDL_asyncio.h`; any change to `IOStream`, `Storage` or other existing classes.
- `borrow`/`owns` for `AsyncIO` or `AsyncIOQueue`; callbacks; an `std::future` or coroutine layer.
- Changes to CI workflows, `CMakePresets.json`, the version, or files under `build/`.
- Freeing records or closing files after `SDL_Quit` (D8 leaks them by design).

## Definition of Done (project)
```dod
# Windows build and all tests (re-configure first: the test glob has no CONFIGURE_DEPENDS)
cmd: cmake -S . -B build > /dev/null && bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL (touch forces the WSL tree to re-run the test glob)
cmd: touch test/CMakeLists.txt && bash tools/check-linux.sh
expect: exit 0
# Header is no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_asyncio\.h' docs/sdl-exclusions.txt
expect: exit 0
# Header is wrapped or excluded
cmd: cmake -DHEADERS=SDL_asyncio.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^AsyncIO' --no-tests=error
expect: exit 0
# Lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^AsyncIOLifetime' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'AsyncIO\.h' CMakeLists.txt && grep -q 'AsyncIO' README.md && grep -q 'AsyncIOQueue' AGENTS.md && grep -q 'AsyncIO' DEVELOPMENT.md
expect: exit 0
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
```
