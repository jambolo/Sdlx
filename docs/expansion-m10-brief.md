# expansion-m10 — Brief

## Goal
Wrap SDL 3.4's `SDL_sensor.h` (all 14 functions) in a new class `Sdlx::Sensor` (public header `include/Sdlx/Sensor.h`): a move-only owner of an `SDL_Sensor *` that holds the sensor subsystem, observes its sensor and checks the SDL session; plus static enumeration/query/update functions; tests; docs; and remove `deferred SDL_sensor.h` from `docs/sdl-exclusions.txt`.

## Context

### Repository facts (read at commit c1eb50d; line numbers shift with edits, re-verify against live source)
- Sdlx: C++17 library wrapping SDL3. Namespace `Sdlx`; internal helpers in `Sdlx::detail`.
- Working branch: `milestone/10-sensor`. Repo root `C:/Users/John/Projects/Sdlx` (Git Bash path `/c/Users/John/Projects/Sdlx`; WSL path `/mnt/c/Users/John/Projects/Sdlx`).
- File convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- `CMakeLists.txt`:
  - `PUBLIC_HEADERS` list (alphabetical, one path per line, 4-space indent): add `include/Sdlx/Sensor.h` between `include/Sdlx/Sdlx.h` and `include/Sdlx/Session.h`.
  - `SOURCES` list: add `src/Sensor.cpp` between `src/Sdlx.cpp` and `src/Session.cpp`.
  - Do NOT change `project(... VERSION 0.0.1 ...)`.
- `test/CMakeLists.txt` globs `test/*.cpp` (`file(GLOB SOURCES "*.cpp")`, no CONFIGURE_DEPENDS); each file becomes executable `Sdlx_<filename>`; tests registered with `gtest_discover_tests`, so a ctest name is `<Suite>.<Test>`. `src/` is on the tests' include path (tests may `#include "Lifetime.h"`). A new test file needs a CMake re-configure to be picked up (editing `CMakeLists.txt` also triggers one at the next build).
- Public headers are included by consumers as `<Sdlx/X.h>`; sources include headers by bare name (`#include "Sensor.h"`).
- Internal headers live in `src/` (`Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`), are in `PRIVATE_HEADERS`, are not installed, and NO public header may include them, directly or indirectly. A public header names an internal type only through a forward declaration in its own `namespace detail { ... }` block and stores it behind a pointer: `std::shared_ptr<detail::ObjectState>` for observation, `std::shared_ptr<detail::SubsystemHoldState>` for a subsystem hold. Any member function needing a complete internal type (`get()`, which calls `ObjectState::alive` and `isCurrentSession`) is defined in the `.cpp`, not inline. `Sdlx_verify_interface_header_sets` compiles each public header alone with only `include/` on the path, so a public header including an internal one fails the gate.

