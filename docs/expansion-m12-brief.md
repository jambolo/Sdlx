# expansion-m12 — Brief

## Goal
Wrap SDL 3.4.20's `SDL_camera.h` (15 functions) in Sdlx as `Camera` (a copyable Sdlx share with a session check that holds the camera subsystem) and `Camera::Frame` (a guard that returns every acquired frame exactly once), with headless tests, coverage accounting and documentation. Milestone 12 of the expansion project (design reference item 2.8).

## Context

### Repository and commands
- repo root: `C:/Users/John/Projects/Sdlx` (Git Bash: `/c/Users/John/Projects/Sdlx`). Working branch `milestone/12-camera`. C++17 library wrapping SDL3; namespace `Sdlx`; internal namespace `Sdlx::detail`.
- layout: public headers `include/Sdlx/<Class>.h` (installed); sources `src/<Class>.cpp`; internal headers in `src/` (not installed): `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`, `HapticState.h`; tests `test/*.cpp`, each file its own executable `Sdlx_<filename>`, tests discovered by `gtest_discover_tests`, ctest name `<Suite>.<Test>`; `test/` has `src/` on its include path.
- `CMakeLists.txt`: a new public header goes in the alphabetical `PUBLIC_HEADERS` list (starts line 140; e.g. `include/Sdlx/AudioStream.h` then `include/Sdlx/Clipboard.h` at lines 143-144, so `include/Sdlx/Camera.h` goes between them); a new source goes in the alphabetical `SOURCES` list (starts line 199; `src/Camera.cpp` between `src/AudioStream.cpp` line 202 and `src/Clipboard.cpp` line 203). Line numbers read at commit `2f24586`; edits shift them, re-locate with `grep -n`. Tests need no CMake edit (globbed), but the glob has no CONFIGURE_DEPENDS: after adding a test file run `cmake -S . -B <build dir>` before building.
- gates (one build or test command at a time; the host runs out of memory when builds overlap):
  - `bash tools/build-and-test.sh` — Windows: configures `build/` with CI settings if needed (warnings as errors, tests on, `CMAKE_VERIFY_INTERFACE_HEADER_SETS`), builds Release, builds `Sdlx_verify_interface_header_sets`, runs all tests.
  - `bash tools/build-and-test.sh <short absolute build dir outside the worktree>` — the same in a worker worktree (a worktree has no build tree; this creates one and reuses the primary checkout's fetched dependencies). Example: `bash tools/build-and-test.sh C:/b/m12s1`. After adding a new test file to an existing build dir: `cmake -S . -B <dir>` first.
  - `bash tools/check-linux.sh` — the same inside WSL Ubuntu, headless.
  - `cmake -DHEADERS=SDL_camera.h -P tools/SdlCoverage.cmake` — exits non-zero if a function of `SDL_camera.h` is neither called in `src/` or `include/Sdlx/` nor listed in `docs/sdl-exclusions.txt`.
  - single test: `ctest --test-dir build -C Release -R '^CameraTest\.' --output-on-failure`; or `build/test/Release/Sdlx_CameraTest.exe --gtest_filter=CameraTest.*`.
- SDL sources (pinned `release-3.4.20`) are at `build/_deps/sdl3-src/` (read-only; never edit anything under `build/` or `out/`). Camera code: `build/_deps/sdl3-src/src/camera/SDL_camera.c`, dummy driver `build/_deps/sdl3-src/src/camera/dummy/SDL_camera_dummy.c`, header `build/_deps/sdl3-src/include/SDL3/SDL_camera.h`.
- `docs/sdl-exclusions.txt` line 71: `deferred SDL_camera.h      2.8` (to delete).

### Kernel and helpers (internal; `src/Lifetime.h`, `src/Take.h`)
- `detail::currentSession()`, `detail::isCurrentSession(session)`: SDL session number; changes exactly when `SDL_Quit` runs.
- `detail::SubsystemHold(SDL_InitFlags flags)`: one shared `SDL_InitSubSystem` per flag; the subsystem quits when the last hold goes; a hold from before `SDL_Quit` quits nothing. Stored in a public class as `std::shared_ptr<detail::SubsystemHoldState>` (an rvalue `SubsystemHold` converts to it; `detail::SubsystemHold(ptr)` turns it back); test a stored hold with `detail::heldFlags(hold_)`. `explicit operator bool` on a `SubsystemHold` tells whether the init succeeded.
- `detail::Shared<T>(T *object, Destroy destroy)`: share of an object without an SDL count; last copy calls `destroy(object)` unless released or the session changed. Stored as `std::shared_ptr<detail::SharedBlock<T>>` (an rvalue `Shared<T>` converts; `explicit Shared(block)` turns back). `detail::sharedGet(block)` returns the object or `nullptr` (empty or session changed: this IS the session check); `detail::sharedRelease(block)` disowns the object for every copy and resets the pointer, returning the object (or `nullptr`).
- `detail::getObjectState(SDL_PropertiesID props)`: the one `ObjectState` of an SDL object, installed as pointer property `detail::STATE_PROPERTY` (`"Sdlx.lifetime.state"`) with cleanup `ObjectState::releaseHolder`; the cleanup stores `alive_ = false` (and `destroyed_ = true` if the session is current). `ObjectState::alive()`.
- `detail::takeArray(T *items, Count const &count)` (`src/Take.h`): copies an SDL-allocated array into `std::vector<T>` and `SDL_free`s it; `T` must be non-const; pass `count` as an lvalue written by the SDL call: `int count = 0; return detail::takeArray(SDL_GetCameras(&count), count);`. `detail::takeString(char *)` for SDL-allocated strings (not needed here: camera names are persistent `const char *`, copy into `std::string`).
- Pattern to copy: `GPUDevice` (`include/Sdlx/GPUDevice.h`, `src/GPUDevice.cpp`) is the existing copyable Sdlx share with a hold: members `std::shared_ptr<detail::SubsystemHoldState> hold_;` declared BEFORE `std::shared_ptr<detail::SharedBlock<SDL_GPUDevice>> shared_;` (so the share is destroyed first, while the subsystem is still up); creating code: `detail::SubsystemHold hold(FLAG); if (!hold) return; raw = SDL_Create...; if (!raw) { reset hold keeping SDL's error; return; } detail::Shared<T> shared(raw, SDL_Destroy...); if (!shared) { reset hold keeping error; return; } hold_ = std::move(hold); shared_ = std::move(shared);`. Adopting constructor takes the hold AFTER the object (if the hold fails it destroys the object). Copy constructor `= default`; copy assignment by copy-and-swap; move constructor moves members; move assignment by move-and-swap; `release()` = `sharedRelease(shared_)` then `hold_.reset()`; `reset(raw)` = if `get() == raw` and non-null do nothing, else adopt-and-swap; `swap` swaps members. GPUDevice's file-local `resetHoldKeepingError` copies `SDL_GetError()` around `hold.reset()`; Camera may use the public `Sdlx::ErrorSaver` (`include/Sdlx/ErrorSaver.h`: `ErrorSaver saver;` restores `SDL_GetError()` when it ends) instead.
- `Surface` (`include/Sdlx/Surface.h`): `static Surface Surface::borrow(SDL_Surface *)` returns a handle that never touches SDL's count and observes the surface through `getObjectState(SDL_GetSurfaceProperties(surface))`, so it reads empty once the observation ends; `get()` returns `nullptr` then. `Surface::clone() const` returns an owning `Surface(SDL_DuplicateSurface(get()))`. `Surface::reset()` empties.
- `Properties` (`include/Sdlx/Properties.h`): `static Properties Properties::borrow(SDL_PropertiesID)` returns a non-owning handle.
- Existing shapes to mirror for statics: `AudioDevice::getNumDrivers()`, `getDriverName(int)`, `getCurrentDriver()` (`src/AudioDevice.cpp` lines 354-367); `Sensor::getAll()` (`src/Sensor.cpp` line 181), `Sensor::getNameForID` (`include/Sdlx/Sensor.h` line 145). Tests to mirror: `test/SensorTest.cpp` (fixture, `firstSensor()` helper, skip-without-device tests, `SensorLifetime`/`SensorLifetimeSdlBehavior` suites).

### SDL facts (read in SDL 3.4.20 at repo commit `2f24586`, `build/_deps/sdl3-src/src/camera/SDL_camera.c`; line numbers shift between SDL versions, re-verify)
1. `SDL_Camera *` is the physical device object (no logical/physical split, lines 663-667). `SDL_OpenCamera` of a device already open fails with `"Camera already opened"` (1209-1213); reopening a closed device returns the SAME pointer.
2. `ClosePhysicalCamera` (237-295, called by `SDL_CloseCamera` 663-667): waits for the camera thread, releases backend frames, `SDL_DestroyProperties(device->props)` (267) WITHOUT resetting `device->props`, destroys every output (frame) surface (`SDL_DestroySurface(device->output_surfaces[i].surface)`, 275), resets permission to PENDING (281). So frame surfaces die at close: a `Frame` must keep its camera open. `SDL_CloseCamera(nullptr)` is a silent no-op (null check at 239, no error set). `SDL_CloseCamera` does not validate the pointer.
3. `SDL_GetCameraProperties` (1380-1398) creates properties only when `device->props == 0`; since close never resets it, after close + reopen it returns the destroyed (dead) ID (design reference §6 item 5, a probable SDL bug). Therefore Sdlx never observes a camera through its properties.
4. `SDL_QuitCamera` (1432-1462) destroys the device hash (1453); its item destructor `DestroyCameraHashItem` (1464-1478) closes every camera (`ClosePhysicalCamera`) and `SDL_free`s it — no pointer validation. `SDL_Quit` quits the camera subsystem (`src/SDL.c` 593-600). So after camera quit or `SDL_Quit` every `SDL_Camera *` and frame surface dangles: an owner holds the camera subsystem and uses the session check.
5. `SDL_INIT_CAMERA` implies `SDL_INIT_EVENTS` (`src/SDL.c` 544-564). `SDL_OpenCamera`, `SDL_GetCameras`, `SDL_GetCameraName`, `SDL_GetCameraPosition`, `SDL_GetCameraSupportedFormats` fail with `"Camera subsystem is not initialized"` when no driver is up (`ObtainPhysicalCamera` 322-339; `SDL_GetCameras` 730-761 sets `*count = 0`, returns NULL) and with `"Invalid camera device instance ID"` for an unknown ID (including 0). `SDL_OpenCamera` does NOT initialize the subsystem.
6. Driver selection (`SDL_CameraInit` 1480-1586): `SDL_HINT_CAMERA_DRIVER` (`"SDL_CAMERA_DRIVER"`) picks by name; without it every non-demand-only driver is tried; `dummy` is demand-only. A hint set with `SDL_HINT_OVERRIDE` priority beats the `SDL_CAMERA_DRIVER` environment variable; `SDL_Quit` erases all hints.
7. Dummy driver (`src/camera/dummy/SDL_camera_dummy.c`): `DetectDevices` adds nothing, `OpenDevice`, `WaitDevice`, `AcquireFrame` fail with `SDL_Unsupported()`. With it, `SDL_GetCameras` returns a non-NULL, 0-terminated array with count 0. So headless tests can never open a camera or acquire a frame; device tests skip. The dummy driver is compiled on Windows and in the Linux console build (`SDL_DUMMYCAMERA` defaults ON). Windows drivers: `mediafoundation`, `dummy`.
8. `SDL_GetCameraDriver(index)` checks the index only with `CHECK_PARAM` (72): out of range → `SDL_InvalidParamError("index")` ("Parameter 'index' is invalid"), NULL. Driver names are static strings. `SDL_GetCurrentCameraDriver()` returns NULL when not initialized (no error).
9. `SDL_GetCameraFormat` (669-692): `CHECK_PARAM` on camera and spec; if permission is not approved it zeroes `*spec` and fails with `"Camera permission has not been granted"`. `SDL_GetCameraID` (1363-1378), `SDL_GetCameraProperties` (1380-1398), `SDL_GetCameraPermissionState` (1400-1416), `SDL_AcquireCameraFrame` (1274-1319) check the camera only with `CHECK_PARAM` (error text "Parameter 'camera' is invalid"; failure values 0, 0, `SDL_CAMERA_PERMISSION_STATE_DENIED`, NULL). `CHECK_PARAM` is compiled out under `SDL_DISABLE_INVALID_PARAMS`, so Sdlx checks first with the same message.
10. `SDL_AcquireCameraFrame(camera, &timestampNS)`: sets `*timestampNS = 0` first; permission not approved → NULL with `"Camera permission has not been granted"`; no frame ready → returns NULL WITHOUT setting an error (1298-1316); otherwise returns the oldest frame and moves it to the app-held list. Several frames may be held at once. The surfaces are made by `SDL_CreateSurface` / `SDL_CreateSurfaceFrom` in `SDL_PrepareCameraSurfaces` (982-1084) and belong to SDL: never destroy one or add a reference.
11. `SDL_ReleaseCameraFrame(camera, frame)` (1321-1361): NULL camera or frame → silent return; a frame not in the app-held list → silent return; otherwise (no conversion) clears `frame->pixels`/`pitch` and puts the surface back in the empty list for reuse — the SAME surface pointer is returned by a later acquire. Not destroyed, so a borrowed `Surface` would stay alive unless Sdlx ends its observation.
12. Permission: `device->permission` starts PENDING (0); backends call `SDL_CameraPermissionOutcome` (587-623) — mediafoundation, v4l2 and pipewire approve at open; Android/Emscripten wait for the user; the outcome queues `SDL_EVENT_CAMERA_DEVICE_APPROVED` / `SDL_EVENT_CAMERA_DEVICE_DENIED` delivered on the next `SDL_PumpEvents` (via `SDL_UpdateCamera` 1588-1618). Headless with the dummy driver no device exists, so permission is only testable on an empty `Camera`. Enum: `SDL_CAMERA_PERMISSION_STATE_DENIED = -1`, `_PENDING = 0`, `_APPROVED = 1`.
13. `SDL_GetCameraSupportedFormats(id, &count)` returns ONE `SDL_malloc` block: a NULL-terminated array of `count` `SDL_CameraSpec *` followed by the specs; free only the block. `SDL_GetCameraName` returns a persistent string (freed at `SDL_Quit`; copy it). `SDL_GetCameraPosition` returns `SDL_CAMERA_POSITION_UNKNOWN` on failure.
14. `SDL_ClearProperty(props, name)` on a pointer property with a cleanup calls the cleanup (`src/SDL_properties.c` 57-81). Clearing `detail::STATE_PROPERTY` therefore ends every observation through that object's `ObjectState`; a later `getObjectState` creates a fresh block.
15. SDL_camera.h declares exactly these 15 functions: `SDL_GetNumCameraDrivers`, `SDL_GetCameraDriver`, `SDL_GetCurrentCameraDriver`, `SDL_GetCameras`, `SDL_GetCameraSupportedFormats`, `SDL_GetCameraName`, `SDL_GetCameraPosition`, `SDL_OpenCamera`, `SDL_GetCameraPermissionState`, `SDL_GetCameraID`, `SDL_GetCameraProperties`, `SDL_GetCameraFormat`, `SDL_AcquireCameraFrame`, `SDL_ReleaseCameraFrame`, `SDL_CloseCamera`. All 15 are wrapped by the design below, so no `excluded` line is needed.

### Design: kernel addition (`src/Lifetime.h`, `src/Lifetime.cpp`)
- Declare after `getObjectState` in `src/Lifetime.h`, define in `src/Lifetime.cpp`:
  ```cpp
  //! Ends every observation of an SDL object through its state block: clears STATE_PROPERTY from the object's
  //! properties, which runs the block's cleanup, so every wrapper observing the object reads as empty. A later
  //! getObjectState on the same properties creates a new block. Used when SDL reuses an object (a released camera
  //! frame) without destroying it.
  //!
  //! @param	props	The object's properties; 0 does nothing.
  void endObservation(SDL_PropertiesID props) noexcept;
  ```
  Body: `if (props != 0) { SDL_ClearProperty(props, STATE_PROPERTY); }`.
- `DEVELOPMENT.md` § Lifetime kernel (bullet list starting `- \`currentSession()\``, around line 263): add one bullet for `endObservation(props)`.

### Design: `include/Sdlx/Camera.h` (public) and `src/Camera.cpp`
- Header file comment first line: `// A camera opened by ID, with a guard that returns each acquired frame, and enumeration and queries by ID.` then `#pragma once`, includes `"Properties.h"`, `"Surface.h"`, `<SDL3/SDL.h>`, `<memory>`, `<string>`, `<vector>` (everything it uses; it must compile alone). It includes NO internal header. Forward declarations:
  ```cpp
  namespace detail
  {
  template <typename T> struct SharedBlock;
  struct SubsystemHoldState;
  } // namespace detail
  ```
- Class API (exact names; Doxygen `//!` on every member, `@param` for every parameter, `@return` where meaningful; `@warning` only for rules that cannot be enforced):
  ```cpp
  class Camera
  {
    public:
      class Frame;
      Camera() noexcept = default;
      explicit Camera(SDL_Camera *camera) noexcept;               // adopt; takes the camera hold after; hold failure closes the camera
      [[nodiscard]] static Camera open(SDL_CameraID id, SDL_CameraSpec const *spec = nullptr) noexcept;
      ~Camera() = default;
      Camera(Camera const &other) noexcept = default;
      Camera &operator=(Camera const &other) noexcept;             // copy-and-swap
      Camera(Camera &&other) noexcept;
      Camera &operator=(Camera &&other) noexcept;                  // move-and-swap
      SDL_Camera *get() const noexcept;                            // detail::sharedGet(shared_); defined in Camera.cpp
      explicit operator bool() const noexcept { return get() != nullptr; }
      SDL_Camera *release() noexcept;                              // disowns for every copy, drops this copy's hold
      void reset(SDL_Camera *camera = nullptr) noexcept;           // adopt (or empty); no-op if camera == get() != nullptr
      void swap(Camera &other) noexcept;
      SDL_CameraID getID() const noexcept;                         // empty: 0, "Parameter 'camera' is invalid"
      bool getFormat(SDL_CameraSpec &spec) const noexcept;         // empty: spec zeroed, false, "Parameter 'camera' is invalid"
      Properties getProperties() const noexcept;                   // Properties::borrow(SDL_GetCameraProperties(get())); empty: borrowed empty Properties + error
      SDL_CameraPermissionState getPermissionState() const noexcept; // empty: SDL_CAMERA_PERMISSION_STATE_DENIED + error
      [[nodiscard]] Frame acquireFrame() const &;                   // see Frame
      Frame acquireFrame() const && = delete;
      static int getNumDrivers() noexcept;                         // SDL_GetNumCameraDrivers
      static char const *getDriverName(int index) noexcept;        // Sdlx checks 0 <= index < getNumDrivers(), else SDL_InvalidParamError("index"), nullptr
      static char const *getCurrentDriver() noexcept;              // SDL_GetCurrentCameraDriver; nullptr when not initialized
      static std::vector<SDL_CameraID> getAll() noexcept;          // takeArray(SDL_GetCameras(&count), count); empty on failure
      static std::vector<SDL_CameraSpec> getSupportedFormatsForID(SDL_CameraID id) noexcept; // copies the specs, SDL_free the block; empty on failure
      static std::string getNameForID(SDL_CameraID id) noexcept;   // copy; "" on failure
      static SDL_CameraPosition getPositionForID(SDL_CameraID id) noexcept;
    private:
      std::shared_ptr<detail::SubsystemHoldState> hold_;           // declared first: outlives shared_
      std::shared_ptr<detail::SharedBlock<SDL_Camera>> shared_;    // Shared<SDL_Camera> with SDL_CloseCamera
  };
  ```
  `Camera::Frame` is defined after `Camera` in the same header (it needs `Camera` complete):
  ```cpp
  class Camera::Frame
  {
    public:
      Frame() noexcept = default;                     // empty
      ~Frame();                                        // ends the frame (reset)
      Frame(Frame const &) = delete;
      Frame &operator=(Frame const &) = delete;
      Frame(Frame &&other) noexcept;                   // other left empty
      Frame &operator=(Frame &&other) noexcept;        // ends this frame first, then takes other's
      explicit operator bool() const noexcept;         // true while a frame is held and the camera's session is current
      Surface surface() const noexcept;                // a copy of the borrowed frame Surface; empty when the Frame is empty
      Uint64 getTimestamp() const noexcept;            // SDL's timestamp in ns; 0 when empty
      [[nodiscard]] Surface copy() const;              // owning duplicate (surface_.clone()); empty Frame: empty Surface + SDL_InvalidParamError("frame")
      void reset() noexcept;                           // returns the frame to SDL now; the Frame is empty afterwards
    private:
      friend class Camera;
      Frame(Camera camera, Surface surface, Uint64 timestamp) noexcept;
      Camera camera_;          // a share of the camera: keeps it open (closing destroys frame surfaces)
      Surface surface_;        // Surface::borrow of the frame surface
      Uint64 timestamp_ = 0;
  };
  ```
- Behavior (`src/Camera.cpp`, which includes `"Camera.h"`, `"ErrorSaver.h"`, `"Lifetime.h"`, `"Take.h"`):
  - Every member reaches SDL through `get()`. Every member that takes the camera checks `get() == nullptr` first and fails with `SDL_InvalidParamError("camera")` and SDL's failure value (fact 9), because SDL checks only with `CHECK_PARAM`.
  - `open(id, spec)`: `detail::SubsystemHold hold(SDL_INIT_CAMERA)` BEFORE `SDL_OpenCamera` (SDL's open does not initialize the subsystem; the hold keeps it up so only `SDL_Quit` can free the camera); if the hold fails return empty; `SDL_OpenCamera(id, spec)`; on NULL drop the hold keeping `SDL_GetError()` (an `ErrorSaver` around `hold.reset()`) and return empty; then `detail::Shared<SDL_Camera>(camera, SDL_CloseCamera)`; store hold and share as `GPUDevice` does. No extra ID check (SDL reports `"Invalid camera device instance ID"` without `CHECK_PARAM`).
  - Copies share one `SharedBlock`; the last copy (or a `Frame` holding one) calls `SDL_CloseCamera` unless `release()` disowned it or the session changed (after `SDL_Quit`: no call; SDL already freed it). Each copy carries its own copy of the hold, so the subsystem stays up while any copy exists.
  - `release()`: `SDL_Camera *result = get(); detail::sharedRelease(shared_); hold_.reset(); return result;`. Doc: releasing the last hold quits the camera subsystem, which closes and frees the released camera.
  - No `borrow`, no `owns`: SDL never hands out a camera it owns, and a camera cannot be observed (fact 3).
  - `acquireFrame() const &`: `SDL_Camera *camera = get(); if (!camera) { SDL_InvalidParamError("camera"); return Frame(); }` then `SDL_ClearError();` (so an empty Frame with `SDL_GetError()` == `""` means "no frame ready yet", fact 10), `Uint64 timestamp = 0; SDL_Surface *frame = SDL_AcquireCameraFrame(camera, &timestamp); if (!frame) return Frame();`, `Surface borrowed = Surface::borrow(frame);` if `!borrowed` → `{ ErrorSaver saver; SDL_ReleaseCameraFrame(camera, frame); } return Frame();`, else `return Frame(*this, std::move(borrowed), timestamp);`.
  - `Frame::reset()` (also run by the destructor and by move assignment before taking over): `SDL_Surface *frame = surface_.get(); SDL_Camera *camera = camera_.get(); if (frame && camera) { detail::endObservation(SDL_GetSurfaceProperties(frame)); SDL_ReleaseCameraFrame(camera, frame); }` then `surface_.reset(); timestamp_ = 0; camera_.reset();` (the camera share goes LAST, after the frame is returned; it may close the camera). End the observation BEFORE `SDL_ReleaseCameraFrame`: once released, SDL may hand the same surface to another acquire (possibly on another thread), whose fresh observation must not be ended. After `SDL_Quit` `camera_.get()` is `nullptr`, so no SDL call is made (SDL already destroyed the surface, so the borrowed `Surface` is already empty). Exactly one `SDL_ReleaseCameraFrame` per acquired frame.
  - `Frame::operator bool`: `surface_.get() != nullptr && camera_.get() != nullptr`. `surface()` returns `surface_` (a copy; it reads empty once the Frame ends, because `endObservation` ended the shared observation). `copy()`: empty Frame → `SDL_InvalidParamError("frame")`, return `Surface()`; else `surface_.clone()`.
  - Statics take no hold and need the subsystem initialized (SDL's error otherwise). `getSupportedFormatsForID`: `int count = 0; SDL_CameraSpec **specs = SDL_GetCameraSupportedFormats(id, &count);` copy `*specs[i]` for `i < count` into the vector (catch `std::bad_alloc` → `SDL_OutOfMemory()`, empty vector), then `SDL_free(specs)` always. `getNameForID`: `char const *name = SDL_GetCameraName(id); return name ? std::string(name) : std::string();`.
  - Required `@warning`s (in class docs): a raw `SDL_CloseCamera` on `get()` is not detected; never adopt a camera another `Camera` owns; `release` disowns every copy; a borrowed frame `Surface` must not be shared (`Surface::share`), destroyed or used after the Frame ends, and every `Surface::Lock` on it must end before the Frame does; `getProperties()` returns an ID that is dead after the device was closed and reopened (SDL never resets it, fact 3); a raw `SDL_QuitSubSystem(SDL_INIT_CAMERA)` not balanced by an init frees cameras under their owners.
  - Class doc must state: one open per device (`"Camera already opened"`; share copies instead); frames come from SDL's camera thread; `acquireFrame` returns an empty Frame with an empty `SDL_GetError()` when no frame is ready, and with `"Camera permission has not been granted"` until the permission is approved (watch `SDL_EVENT_CAMERA_DEVICE_APPROVED` / `_DENIED`, delivered by the event pump).

### Design: tests (GoogleTest; headless; suites must start with `Camera`)
- Files: `test/CameraTest.cpp` (suites `CameraTest`, `CameraFrameTest`) and `test/CameraLifetimeTest.cpp` (suites `CameraLifetime`, `CameraLifetimeSdlBehavior`). Each file begins with a one-line `//` comment of what it tests, includes `<Sdlx/Camera.h>`, `"Lifetime.h"` (for `detail::` internals where needed), `<SDL3/SDL.h>`, `<gtest/gtest.h>`.
- Fixture (each file): `SetUp`: `SDL_SetHintWithPriority(SDL_HINT_CAMERA_DRIVER, "dummy", SDL_HINT_OVERRIDE);` then `if (!SDL_InitSubSystem(SDL_INIT_CAMERA)) GTEST_SKIP() << SDL_GetError();` then skip unless `SDL_GetCurrentCameraDriver()` is `"dummy"`. `TearDown`: `SDL_Quit();`. A test that calls `SDL_Quit()` and then anything that may initialize the camera subsystem (including `Camera::open`) sets the override hint again first, because `SDL_Quit` erases hints. Never open a real camera: no test may initialize camera without the dummy override hint.
- Helper `firstCamera()`: first ID of `SDL_GetCameras`, or 0. Tests that need a device do `if (id == 0) GTEST_SKIP() << "No camera";` (always skips with the dummy driver, fact 7). Any loop waiting for a frame or a permission pumps events (`SDL_PumpEvents`) and has a timeout (at most 5 s), never an endless poll.
- static_asserts: `Camera` copy-constructible, copy-assignable, nothrow move-constructible and move-assignable, not convertible to `bool`; `Camera::Frame` not copy-constructible/assignable, nothrow move-constructible/assignable, not convertible to `bool`, default-constructible.
- Required coverage (names are suggestions; one `TEST_F` each):
  - `CameraTest`: EmptyObject (default `Camera`: false, `get()` nullptr, `release()` nullptr, `reset()` safe, copy and move of empty); EmptyMembersFail (getID 0, getFormat false with zeroed spec, getProperties empty, getPermissionState DENIED, acquireFrame empty Frame — each with `SDL_GetError()` == "Parameter 'camera' is invalid"); Drivers (getNumDrivers() >= 1, names via getDriverName include "dummy", getCurrentDriver() == "dummy", getDriverName(-1) and getDriverName(getNumDrivers()) nullptr with "Parameter 'index' is invalid"); GetAllMatchesSdl (vector equals `SDL_GetCameras` contents); InvalidID (open(0) and open of an unused ID: empty, "Invalid camera device instance ID"; getNameForID "" ; getPositionForID UNKNOWN; getSupportedFormatsForID empty — same error); NotInitialized (after `SDL_Quit`: getAll empty, getCurrentDriver nullptr, getNameForID "" with "Camera subsystem is not initialized"); device-gated: OpenReal, CopiesShareCamera (copies equal `get()`, reset one keeps the other), ReleaseReal, SupportedFormatsReal, PermissionReal, SecondOpenFails ("Camera already opened").
  - `CameraFrameTest`: EmptyFrame (default Frame false, `surface()` empty, `getTimestamp()` 0, `copy()` empty with "Parameter 'frame' is invalid", reset/move safe); device-gated: AcquireAndRelease (frame surface non-null while held, empty after reset), FrameSurfaceEmptiesAtEnd (a copy of `surface()` reads empty after the Frame ends), CopyOwnsPixels (`copy()` stays valid after the Frame ends), NoFrameReadyLeavesNoError.
  - `CameraLifetime`: OpenWithoutSubsystemDropsHold (`SDL_Quit`, re-set hint, `Camera::open(1)` empty and `SDL_WasInit(SDL_INIT_CAMERA) == 0`); EndObservationEmptiesBorrowedSurface (kernel: a plain `Surface` from `SDL_CreateSurface`, `Surface::borrow` it, `detail::endObservation(SDL_GetSurfaceProperties(raw))` → the borrowed one reads empty, the owner is still valid, a new borrow reads alive; `endObservation(0)` safe); device-gated: OwnerHoldsSubsystem (raw `SDL_QuitSubSystem(SDL_INIT_CAMERA)` leaves it initialized and the Camera valid; last copy gone → `SDL_WasInit` 0), EmptyAfterQuit (Camera and a held Frame read empty after `SDL_Quit` and end with no crash), FrameKeepsCameraOpen (reset every Camera copy while a Frame is held: the frame surface stays valid; ending the Frame closes the camera — reopen succeeds afterwards).
  - `CameraLifetimeSdlBehavior` (asserts the SDL behavior the design relies on; re-run when the SDL pin moves): DummyDriverHasNoDevices (fact 7: non-NULL array, count 0); NotInitializedErrors (fact 5, after `SDL_Quit`); InvalidIDErrors (fact 5); CloseNullIsSilent (`SDL_SetError("before")`, `SDL_CloseCamera(nullptr)`, error still "before"); ReleaseFrameNullIsSilent (same for `SDL_ReleaseCameraFrame(nullptr, nullptr)`); ClearPropertyRunsCleanup (fact 14 with a probe cleanup on `SDL_CreateProperties()`); device-gated: CloseDestroysFrameSurfaces (probe pointer property with cleanup on a held frame surface's properties fires at `SDL_CloseCamera`), ReopenReturnsSamePointer, PropertiesIDStaleAfterReopen (fact 3), QuitClosesCameras.
- Tests never assert real device counts (the dummy driver is forced, so `DummyDriverHasNoDevices` asserts the dummy driver's own behavior, not hardware).

### Design: coverage and documentation
- `docs/sdl-exclusions.txt`: delete the line `deferred SDL_camera.h      2.8`; add nothing (all 15 functions are wrapped).
- `README.md` Status list (bullets like `- Sensors (\`Sensor\`) ...` and `- Haptic devices (\`Haptic\`) ...` around lines 73-78): add one bullet after the Haptic bullet, e.g. `- Cameras (\`Camera\`) whose copies share the open camera, that hold the camera subsystem and read as empty after \`SDL_Quit\`; \`acquireFrame\` returns a \`Camera::Frame\` guard that exposes the frame as a borrowed \`Surface\` (with \`copy()\`) and returns it to SDL when it ends; static functions list drivers and cameras and query them by ID.`
- `AGENTS.md`: (a) first paragraph: add `Camera` and `Camera::Frame` to the list of RAII wrappers (e.g. after `Gamepad`), keeping the sentence grammatical; (b) one "Things that aren't obvious" bullet `- **\`Camera\` and \`Camera::Frame\` (\`Camera.h\`, \`SDL_camera.h\`):** ...` placed after the `Haptic` bullet, stating: copyable Sdlx share (`Shared<SDL_Camera>` with `SDL_CloseCamera`), holds the camera subsystem (hold taken before `SDL_OpenCamera`, which doesn't init), session check because camera quit/`SDL_Quit` frees every camera without validating pointers, no observation and no `borrow` because SDL never resets a closed camera's properties ID (dead after a reopen), one open per device ("Camera already opened"); `Frame` holds a camera share because closing destroys frame surfaces, exposes a borrowed `Surface` whose observation `detail::endObservation` ends before `SDL_ReleaseCameraFrame` (SDL reuses the surface), `copy()` clones, exactly one release, none after `SDL_Quit`; `acquireFrame` clears the error so an empty Frame with "" means no frame ready, and fails with "Camera permission has not been granted" until approval; the Sdlx `CHECK_PARAM` checks ("Parameter 'camera' is invalid", "Parameter 'index' is invalid", "Parameter 'frame' is invalid"); tests force the dummy driver with `SDL_HINT_OVERRIDE` before each camera init, the dummy driver has no devices so device tests skip, and `CameraLifetimeSdlBehavior` asserts the SDL behavior (re-run when the SDL pin moves). Must contain the literal text `Camera::Frame`.
- `DEVELOPMENT.md`: (a) Architecture component list (bullets `- **Sensor** (\`Sensor.h\`): ...`, `- **Haptic** (\`Haptic.h\`): ...` around lines 127-132): one bullet `- **Camera** (\`Camera.h\`): ...` after Haptic; (b) § Lifetime kernel: one bullet for `endObservation(props)`; nothing about progress.

## Constraints
- C++17, no extensions. MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (gates build with warnings as errors).
- Every public header compiles on its own (`Sdlx_verify_interface_header_sets`). No file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`, `HapticState.h` or any other header in `src/`, directly or indirectly. Internal types appear in a public header only as forward declarations in its own `namespace detail { ... }` block, behind `std::shared_ptr`. Any member that needs a complete internal type (`get()` calling `detail::sharedGet`, constructors, `release`, `reset`, Frame's destructor/`reset`/`operator bool`) is defined in `src/Camera.cpp`, not inline.
- Sources include headers by bare name (`#include "Camera.h"`); tests include public headers as `<Sdlx/Camera.h>` and internal ones by bare name.
- Errors: no exceptions escape; a failed open leaves an empty object; the caller reads `SDL_GetError()`. Never overwrite `SDL_GetError()` in a cleanup path (no `SDL_CloseCamera(nullptr)` reliance, `ErrorSaver` around cleanup that may set an error).
- Returned memory: `std::string` for strings, `std::vector` for lists; never a raw pointer the caller frees. Static driver names stay `char const *` (SDL's static strings).
- No wrapper stores a raw pointer to another wrapped object (Frame stores a `Camera` and a `Surface`, not raw pointers).
- Style: Doxygen `//!` with `@param` for every parameter, zero Doxygen warnings; clang-format style (Microsoft, 120 columns, 4-space indent, braces on their own lines, `public:`/`private:` indented 2); PascalCase types, camelCase functions, member variables camelCase with `_` suffix, file-scope variables `g_` prefix, function/class statics `s_`, compile-time constants and enum values UPPER_SNAKE_CASE.
- Tests headless: camera driver forced to `dummy` with `SDL_HINT_OVERRIDE` before every camera initialization; never open a real camera on purpose; `GTEST_SKIP` when no device; every wait loop has a timeout; no existing test weakened or deleted.
- SDL pin `release-3.4.20`; never edit `build/` or `out/`. SDL3_image stays private.
- Do not change `project(... VERSION ...)` in `CMakeLists.txt`, CI workflows or `CMakePresets.json`. Nothing is pushed; no `sudo`.
- One build or test command at a time (host memory).
- An SDL behavior that contradicts this brief is a finding: stop and report it (worker: `status: fail` with the evidence in `deviations`), never work around it silently.

## Assumptions
- The dummy camera driver offers no device on either host (fact 7), so every device-gated test skips in both gates; this is accepted (owner decision: headless only).
- `Surface::borrow`, `Surface::clone`, `Properties::borrow`, `ErrorSaver` and the kernel behave as their headers document; only `endObservation` is added to the kernel.
- `build/` is already configured with CI settings and its fetched SDL sources are SDL 3.4.20.

## Out of scope
- Any other SDL header or design-reference item; touch, pen, Application (Milestone 13).
- Opening real cameras, Android/Emscripten permission prompts, virtual or fake camera backends.
- Camera device-event helpers beyond documenting `SDL_EVENT_CAMERA_DEVICE_*`.
- Converting existing tests to new helpers; formatting/lint runs as gates; version bumps, releases, CI changes.

## Definition of Done (project)
```dod
# Re-configure build/ so new test files are globbed
cmd: cmake -S . -B build
expect: exit 0
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Header is no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_camera\.h' docs/sdl-exclusions.txt
expect: exit 0
# Header is wrapped or excluded
cmd: cmake -DHEADERS=SDL_camera.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Camera' --no-tests=error
expect: exit 0
# Lifetime suite exists and passes
cmd: ctest --test-dir build -C Release -R '^CameraLifetime' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Camera\.h' CMakeLists.txt && grep -q 'Camera' README.md && grep -q 'Camera::Frame' AGENTS.md
expect: exit 0
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry|HapticState)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
```
