# implementation-m20 — Brief

## Goal
Wrap all 58 functions of SDL's `SDL_joystick.h` in two new classes, `Joystick` (with nested guard `Joystick::Lock`) and `VirtualJoystick`, following Sdlx's lifetime model, so joysticks are usable from C++ and virtual joysticks make the input-device layer testable headless.

## Context

### Project
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping the SDL3 C API in RAII classes. Repo root `C:\Users\John\Projects\Sdlx`. Working branch `milestone/20-joystick`.
- SDL pinned at `release-3.4.20`; sources at `build/_deps/sdl3-src/` of the primary checkout (read-only; never edit anything under `build/`). SDL line numbers below were read at 3.4.20 in that tree; re-verify against the live source before relying on a line number.
- Layout: class `X` lives in `include/Sdlx/X.h` (public header), `src/X.cpp`, `test/XTest.cpp`. Sources include headers by bare name (`#include "Joystick.h"`); tests and consumers use `<Sdlx/Joystick.h>`.
- `CMakeLists.txt`: a new header must be added to the `set(PUBLIC_HEADERS ...` list (alphabetical, e.g. after `include/Sdlx/IOStream.h`), a new source to the `SOURCES` list (alphabetical). `test/CMakeLists.txt` globs `test/*.cpp`; each file becomes executable `Sdlx_<filename>`; gtest_discover_tests names ctest tests `<Suite>.<Test>` (no prefix).
- There is no umbrella header to update (`include/Sdlx/Sdlx.h` includes only `Event.h` and `Surface.h`).

### Files this milestone creates or edits
| Path | Change |
| --- | --- |
| `include/Sdlx/Joystick.h` | new: `Joystick`, `Joystick::Lock` |
| `src/Joystick.cpp` | new |
| `test/JoystickTest.cpp` | new: suites `JoystickTest`, `JoystickLifetime`, `JoystickLifetimeSdlBehavior` |
| `include/Sdlx/VirtualJoystick.h` | new: `VirtualJoystick` (includes `Joystick.h`) |
| `src/VirtualJoystick.cpp` | new |
| `test/VirtualJoystickTest.cpp` | new: suites `VirtualJoystickTest`, `VirtualJoystickLifetime` |
| `CMakeLists.txt` | add the 2 headers to `PUBLIC_HEADERS`, the 2 sources to `SOURCES` |
| `README.md` | `## Status` list: one bullet for joysticks |
| `CLAUDE.md` | class list in the first paragraph; one "Things that aren't obvious" bullet |
| `DEVELOPMENT.md` | `## Architecture` list: one line each for `Joystick` and `VirtualJoystick` |
| `docs/sdl-exclusions.txt` | not edited: all 58 functions are wrapped, none excluded |