### Closest existing class: `Joystick` (follow its shape exactly)
- `include/Sdlx/Joystick.h` (423 lines), `src/Joystick.cpp` (606 lines), `test/JoystickTest.cpp` (837 lines). Read the class declaration, `take`, the constructors, `open`, `borrow`, `fromID`, `destroy`, `get`, `release`, `reset`, `swap`, `getAll`, `getProperties` in `src/Joystick.cpp` lines 1-275, and the fixtures at `test/JoystickTest.cpp` lines 1-30 and 115-310.
- Joystick.h shape: includes `"Properties.h"`, `<SDL3/SDL.h>`, `<memory>`, `<string>`, `<vector>`; forward declares in `namespace detail { class ObjectState; class SubsystemHold; struct SubsystemHoldState; }`; private members `joystick_`, `owns_`, `state_` (`std::shared_ptr<detail::ObjectState>`), `hold_` (`std::shared_ptr<detail::SubsystemHoldState>`); private `void destroy() noexcept;` and `void take(SDL_Joystick *, bool owns, detail::SubsystemHold hold) noexcept;`.
- Joystick.cpp patterns:
  - `take`: return if null; `state = detail::getObjectState(SDL_GetJoystickProperties(joystick))`; if `!state` → close if owner, return (hold dropped after the close); else store pointer, owns, state, hold (moved).
  - adopting ctor / `reset(raw)`: `destroy()` (reset only); return if null; `detail::SubsystemHold hold(SDL_INIT_JOYSTICK)`; if `!hold` → `SDL_CloseJoystick(raw)`, return; `take(raw, true, std::move(hold))`.
  - `open(id)`: hold FIRST, then `SDL_OpenJoystick(id)`; failure → empty `Joystick()`.
  - `borrow(raw)`: `take(raw, false, detail::SubsystemHold())`. `fromID(id)`: `borrow(SDL_GetJoystickFromID(id))`.
  - `destroy`: `raw = get(); if (owns_ && raw) SDL_CloseJoystick(raw);` clear fields; `hold_.reset()` LAST (it may quit the subsystem).
  - `get()`: `(state_ && state_->alive()) ? joystick_ : nullptr`.
  - `release()`: returns `get()`, clears all fields including the hold.
  - `owns()` inline: `owns_ && get() != nullptr`. `explicit operator bool` inline: `get() != nullptr`. `friend void swap(a, b)` inline calling member `swap`.
  - member on empty handle: `SDL_InvalidParamError("joystick"); return <failure value>;` (a `bool` function does `return SDL_InvalidParamError(...)`, which returns false).
  - `getProperties()`: empty → error + `Properties()`; else `Properties::borrow(SDL_GetJoystickProperties(j))`.
  - `getAll()`: `int count = 0; return detail::takeArray(SDL_GetJoysticks(&count), count);`
- `Gamepad` (`src/Gamepad.cpp` lines 60-190) shows the session check: it stores `std::uint64_t session_` and `get()` returns `gamepad_ != nullptr && detail::isCurrentSession(session_) ? gamepad_ : nullptr`. `Gamepad::getSensorData` (`src/Gamepad.cpp` lines 443-459) shows the argument checks: empty handle first, then `if (numValues < 0) return SDL_InvalidParamError("num_values");`, then `if (data == nullptr) return SDL_InvalidParamError("data");`.

### Kernel API (`src/Lifetime.h`, namespace `Sdlx::detail`, include only from `.cpp` and tests)
- `std::uint64_t currentSession() noexcept;` — current SDL session number, 0 on failure.
- `bool isCurrentSession(std::uint64_t session) noexcept;` — true iff nonzero and equal to current; makes no SDL call.
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept;` — get-or-create the object's state block on its properties; null on failure (including props 0). `ObjectState::alive()` turns false when SDL destroys those properties.
- `class SubsystemHold`: `SubsystemHold() noexcept` (empty); `explicit SubsystemHold(SDL_InitFlags flags) noexcept` (accepts `SDL_INIT_SENSOR`; empty + SDL error on init failure); `explicit operator bool`; an rvalue converts to `std::shared_ptr<SubsystemHoldState>`; `explicit SubsystemHold(std::shared_ptr<SubsystemHoldState>)`. `SDL_InitFlags heldFlags(std::shared_ptr<SubsystemHoldState> const &) noexcept` reads a stored hold (0 if null or stale).
- `src/Take.h`: `template <class T, class Count> std::vector<T> takeArray(T *items, Count const &count) noexcept` — copies an SDL-allocated array and `SDL_free`s it; count taken by reference on purpose; empty on null or `bad_alloc`.
- `include/Sdlx/Properties.h`: `Properties::borrow(SDL_PropertiesID)` returns a non-owning handle (`owns()` false); `Properties()` is empty.
- SDL error helpers: `SDL_InvalidParamError("x")` sets `Parameter 'x' is invalid` and returns `false`. `SDL_OutOfMemory()` sets the out-of-memory error and returns false.

### SDL 3.4.20 facts (source `build/_deps/sdl3-src/src/sensor/SDL_sensor.c`, header `build/_deps/sdl3-src/include/SDL3/SDL_sensor.h`; never edit anything under `build/`)
- The 14 functions (header lines 159-310): `SDL_GetSensors(int *count)` → `SDL_SensorID *` (0-terminated, caller frees); `SDL_GetSensorNameForID(id)` → `const char *` (SDL-owned persistent string, NULL on failure); `SDL_GetSensorTypeForID(id)` → `SDL_SensorType` (`SDL_SENSOR_INVALID` = -1 on failure); `SDL_GetSensorNonPortableTypeForID(id)` → `int` (-1 on failure); `SDL_OpenSensor(id)` → `SDL_Sensor *`; `SDL_GetSensorFromID(id)` → `SDL_Sensor *` (an already-open sensor or NULL); `SDL_GetSensorProperties(s)` → `SDL_PropertiesID`; `SDL_GetSensorName(s)` → `const char *`; `SDL_GetSensorType(s)`; `SDL_GetSensorNonPortableType(s)` → `int`; `SDL_GetSensorID(s)` → `SDL_SensorID` (`typedef Uint32`, 0 on failure); `SDL_GetSensorData(s, float *data, int num_values)` → `bool`; `SDL_CloseSensor(s)`; `SDL_UpdateSensors(void)`.
- ID lookup (`SDL_GetDriverAndSensorIndex`, line ~221-240): only IDs > 0 can match; failure sets exactly `Sensor <id> not found` (e.g. `Sensor 0 not found`). Used by `SDL_GetSensorNameForID`, `SDL_GetSensorTypeForID`, `SDL_GetSensorNonPortableTypeForID`, `SDL_OpenSensor`.
- `SDL_GetSensorFromID` searches only the open list and sets NO error when it finds nothing.
- `SDL_OpenSensor` (line ~297): looks the ID up in the driver's device list FIRST (fails for an unplugged sensor even if it is open), then, if the sensor is already open, returns the SAME pointer with `++ref_count` (line ~319). New sensor: `ref_count` 1.
- Properties: created lazily by `SDL_GetSensorProperties` (line ~394); destroyed by `SDL_CloseSensor` only when `--ref_count` reaches 0 (line ~510), right before the sensor is freed.
- Sensor quit (`SDL_QuitSensors`, line ~539): sets each open sensor's `ref_count` to 1 and closes it, so every open sensor's properties are destroyed and the sensor freed; then quits the events subsystem it initialized. `SDL_Quit` calls `SDL_QuitSubSystem(SDL_ALL_SUBSYSTEM_FLAGS)` (sensor quit included) BEFORE `SDL_QuitProperties`, so at `SDL_Quit` the sensor's properties are destroyed while the session is still current.
- `CHECK_SENSOR_MAGIC` (line 63) is a `CHECK_PARAM` check (`SDL_InvalidParamError("sensor")` → `Parameter 'sensor' is invalid`), compiled out under `SDL_DISABLE_INVALID_PARAMS`; it guards every per-sensor function (properties, name, type, non-portable type, ID, data, close). Without it a null or freed sensor is dereferenced.
- `SDL_GetSensorData` (line ~478): no check of `data` or `num_values` at all: `num_values = SDL_min(num_values, 16); SDL_memcpy(data, sensor->data, num_values * sizeof(float))` — a negative count becomes a huge copy, null data crashes. At most 16 values are written (SDL's internal `float data[16]`); entries past 16 are left untouched.
- `SDL_UpdateSensors` returns at once when `SDL_WasInit(SDL_INIT_SENSOR)` is 0.
- `SDL_INIT_SENSOR` (0x00008000) implies `SDL_INIT_EVENTS`. Init fails only if no driver initializes. Drivers in this build: Windows → the Windows sensor driver only (COM sensor manager; may report real sensors on laptops; `SDL_InitSubSystem(SDL_INIT_SENSOR)` can fail if the sensor manager event sink can't be set); Linux (WSL) → the dummy driver (init succeeds, 0 sensors, open fails). No sensor-driver hint exists. There is no headless virtual sensor.
- `SDL_GetSensors`, `...ForID` statics without the subsystem: safe, report no sensors / not found.

### Design (decided; workers implement exactly this)
`class Sensor` in `include/Sdlx/Sensor.h` / `src/Sensor.cpp`. Mechanisms: move-only owner (reopening fails for an unplugged sensor, as with `Joystick`); observe through the sensor's properties (`ObjectState`); session check (record `detail::currentSession()` at take; design reference item 2.7 requires it; observation alone already empties a handle at sensor quit and `SDL_Quit`, the session check is defense in depth); subsystem hold on `SDL_INIT_SENSOR` for owners, taken BEFORE `SDL_OpenSensor`; borrowed handles hold nothing.

Header (`Sensor.h`) includes `"Properties.h"`, `<SDL3/SDL.h>`, `<cstdint>`, `<memory>`, `<string>`, `<vector>`; forward declares `namespace detail { class ObjectState; class SubsystemHold; struct SubsystemHoldState; }`. Public API (all `noexcept`):

| Member | Behavior |
|---|---|
| `Sensor() noexcept = default;` | empty |
| `explicit Sensor(SDL_Sensor *sensor) noexcept;` | adopts one SDL reference: null → empty; take `SubsystemHold(SDL_INIT_SENSOR)`; failure → `SDL_CloseSensor(sensor)`, empty; else `take(sensor, true, hold)` |
| `[[nodiscard]] static Sensor open(SDL_SensorID id) noexcept;` | hold first (failure → empty, SDL's init error kept), then `SDL_OpenSensor(id)` (failure → empty, SDL's error e.g. `Sensor 0 not found`), then `take` |
| `[[nodiscard]] static Sensor borrow(SDL_Sensor *sensor) noexcept;` | non-owning, holds nothing, observed and session-checked; null → empty |
| `[[nodiscard]] static Sensor fromID(SDL_SensorID id) noexcept;` | `borrow(SDL_GetSensorFromID(id))`; no error set when not open |
| `~Sensor();` move ctor/assign `noexcept`; copy deleted | move leaves source empty; move-assign destroys own first |
| `SDL_Sensor *get() const noexcept;` (in .cpp) | `(state_ && state_->alive() && detail::isCurrentSession(session_)) ? sensor_ : nullptr` |
| `bool owns() const noexcept` (inline) | `owns_ && get() != nullptr` |
| `SDL_Sensor *release() noexcept;` | returns `get()`, clears every field including the hold; caller owns the reference |
| `void reset(SDL_Sensor *sensor = nullptr) noexcept;` | `destroy()`, then adopt like the adopting constructor |
| `void swap(Sensor &other) noexcept;` + inline `friend void swap(Sensor &, Sensor &) noexcept` | swaps all fields |
| `explicit operator bool() const noexcept` (inline) | `get() != nullptr` |
| `static std::vector<SDL_SensorID> getAll() noexcept;` | `int count = 0; return detail::takeArray(SDL_GetSensors(&count), count);` |
| `static std::string getNameForID(SDL_SensorID id) noexcept;` | copy of `SDL_GetSensorNameForID`; `""` when null |
| `static SDL_SensorType getTypeForID(SDL_SensorID id) noexcept;` | `SDL_GetSensorTypeForID` |
| `static int getNonPortableTypeForID(SDL_SensorID id) noexcept;` | `SDL_GetSensorNonPortableTypeForID` |
| `static void update() noexcept;` | `SDL_UpdateSensors()` |
| `Properties getProperties() const noexcept;` | empty → `SDL_InvalidParamError("sensor")`, `Properties()`; else `Properties::borrow(SDL_GetSensorProperties(s))` |
| `std::string getName() const noexcept;` | empty → error, `""`; else copy of `SDL_GetSensorName` (`""` when null) |
| `SDL_SensorType getType() const noexcept;` | empty → error, `SDL_SENSOR_INVALID` |
| `int getNonPortableType() const noexcept;` | empty → error, `-1` |
| `SDL_SensorID getID() const noexcept;` | empty → error, `0` |
| `bool getData(float *data, int numValues) const noexcept;` | checks in order: empty → `SDL_InvalidParamError("sensor")`; `numValues < 0` → `SDL_InvalidParamError("num_values")`; `data == nullptr` → `SDL_InvalidParamError("data")`; then `SDL_GetSensorData`. Doc: SDL writes at most 16 values and leaves the rest untouched |
| `std::vector<float> getData(int numValues) const noexcept;` | empty → `"sensor"` error, `{}`; `numValues < 0` → `"num_values"` error, `{}`; allocate `std::vector<float>(numValues, 0.0f)` in try/catch `std::bad_alloc` → `SDL_OutOfMemory()`, `{}`; `SDL_GetSensorData` failure → `{}`; success → the vector of size `numValues` (entries past 16 stay 0.0f) |

Private: `void destroy() noexcept;` (`raw = get(); if (owns_ && raw) SDL_CloseSensor(raw);` clear fields; `hold_.reset()` last); `void take(SDL_Sensor *sensor, bool owns, detail::SubsystemHold hold) noexcept;` (null → return; `session = detail::currentSession()`; `state = detail::getObjectState(SDL_GetSensorProperties(sensor))`; if `session == 0 || !state` → `SDL_CloseSensor(sensor)` when `owns`, return; else store all); members `SDL_Sensor *sensor_ = nullptr;`, `bool owns_ = false;`, `std::uint64_t session_ = 0;`, `std::shared_ptr<detail::ObjectState> state_;`, `std::shared_ptr<detail::SubsystemHoldState> hold_;` (each with a `//!<` comment).
`src/Sensor.cpp` includes `"Sensor.h"`, `"Lifetime.h"`, `"Take.h"`, `<new>`, `<utility>`; a file-local `toString(char const *)` returning `""` for null (as in `src/Joystick.cpp`). Every one of the 14 SDL functions above must be called in `src/Sensor.cpp` (the coverage tool counts a function as wrapped when `name(` appears under `src/` or `include/Sdlx/`).
Each `//!` doc comment on the class states its form and mechanisms; `@warning` where needed: a borrowed `Sensor` from `borrow`/`fromID` holds nothing; real sensors exist only on some hosts.