### Commands
- Windows gate (Git Bash, repo root): `bash tools/build-and-test.sh` — configures `build/` with CI settings if needed (preset `ci`: Release, tests on, `Sdlx_WARNINGS_AS_ERRORS=ON`, `CMAKE_VERIFY_INTERFACE_HEADER_SETS=ON`), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own), runs all tests serially with `--output-on-failure --no-tests=error`. Exit 0 = pass.
- Worker build in a git worktree: `bash tools/build-and-test.sh ~/sb/<short-name>` (short absolute build dir OUTSIDE the worktree; reuses the primary checkout's dependency sources, never downloads). Long Windows paths break the SDL3_image clone.
- Linux gate (from Git Bash, any checkout incl. a worktree): `bash tools/check-linux.sh` — builds and tests the checkout headless in WSL Ubuntu with preset `ci-linux` (GCC 11, `-Wall -Wextra -Wpedantic -Werror`). Exit 0 = pass.
- One test executable on Windows: `<build-dir>/test/Release/Sdlx_JoystickTest.exe --gtest_filter=Suite.Test`.
- ctest subset: `ctest --test-dir build -C Release -R '^Joystick' --no-tests=error`.
- Coverage: `cmake -DHEADERS=SDL_joystick.h -P tools/SdlCoverage.cmake` — lists every `extern SDL_DECLSPEC` function of the header; a function counts as wrapped when `name(` appears anywhere under `src/` or `include/Sdlx/`; prints `missing <header> <function>` lines and exits 1 if any is missing.
- Machine fact: the full gates are memory-heavy on this machine (a Milestone 19 phase gate was killed for low memory). Avoid running several full builds at once.
- Machine fact: the Linux GCC build catches errors MSVC accepts (`-Werror=self-move` in a self-move-assignment test, most-vexing parse). Self-move tests need a reference indirection (`auto &self = x; x = std::move(self);`) or are omitted.

### Lifetime kernel API (existing, `include/Sdlx/Lifetime.h`, namespace `Sdlx::detail`)
- `std::uint64_t currentSession() noexcept`; `bool isCurrentSession(std::uint64_t) noexcept`.
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` — the one state block of an SDL object, created on first use under a pointer property of `props`; `nullptr` on failure. `ObjectState::alive()` turns false when SDL destroys the props (any path); `session()`; `wasDestroyed()`; `attach`/`attached`/`detach`; `addPreDestroyStep`/`runPreDestroySteps`.
- `SubsystemHold(SDL_InitFlags flags)` — copyable share of Sdlx's single `SDL_InitSubSystem` per flag (`SDL_INIT_JOYSTICK` is accepted); `flags()` returns 0 and `operator bool` false when empty or stale (made before an `SDL_Quit`); `reset()`, `swap()`. The subsystem quits when the last hold goes; a stale hold quits nothing.
- Cleanup callbacks of kernel properties do atomics only; never make SDL calls from a property cleanup.

### Callback helpers (existing, `include/Sdlx/Memory.h`, namespace `Sdlx::detail`)
- `void *registerCallback(std::shared_ptr<void> callable) noexcept` — returns a unique, never-reused key (nullptr on failure, error set). `std::shared_ptr<void> findCallback(void *key) noexcept` — copy of the stored pointer, nullptr if not registered; a call in progress keeps the callable alive through that copy. `bool unregisterCallback(void *key) noexcept` — removes the key without waiting; false if not registered (so calling it twice is harmless). The registry uses no SDL lock and is never destroyed.
- `template <typename T, typename Count> std::vector<T> takeArray(T *items, Count const &count) noexcept` — copies an SDL-allocated array and `SDL_free`s it; count taken by reference so `takeArray(SDL_GetJoysticks(&count), count)` is correct. Only for memory the caller must free (non-const).
- `Properties::borrow(SDL_PropertiesID)` (`include/Sdlx/Properties.h`) returns a non-owning `Properties`; every wrapper's `getProperties()` returns one.

### Model classes to imitate
- `AudioDevice` (`include/Sdlx/AudioDevice.h`, `src/AudioDevice.cpp`): move-only owner holding a `detail::SubsystemHold`, static `open`, `borrow`, statics that need the subsystem initialized and take no hold, `destroy()`/`adopt()` private helpers, `CallbackRegistration` use.
- `AudioStream` (`include/Sdlx/AudioStream.h`, `src/AudioStream.cpp`): owner + borrowed handle observing through `getObjectState(SDL_Get...Properties(raw))`, private `take(raw, owns)`, members `stream_`, `owns_`, `state_`, `hold_`; `get()` returns nullptr once `state_` is not alive.
- Test style: `test/AudioDeviceTest.cpp` — `static_assert`s on copy/move traits at file top, fixture classes per suite with `SetUp` initializing and `TearDown` calling `SDL_Quit()`, `GTEST_SKIP()` when a capability is missing.

### SDL facts (SDL 3.4.20; paths under `build/_deps/sdl3-src/src/`)
- F1 `SDL_OpenJoystick(id)` (`joystick/SDL_joystick.c:1330-1360`): first looks the ID up among connected devices and fails if the device is not connected (e.g. a detached virtual joystick), THEN if the ID is already open returns the same `SDL_Joystick *` and increments `ref_count`. So a `Joystick` cannot be copied by reopening; several owners of one ID are each one counted open and are safe.
- F2 `SDL_CloseJoystick` (`:2178-2240`): decrements `ref_count`; only at 0 does it destroy the joystick's properties (`SDL_DestroyProperties(joystick->props)`, first), stop rumble, close the driver, invalidate the object and `SDL_free` it. A freed joystick's address can be reused by a later open.
- F3 `SDL_QuitJoysticks` (`:2244-2265`): marks every device removed, then force-closes every open joystick (sets `ref_count = 1` and closes, so their properties are destroyed), then quits drivers (the virtual driver frees every virtual device, calling each `Cleanup`), then quits the events subsystem it initialized. It runs when the last `SDL_INIT_JOYSTICK` count goes or in `SDL_Quit`, before `SDL_Quit`'s final properties sweep.
- F4 `SDL_GetJoystickProperties` (`:1944-1960`) creates the properties lazily on first call; they belong to the open joystick and die at the real close (F2). Opening a virtual joystick whose desc has `Rumble`/`RumbleTriggers`/`SetLED` sets `SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN` / `..._TRIGGER_RUMBLE_BOOLEAN` / `..._RGB_LED_BOOLEAN` (`joystick/virtual/SDL_virtualjoystick.c:590-600`).
- F5 A disconnected (detached) joystick stays open and valid until closed: `SDL_JoystickConnected` returns false, name/ID still readable; virtual setters then fail with `Invalid joystick`, rumble with `Rumble failed, device disconnected`.
- F6 `CHECK_JOYSTICK_MAGIC` (`SDL_joystick.c:633-638`) validates the joystick only under `CHECK_PARAM`, which an SDL built with `SDL_DISABLE_INVALID_PARAMS` compiles out (a null joystick would then be dereferenced); its error is `SDL_InvalidParamError("joystick")` = `Parameter 'joystick' is invalid`. `CHECK_JOYSTICK_VIRTUAL` (`:640-645`, also `CHECK_PARAM`) fails with `joystick isn't virtual`. Attach checks `desc` non-null and `desc->version >= sizeof(*desc)` (error `Invalid desc, should be initialized with SDL_INIT_INTERFACE()`) only under `CHECK_PARAM`.
- F7 Index bugs: `SDL_GetJoystickAxis`, `SDL_GetJoystickAxisInitialState`, `SDL_GetJoystickBall`, `SDL_GetJoystickHat`, `SDL_GetJoystickButton` check only `index < count`, never `index >= 0`; a negative index reads out of bounds (`SDL_GetJoystickBall` also WRITES `balls[ball].dx = 0`). Their out-of-range errors are `Joystick only has %d axes` / `balls` / `hats` / `buttons` (count printed with `%d`); failure values: axis 0, axis initial state false, ball false, hat 0, button false. Out-param pointers (`dx`, `dy`, `state`, `percent`, GUID-info outputs) may be null.
- F8 `SDL_SendJoystickEffect(j, data, size)` passes data/size to the driver unchecked. `SDL_SendJoystickVirtualSensorData(j, type, ts, data, num_values)` does `SDL_memcpy(event->data, data, min(num_values, 3) * sizeof(float))` unchecked: null data with `num_values > 0`, or a negative `num_values`, crashes.
- F9 Virtual setters (`SDL_SetJoystickVirtualAxis/Ball/Button/Hat/Touchpad`, `virtual/SDL_virtualjoystick.c:341-455`) take an OPEN `SDL_Joystick *` (not an ID), check index ranges themselves (`Invalid axis index`, etc.), and only record the value; it reaches the joystick's state (and events) at the next `SDL_UpdateJoysticks`, which flushes changes for every OPEN virtual joystick (`VIRTUAL_JoystickUpdate`, `:707-771`). `SDL_UpdateJoysticks` does nothing unless the joystick subsystem is initialized.
- F10 `SDL_AttachVirtualJoystick(desc)` copies the desc (including `userdata` and the 8 callback pointers), copies `name` (`SDL_strdup`, `:196`) and the touchpad/sensor arrays; the caller's memory is not kept. Default names when `name` is null: e.g. `Virtual Controller` for `SDL_JOYSTICK_TYPE_GAMEPAD`. The device's GUID uses bus `SDL_HARDWARE_BUS_VIRTUAL` and the desc's vendor/product, so `SDL_GetJoystickGUIDInfo` returns them.
- F11 Virtual `Cleanup(userdata)` is called by `VIRTUAL_FreeHWData` (`:62-130`): at `SDL_DetachVirtualJoystick`, at joystick quit (F3), AND on every attach failure after the desc was copied (missing touchpad/sensor arrays, allocation failures). It is NOT called when attach fails before the copy (null desc, bad version, allocation of the device record). Cleanup runs with the joystick lock held, on the detaching thread or the thread running joystick quit / `SDL_Quit`.
- F12 Virtual callbacks all run with the joystick lock held: `Update` on the thread calling `SDL_UpdateJoysticks` (also called from event pumping when joystick events are enabled), only while the joystick is open; `SetPlayerIndex` on the thread calling `SDL_SetJoystickPlayerIndex`, and also DURING `SDL_AttachVirtualJoystick` for a device that `SDL_IsGamepad` accepts (e.g. type `SDL_JOYSTICK_TYPE_GAMEPAD`), which is given the first free player index (`SDL_PrivateJoystickAdded`, `SDL_joystick.c:2382-2410`), so the callables must be registered before attaching; `Rumble`/`RumbleTriggers`/`SetLED`/`SendEffect` on the thread calling the matching `SDL_RumbleJoystick`/`SDL_RumbleJoystickTriggers`/`SDL_SetJoystickLED`/`SDL_SendJoystickEffect`; `SetSensorsEnabled` on the thread calling `SDL_SetGamepadSensorEnabled`. A missing `Rumble` etc. makes the call fail with `That operation is not supported`.
- F13 `SDL_RumbleJoystick` skips the driver (returns true) when the low/high values equal the last ones sent; `SDL_SetJoystickLED` skips the driver for the same colour within a short repeat window; `SDL_SetJoystickPlayerIndex` skips the driver when the device already has that index. Tests that count callback calls must change values between calls.
- F14 Joystick instance IDs (virtual included) come from `SDL_GetNextObjectID` (`SDL_utils.c:136-145`), a process-wide atomic counter never reset, even across `SDL_Quit`: IDs are never reused, so a stale ID is rejected (`SDL_DetachVirtualJoystick` of a gone ID fails with `Virtual joystick data not found`).
- F15 `SDL_LockJoysticks`/`SDL_UnlockJoysticks` (`SDL_joystick.c:657-696`): one process-wide recursive mutex, created at joystick init; locking works with the subsystem down; the last unlock after joystick quit destroys the mutex. SDL calls with the lock held from another thread wait.
- F16 Joystick events are ignored only when windows exist and none has keyboard focus (`SDL_PrivateJoystickShouldIgnoreEvent`, `:2307-2318`); tests without video are unaffected.
- F17 String getters: `SDL_GetJoystickName`, `SDL_GetJoystickPath`, `SDL_GetJoystickSerial` and the `...ForID` name/path return `const char *` that SDL keeps (or NULL; virtual joysticks have NULL path and serial); copy into `std::string`, empty for NULL. `SDL_GetJoysticks(&count)` returns an array the caller frees (`takeArray`).
- F18 `SDL_INIT_JOYSTICK` initializes `SDL_INIT_EVENTS` too. Initializing joysticks on Windows also enumerates real devices; never assume the device list holds only test joysticks.

### Design (decided; workers implement exactly this)

`Joystick` — move-only owner of one SDL open reference; observed; owner holds the joystick subsystem.
- Members: `SDL_Joystick *joystick_ = nullptr; bool owns_ = false; std::shared_ptr<detail::ObjectState> state_; detail::SubsystemHold hold_;`.
- Observation (F2, F3, F4): every non-empty `Joystick` (owner or borrowed) holds `getObjectState(SDL_GetJoystickProperties(raw))`. If properties or the state block cannot be obtained, the handle is empty (an owner first closes the joystick it was given). `get()` returns `joystick_` only while `state_` is alive, else `nullptr`; `operator bool` is `get() != nullptr`. A dead owner makes no `SDL_CloseJoystick` call. After `SDL_Quit` the state is dead (F3), so no separate session check is needed.
- Owner hold: an owner keeps `SubsystemHold(SDL_INIT_JOYSTICK)`, taken BEFORE `SDL_OpenJoystick`; so only `SDL_Quit` can force-close an owner's joystick. Borrowed handles hold nothing.
- Public API (exact names; `noexcept` throughout as in existing classes):
  - `Joystick() noexcept` (empty); `explicit Joystick(SDL_Joystick *joystick) noexcept` — adopts one open reference (takes the hold and observes; empty and the reference closed if either fails; nullptr gives empty).
  - `static Joystick open(SDL_JoystickID id) noexcept` — hold, then `SDL_OpenJoystick`; empty on failure with SDL's error.
  - `static Joystick borrow(SDL_Joystick *joystick) noexcept`; `static Joystick fromID(SDL_JoystickID id) noexcept` (`SDL_GetJoystickFromID`, borrowed, empty if not open); `static Joystick fromPlayerIndex(int playerIndex) noexcept` (borrowed).
  - move constructor/assignment (`noexcept`), deleted copy, destructor closes if owned and alive; `SDL_Joystick *get() const`, `bool owns() const`, `SDL_Joystick *release()` (gives the open reference to the caller, drops observation and hold; `@warning` that releasing the last joystick hold quits the subsystem, which force-closes the released joystick), `void reset(SDL_Joystick *joystick = nullptr)` (adopts like the constructor), `void swap(Joystick &other)`, `explicit operator bool() const`.
  - statics (need the subsystem initialized; take no hold): `hasAny()` (`SDL_HasJoystick`), `std::vector<SDL_JoystickID> getAll()` (`SDL_GetJoysticks`), `std::string getNameForID(SDL_JoystickID)`, `std::string getPathForID(SDL_JoystickID)`, `int getPlayerIndexForID(SDL_JoystickID)`, `SDL_GUID getGUIDForID(SDL_JoystickID)`, `Uint16 getVendorForID/getProductForID/getProductVersionForID(SDL_JoystickID)`, `SDL_JoystickType getTypeForID(SDL_JoystickID)`, `bool isVirtual(SDL_JoystickID)` (`SDL_IsJoystickVirtual`), `void getGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16)` (any output may be nullptr), `void setEventsEnabled(bool enabled)`, `bool eventsEnabled()` (`SDL_JoystickEventsEnabled`), `void update()` (`SDL_UpdateJoysticks`).
  - members: `Properties getProperties() const` (borrowed), `std::string getName() const`, `std::string getPath() const`, `std::string getSerial() const`, `int getPlayerIndex() const`, `bool setPlayerIndex(int playerIndex)`, `SDL_GUID getGUID() const`, `Uint16 getVendor() const`, `Uint16 getProduct() const`, `Uint16 getProductVersion() const`, `Uint16 getFirmwareVersion() const`, `SDL_JoystickType getType() const`, `bool isConnected() const` (`SDL_JoystickConnected`), `SDL_JoystickID getID() const`, `int getNumAxes/getNumBalls/getNumHats/getNumButtons() const`, `Sint16 getAxis(int axis) const`, `bool getAxisInitialState(int axis, Sint16 *state) const`, `bool getBall(int ball, int *dx, int *dy)` (non-const: SDL resets the deltas), `Uint8 getHat(int hat) const`, `bool getButton(int button) const`, `bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs)`, `bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs)`, `bool setLED(Uint8 red, Uint8 green, Uint8 blue)`, `bool sendEffect(void const *data, int size)`, `SDL_JoystickConnectionState getConnectionState() const`, `SDL_PowerState getPowerInfo(int *percent = nullptr) const` (sets `*percent = -1` on an empty handle, as SDL does).
  - Sdlx's own checks (F6, F7, F8), made before calling SDL, with SDL's messages: every member refuses an empty handle with `SDL_InvalidParamError("joystick")` and SDL's failure value (0, false, empty string, zeroed `SDL_GUID`, `SDL_JOYSTICK_TYPE_UNKNOWN`, `SDL_JOYSTICK_CONNECTION_INVALID`, `SDL_POWERSTATE_ERROR`, -1 for player index); a negative index to `getAxis`/`getAxisInitialState`/`getBall`/`getHat`/`getButton` fails with `SDL_SetError("Joystick only has %d axes", getNumAxes())` (resp. balls/hats/buttons); `sendEffect` refuses `size < 0` (`SDL_InvalidParamError("size")`) and `data == nullptr && size > 0` (`SDL_InvalidParamError("data")`).
- `Joystick::Lock` (nested in `Joystick`): guard over the global lock (F15). `Lock() noexcept` calls `SDL_LockJoysticks`, destructor `SDL_UnlockJoysticks`; not copyable, not movable; nests on one thread. Doxygen: virtual-joystick callbacks and other threads' joystick calls wait while a Lock is held; `@warning` end it on the thread that made it.

`VirtualJoystick` — move-only registration: attaches in its constructor, detaches in its destructor.
- `struct Callbacks { std::function<void()> update; std::function<void(int playerIndex)> setPlayerIndex; std::function<bool(Uint16 lowFrequency, Uint16 highFrequency)> rumble; std::function<bool(Uint16 left, Uint16 right)> rumbleTriggers; std::function<bool(Uint8 red, Uint8 green, Uint8 blue)> setLED; std::function<bool(void const *data, int size)> sendEffect; std::function<bool(bool enabled)> setSensorsEnabled; };` (nested in `VirtualJoystick`).
- `VirtualJoystick() noexcept` (empty); `explicit VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks = {}) noexcept`:
  1. take `SubsystemHold(SDL_INIT_JOYSTICK)`; fail (empty) if it fails;
  2. copy `desc`; set `version = sizeof(SDL_VirtualJoystickDesc)` (callers may zero-initialize); overwrite `userdata` and all 8 function pointers: `Cleanup` always the Sdlx trampoline, each of the other 7 the Sdlx trampoline only when its callable is non-empty, else nullptr (so SDL's capability properties and `Unsupported` errors stay truthful, F4, F12);
  3. move the `Callbacks` into a heap record registered with `registerCallback`; its key is `userdata`. Trampolines `findCallback(userdata)` and call the member, returning `false` (or nothing) when the key is gone. The `Cleanup` trampoline calls `unregisterCallback(userdata)`: SDL's own cleanup frees the callables (F11);
  4. `SDL_AttachVirtualJoystick(&copy)`; on 0 call `unregisterCallback(key)` (harmless if SDL's Cleanup already ran, F11) and be empty;
  5. open the device: `joystick_ = Joystick::open(id)`, so virtual setters have an open joystick (F9) and `update` fires; if the open fails, detach and be empty.
- Members: `SDL_JoystickID id_ = 0; Joystick joystick_; detail::SubsystemHold hold_;`. Empty when `id_ == 0` or `hold_` is stale (after `SDL_Quit`, which detached the device and ran Cleanup, F3, F11); a stale or empty VirtualJoystick makes no SDL call in its destructor.
- Destruction / `reset()`: if not empty, `SDL_DetachVirtualJoystick(id_)` (runs Cleanup), then reset `joystick_`, then `hold_`. Move constructor/assignment (`noexcept`), deleted copy, `swap`.
- `SDL_JoystickID release() noexcept`: gives up the detach duty and returns the ID (0 if empty); drops `joystick_` and `hold_`. The callables stay registered until SDL detaches the device (caller's `SDL_DetachVirtualJoystick` or joystick quit) and runs Cleanup. `@warning` that dropping the last joystick hold quits the subsystem, which detaches the device.
- `SDL_JoystickID getID() const` (0 if empty), `explicit operator bool() const`, `Joystick getJoystick() const` (a borrowed `Joystick` of the open device; empty if empty).
- Setters (on the held open joystick; refuse an empty VirtualJoystick with `SDL_InvalidParamError("joystick")`): `bool setAxis(int axis, Sint16 value)`, `bool setBall(int ball, Sint16 xrel, Sint16 yrel)`, `bool setButton(int button, bool down)`, `bool setHat(int hat, Uint8 value)`, `bool setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure)`, `bool sendSensorData(SDL_SensorType type, Uint64 sensorTimestamp, float const *data, int numValues)` — refuses `numValues < 0` (`SDL_InvalidParamError("num_values")`) and `data == nullptr && numValues > 0` (`SDL_InvalidParamError("data")`) (F8). Doxygen: values reach the joystick at the next `Joystick::update()` (F9).
- Callback Doxygen names the thread (F12) and that the joystick lock is held; a callable that throws terminates the program (trampolines are `noexcept`).

### Tests (headless)
- Initialize with `SDL_InitSubSystem(SDL_INIT_JOYSTICK)` or `Sdlx::Subsystem`/`detail::SubsystemHold`; `GTEST_SKIP()` if it fails. `TearDown` calls `SDL_Quit()`. No video, no windows.
- Joystick tests make devices with raw `SDL_AttachVirtualJoystick` (desc set up with `SDL_INIT_INTERFACE(&desc)`, `desc.type = SDL_JOYSTICK_TYPE_GAMEPAD` or `..._UNKNOWN`, `naxes`/`nbuttons`/`nballs`/`nhats`, `name`, `vendor_id`, `product_id`) and drive inputs with raw `SDL_SetJoystickVirtual*` + `Joystick::update()`; VirtualJoystick tests use `VirtualJoystick`.
- Never assume `Joystick::getAll()` holds only test devices (F18); look for the test IDs.
- Suites and required coverage:
  - `JoystickTest`: open/creation, failure (unknown ID, subsystem down), empty object, moves, `borrow`/`fromID`/`fromPlayerIndex`/`release`/`reset`, every static and member, Sdlx's own checks (empty handle, negative index, `sendEffect` args), `Joystick::Lock` (nesting; SDL calls work while locked).
  - `JoystickLifetime`: two owners of one ID share a pointer and closing one leaves the other alive; detached device: owner stays valid (`isConnected()` false) until closed and `open` of its ID fails; `SDL_Quit` with an owner alive → owner and borrowed read empty, destructor makes no call; borrowed handle reads empty after the owner's real close; owner holds the subsystem (`SDL_WasInit(SDL_INIT_JOYSTICK)` stays set while it lives after the test's own init count is dropped).
  - `JoystickLifetimeSdlBehavior`: assert raw SDL facts F1, F2 (properties destroyed only at the last close, observed through a property cleanup or `getObjectState(...)->alive()`), F3 (force-close at quit), F5, F11 (Cleanup called at detach, at joystick quit, and on a post-copy attach failure such as `ntouchpads = 1` with `touchpads = nullptr`), F14.
  - `VirtualJoystickTest`: attach (ID non-zero, `Joystick::isVirtual`, name, type, GUID info vendor/product), empty object, moves, `release`, setters reach state after `Joystick::update()`, setter index errors, `sendSensorData` arg checks, each of the 7 callbacks invoked with SDL's arguments (change values between calls, F13), absent callable → `That operation is not supported`, capability properties set only for present callables.
  - `VirtualJoystickLifetime`: destructor detaches (ID no longer in `getAll()`, another owner `Joystick` reads `isConnected()` false but stays valid) and frees the callables (a `std::shared_ptr` captured by a callable is released: `use_count` drops); `SDL_Quit` with a VirtualJoystick alive → it reads empty, callables freed, destructor makes no call; released device detached by raw `SDL_DetachVirtualJoystick` frees its callables.

### Documentation edits (one step, after the code)
- `README.md` `## Status` list: one bullet in the style of the existing ones (e.g. the `AudioDevice` bullet): joysticks (`Joystick`) that hold the joystick subsystem and read as empty once SDL closes them, statics that enumerate and query by ID, a scoped `Joystick::Lock`, and virtual joysticks (`VirtualJoystick`) with `std::function` callbacks.
- `CLAUDE.md`: in the first paragraph's list of RAII wrappers add `Joystick`, `Joystick::Lock` and `VirtualJoystick` (keep the sentence grammatical: `..., AudioDevice, AudioStream, Joystick, Joystick::Lock and VirtualJoystick are the only RAII wrappers so far`); add ONE "Things that aren't obvious from one file" bullet `**\`Joystick\` and \`VirtualJoystick\` (\`SDL_joystick.h\`):** ...` covering: move-only because reopening fails for an unplugged device; observed through its properties (destroyed only at the last close) so it reads empty after quit's force-close; owner holds the joystick subsystem; Sdlx's own checks (empty handle, negative index, effect and sensor arguments); VirtualJoystick opens its device so setters work and values arrive at `Joystick::update()`; callables registered by key and freed in SDL's `Cleanup`, which SDL also calls on post-copy attach failures; tests use virtual joysticks and skip if the subsystem can't initialize.
- `DEVELOPMENT.md` `## Architecture` list: one line each, format `- **Joystick** (\`Joystick.h\`): ...` and `- **VirtualJoystick** (\`VirtualJoystick.h\`): ...`, placed after the `AudioStream` entry. Nothing about progress.

## Constraints
- C++17, no extensions. MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors: zero warnings on both.
- Every public header compiles on its own: include everything used (`<SDL3/SDL.h>`, `"Lifetime.h"`, `"Properties.h"`, `<functional>`, `<memory>`, `<string>`, `<vector>`, ...).
- No exceptions. A failed constructor leaves an empty object; functions return SDL's `bool` or sentinel; the caller reads `SDL_GetError`.
- No wrapper stores a raw pointer to another wrapped object (VirtualJoystick holds a `Joystick`, not an `SDL_Joystick *`). No implicit conversion to the raw handle. Every member reaches SDL through `get()`.
- Callbacks: `std::function` behind `noexcept` trampolines; a callable is never deleted while SDL may still call it.
- Returned memory: `std::string` for strings, `std::vector` for lists; never a raw pointer the caller frees.
- `@warning` only for unenforceable rules: raw pointers from `get()`/`release()`, use from several threads, destruction bypassing Sdlx.
- Style: Doxygen `//!` comments on every declaration with `@param` for every parameter and `@return` where applicable; Doxygen must produce zero warnings. clang-format: Microsoft style, 120 columns (`.clang-format`). PascalCase types; camelCase functions; members camelCase with `_` suffix; file-scope variables `g_` prefix; class/function statics `s_` prefix; constants, macros, enum values UPPER_SNAKE_CASE; plain-struct fields (`Callbacks`) no suffix.
- An SDL behavior that contradicts this brief's SDL facts is a finding: stop and report it (needs-human); do not work around it.
- Tests: headless, no windows, no real hardware assumptions; no existing test weakened or deleted.
- Do not change `project(... VERSION ...)` in `CMakeLists.txt`, `CMakePresets.json`, CI workflows, or anything under `build/`. Nothing is pushed; `sudo` is never used.
- Every step that adds or changes C++ source must have an acceptance check that compiles and tests on BOTH platforms (`bash tools/build-and-test.sh <dir>` and `bash tools/check-linux.sh`), not only a grep.
- Never run a formatter or auto-fixer on files under `implementation-artifacts/`.

## Assumptions
- The kernel (`Lifetime.h`), helpers (`Memory.h`), `Properties` and `Subsystem` behave as documented in `CLAUDE.md` and their headers.
- SDL 3.4.20 is built with `SDL_JOYSTICK_VIRTUAL` on both Windows and Linux (default configuration), and `SDL_InitSubSystem(SDL_INIT_JOYSTICK)` succeeds headless on this machine and in WSL.
- `Gamepad` (next milestone) will use `Joystick::borrow` and the joystick's properties; nothing here needs to anticipate it beyond the API above.

## Out of scope
- `SDL_gamepad.h`, `Gamepad`, haptics, sensors, `SDL_guid.h` functions.
- Changes to `Event` (no `Event::getJoystick`), the kernel, or other existing classes.
- Edits to `docs/sdl-exclusions.txt`, `CMakePresets.json`, CI workflows, the version.
- clang-format, clang-tidy and Doxygen as automated gates (still project rules).

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# SDL_joystick.h is fully wrapped
cmd: cmake -DHEADERS=SDL_joystick.h -P tools/SdlCoverage.cmake
expect: exit 0
# Joystick tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Joystick' --no-tests=error
expect: exit 0
# VirtualJoystick tests exist and pass
cmd: ctest --test-dir build -C Release -R '^VirtualJoystick' --no-tests=error
expect: exit 0
# Joystick lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^JoystickLifetime' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Joystick\.h' CMakeLists.txt && grep -q 'Joystick' README.md && grep -q 'Joystick' CLAUDE.md
expect: exit 0
```