### Tests (`test/SensorTest.cpp`, executable `Sdlx_SensorTest`)
- Suites (every name starts with `Sensor`): `SensorTest`, `SensorLifetime`, `SensorLifetimeSdlBehavior`. Fixture `SetUp`: `if (!SDL_InitSubSystem(SDL_INIT_SENSOR)) GTEST_SKIP() << SDL_GetError();`; `TearDown`: `SDL_Quit();`. A test that needs a real sensor takes the first ID of `SDL_GetSensors` and `GTEST_SKIP()`s when there is none. Never assert a sensor count. Never weaken or delete existing tests.
- File header line comment, then includes as in `test/JoystickTest.cpp` (`<Sdlx/Sensor.h>`, `"Lifetime.h"`, `<SDL3/SDL.h>`, `<gtest/gtest.h>`, std headers), `static_assert`s: not copy-constructible/assignable, nothrow move-constructible/assignable, not convertible to `bool`.
- Headless (run on every host where init succeeds):
  - empty object: `!s`, `get() == nullptr`, `!owns()`, `release() == nullptr`, `reset()`/`swap`/move of empties are safe; every member fails with `SDL_GetError()` == `Parameter 'sensor' is invalid` and its failure value (`getProperties()` empty, `getName()` `""`, `getType()` `SDL_SENSOR_INVALID`, `getNonPortableType()` -1, `getID()` 0, `getData(buf, 3)` false, `getData(3)` empty).
  - invalid ID 0: `Sensor::open(0)` empty with `Sensor 0 not found`; `getNameForID(0)` `""`, `getTypeForID(0)` `SDL_SENSOR_INVALID`, `getNonPortableTypeForID(0)` -1, each with `Sensor 0 not found`; `fromID(0)` empty; `borrow(nullptr)` empty and `!owns()`.
  - enumeration: `getAll()` matches `SDL_GetSensors` element for element; every ID nonzero; each listed ID's `getTypeForID` != `SDL_SENSOR_INVALID`.
  - `update()` is safe with and without the subsystem.
  - holds (`SensorLifetime`): after `SDL_Quit()` (subsystem down), `Sensor::open(0)` fails and `SDL_WasInit(SDL_INIT_SENSOR)` is 0 afterwards (the hold taken before opening was dropped).
  - `SensorLifetimeSdlBehavior` headless: `SDL_OpenSensor(0)` is NULL with `Sensor 0 not found`; `SDL_GetSensorFromID(0)` is NULL.
- With a real sensor (skip otherwise): `open(id)` owner: `owns()`, `getID() == id`, `getName() == getNameForID(id)`, type and non-portable type equal the `ForID` values, `getProperties()` valid and `!owns()`; `getData(buf, 3)` true; `getData(3).size() == 3`; `getData(buf, -1)` false + `Parameter 'num_values' is invalid`; `getData(nullptr, 3)` false + `Parameter 'data' is invalid`; `getData(-1)` empty + `num_values` message; move construct/assign; `release()` then caller `SDL_CloseSensor`; `fromID(id)`/`borrow(get())` are non-owning and read empty once the last owner is destroyed; two owners of one ID share one pointer and destroying one leaves the other valid; `SensorLifetime`: owner survives the fixture's `SDL_QuitSubSystem(SDL_INIT_SENSOR)` (hold keeps `SDL_WasInit(SDL_INIT_SENSOR)` nonzero), owner and borrow read empty after `SDL_Quit()` and destroy without crashing; `SensorLifetimeSdlBehavior`: reopening returns the same pointer, a property cleanup on `SDL_GetSensorProperties` runs only at the last `SDL_CloseSensor`, and `SDL_QuitSubSystem(SDL_INIT_SENSOR)` force-closes an open sensor (cleanup ran, `SDL_GetSensorFromID(id)` NULL).

### Documentation edits
- `README.md` Status list (bullets like `- Joysticks (`Joystick`) that hold ...`, lines ~67-72): add one bullet after the Gamepad bullet, e.g. `- Sensors (`Sensor`) that hold the sensor subsystem and read as empty once SDL closes them or after `SDL_Quit`. Static functions enumerate sensors, query them by ID and update them; `getData` reads into an array or a `std::vector<float>`.` (wrap at 120 columns, 2-space continuation indent).
- `AGENTS.md`:
  - first paragraph (line 5, starts `Sdlx is a C++17 library wrapping SDL3`): add `` `Sensor` `` to the RAII wrapper list right after `` `Gamepad` ``.
  - add one "Things that aren't obvious" bullet after the `Gamepad` bullet, starting exactly ``- **`Sensor` (`SDL_sensor.h`):** ``, stating: move-only because `SDL_OpenSensor` looks the ID up in the device list before reusing an open sensor (same pointer, `ref_count` +1); observed through the sensor's properties, which SDL destroys only at the last close (sensor quit and `SDL_Quit` force-close every sensor first), plus a session check; owner holds `SDL_INIT_SENSOR` (taken before opening), borrowed handles (`borrow`, `fromID`) hold nothing; `SDL_GetSensorFromID` sets no error; Sdlx checks empty handle (`Parameter 'sensor' is invalid`), negative count (`num_values`) and null data (`data`) because SDL checks the sensor only with `CHECK_PARAM` and the data arguments not at all; SDL writes at most 16 values; Windows uses the Windows sensor driver (real sensors on some laptops), Linux the dummy driver (no sensors); tests skip what needs a real sensor and never assert a count; `SensorLifetimeSdlBehavior` asserts the SDL behavior relied on (re-run when the SDL pin moves).
- `DEVELOPMENT.md` § Architecture component list: one bullet after the `- **Joystick** (`Joystick.h`)` bullet (line ~117) / VirtualJoystick / Gamepad group, starting exactly ``- **Sensor** (`Sensor.h`): `` and describing the class in one sentence (move-only owner of an `SDL_Sensor` that holds the sensor subsystem, reads as empty once SDL closes it or after `SDL_Quit`, borrowed handles that hold nothing, static functions that enumerate, query by ID and update). Nothing about progress.
- `docs/sdl-exclusions.txt`: delete the line `deferred SDL_sensor.h      2.7` (line 72). Add no `excluded` lines: all 14 functions are wrapped.

### Commands (run from the repository root unless noted)
- Primary gate (Windows, Git Bash): `cmake -S . -B build > /dev/null && bash tools/build-and-test.sh` (re-configure so the new test file is globbed; the script then builds Release with warnings as errors, builds `Sdlx_verify_interface_header_sets`, runs all ctest tests).
- Worker build tree (a worktree has none): `bash tools/build-and-test.sh ~/sb/<step-id>` — short absolute path outside the worktree; it reuses the primary checkout's fetched sources. Re-run `cmake -S <worktree> -B ~/sb/<step-id> > /dev/null` before it after adding a test file to an existing tree.
- Linux gate: `bash tools/check-linux.sh` (builds and tests this checkout headless in WSL Ubuntu).
- Sensor tests only: `ctest --test-dir <build-dir> -C Release -R '^Sensor' --output-on-failure --no-tests=error`, or `<build-dir>/test/Release/Sdlx_SensorTest.exe --gtest_filter=Sensor*`.
- Coverage: `cmake -DHEADERS=SDL_sensor.h -P tools/SdlCoverage.cmake` (lists `missing SDL_sensor.h <function>` and exits 1 for any function neither called under `src/`/`include/Sdlx/` nor excluded).
- clang-format (optional, not a gate; not on PATH): `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>` — only on `.h`/`.cpp` files, never on `docs/*.md`.

## Constraints
- C++17, no extensions; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (CI builds warnings-as-errors).
- Every public header compiles on its own and includes everything it uses. `include/Sdlx/Sensor.h` must not include any header from `src/`.
- No exceptions escape: all API functions `noexcept`; failures leave an empty object or return the failure value with `SDL_GetError` set. Never overwrite `SDL_GetError` in a cleanup path; never call `SDL_CloseSensor(nullptr)`.
- Every member function reaches SDL through `get()`.
- Style: Doxygen `//!` comments with `@param` for every parameter (and `@return`), zero Doxygen warnings; clang-format Microsoft style, 120 columns, braces on their own lines; PascalCase types, camelCase functions, `_` suffix on members, `g_`/`s_` prefixes for file/static variables, UPPER_SNAKE_CASE constants.
- Tests headless: never open real hardware deliberately beyond the first enumerated sensor (opening/reading an existing sensor is allowed); every wait loop has a timeout; skip with `GTEST_SKIP` when a capability is missing.
- SDL pinned `release-3.4.20`. Never edit anything under `build/` or `out/`. Do not change `project()` VERSION, CI workflows or `CMakePresets.json`. Nothing is pushed; no `sudo`.
- Host memory: never run more than one build or test command at a time on this host (concurrent builds exhaust memory).
- Never run a formatter on files under `docs/`.
- An SDL behavior observed to contradict the SDL facts above is a finding: report it (worker report `deviations`), do not work around it.

## Assumptions
- `SDL_InitSubSystem(SDL_INIT_SENSOR)` succeeds on this Windows host and in WSL; if it fails, every test skips (accepted).
- This Windows host likely has no sensors, so real-sensor tests skip here; they are compiled and must still be correct.
- `build/` is configured with the CI settings (warnings as errors, tests, header verification) from earlier milestones.

## Out of scope
- Gamepad sensors (already wrapped on `Gamepad`), sensor events (`SDL_EVENT_SENSOR_UPDATE` stays in `Event`), touch and pen, haptic, camera, and any other milestone.
- Virtual or fake sensors, changes to SDL, to the lifetime kernel, or to other classes.
- Converting existing tests; version bumps; CI changes.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: cmake -S . -B build > /dev/null && bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Header is no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_sensor\.h' docs/sdl-exclusions.txt
expect: exit 0
# Header is wrapped or excluded
cmd: cmake -DHEADERS=SDL_sensor.h -P tools/SdlCoverage.cmake
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Sensor' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Sensor\.h' CMakeLists.txt && grep -q 'Sensor' README.md && grep -q 'Sensor' AGENTS.md
expect: exit 0
# Docs carry the exact entries
cmd: grep -q '(`Sensor`)' README.md && grep -q '^- \*\*`Sensor` (`SDL_sensor\.h`):\*\*' AGENTS.md && grep -m1 '^Sdlx is a C++17 library' AGENTS.md | grep -q '`Sensor`' && grep -q '^- \*\*Sensor\*\* (`Sensor\.h`):' DEVELOPMENT.md
expect: exit 0
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
```
