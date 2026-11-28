# implementation-m21 — Brief

## Goal
Wrap all 73 functions of SDL 3.4.20's `SDL_gamepad.h` in a new copyable class `Sdlx::Gamepad` (each copy holds its own SDL open reference; session check; holds the gamepad subsystem; `getJoystick` returns a borrowed `Joystick`), with statics for enumeration and mappings, plus tests and docs. Milestone 21 of the implementation project (design reference item 1.9, part 2 of 2).

## Context

### Repository
- root: `C:\Users\John\Projects\Sdlx` (Git Bash: `/c/Users/John/Projects/Sdlx`). Working branch `milestone/21-gamepad`. Host Windows 11, Git Bash; WSL distro `Ubuntu` for the Linux gate.
- Sdlx: C++17 static library, namespace `Sdlx`, wraps SDL3 (pinned `release-3.4.20`, sources under `build/_deps/sdl3-src/`; never edit anything under `build/`).
- layout: public headers `include/Sdlx/<Class>.h`; sources `src/<Class>.cpp`; tests `test/<Class>Test.cpp` (every `test/*.cpp` is globbed into its own executable `Sdlx_<filename>`; tests discovered by `gtest_discover_tests`, so ctest names are `<Suite>.<Test>`).
- sources include headers by bare name (`#include "Joystick.h"`) through the private include path `include/Sdlx`; tests and consumers use `#include <Sdlx/Gamepad.h>`.
- `CMakeLists.txt`: a new header must be added to the `PUBLIC_HEADERS` list (contains e.g. `    include/Sdlx/Joystick.h`), a new source to the `SOURCES` list (contains e.g. `    src/Joystick.cpp`). Lists are roughly alphabetical; add `include/Sdlx/Gamepad.h` and `src/Gamepad.cpp` in alphabetical position (case-insensitive). Do not change `project(... VERSION ...)` (a change triggers a release tag).
- no test or CMake change is needed for a new test file (globbed).

### Build and test commands (run from the repository root or a worktree root)
- Windows gate: `bash tools/build-and-test.sh [<build-dir>]` — configures with CI settings if needed (warnings as errors, tests on, public-header verification), builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own), runs all tests with `ctest --output-on-failure --no-tests=error`. Exit 0 = pass. Default build dir is `build/` in the checkout.
- worker worktrees have no build tree: run `bash tools/build-and-test.sh $HOME/sb/m21-<step-id>` (short absolute path outside the worktree; long paths break the SDL3_image clone). In a worktree the script reuses the primary checkout's `build/_deps/*-src` and never downloads.
- Linux gate: `bash tools/check-linux.sh` (from Git Bash; builds and tests the current checkout headless in WSL Ubuntu with GCC 11, preset `ci-linux`; exit 0 = pass). GCC `-Wall -Wextra -Wpedantic` catches errors MSVC does not: every step that adds or changes C++ source runs both gates.
- single test: `ctest --test-dir <build-dir> -C Release -R '^GamepadTest\.' --output-on-failure`.
- coverage: `cmake -DHEADERS=SDL_gamepad.h -P tools/SdlCoverage.cmake` — exit 0 when every function declared in `SDL_gamepad.h` is called somewhere in `src/` or `include/Sdlx/` (or listed in `docs/sdl-exclusions.txt`). At commit a94f3bd it prints 73 `missing SDL_gamepad.h <function>` lines and `73 SDL functions missing`. This milestone wraps all 73; add nothing to `docs/sdl-exclusions.txt`.
- full builds are memory-heavy on this machine; concurrent full builds have been killed for low memory.

### Conventions (restated from CLAUDE.md; workers do not see it)
- C++17, no extensions. MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors: zero warnings.
- every public header compiles on its own: include everything used (`<SDL3/SDL.h>`, `<cstdint>`, `<string>`, `<vector>`, and the Sdlx headers).
- Doxygen: `//!` comments on every public declaration, `@param` for every parameter, `@return` for non-void; zero Doxygen warnings (Doxygen reads `src/` and `include/Sdlx/`). Name the thread for any callback (none here).
- naming: types PascalCase; functions camelCase; class members camelCase with `_` suffix (`gamepad_`); file-scope variables `g_` prefix; static locals/class statics `s_` prefix; `constexpr`, macros, enum values UPPER_SNAKE_CASE. Formatting: clang-format Microsoft style, 120 columns, braces on their own lines (match `src/Joystick.cpp`); formatting is not a gate.
- errors: no exceptions; every function `noexcept`. A failed constructor/factory leaves an empty object; functions return SDL's `bool` or sentinel; the caller reads `SDL_GetError()`.
- returned memory: `std::string` for strings (empty for SDL's `NULL`), `std::vector` for lists; never a raw pointer the caller must free.
- naming of wrappers: drop `SDL_` and the entity noun `Gamepad`, camelCase (`SDL_GetGamepadName` → `getName`, `SDL_GetGamepadNameForID` → static `getNameForID`). Plain SDL structs/enums (`SDL_GUID`, `SDL_GamepadBinding`, `SDL_GamepadType`, `SDL_GamepadAxis`, `SDL_GamepadButton`, `SDL_SensorType`) are used as they are.
- no wrapper stores a raw pointer to another wrapped object (store `Joystick`, never `SDL_Joystick *`; `Gamepad` stores only its own `SDL_Gamepad *`).
- every member reaches SDL through `get()`. Sdlx makes itself every check SDL makes only with `CHECK_PARAM` (compiled out when SDL is built with `SDL_DISABLE_INVALID_PARAMS`), using SDL's own message: `SDL_InvalidParamError("<param>")` sets `Parameter '<param>' is invalid`.
- `@warning` only for rules that cannot be enforced: raw pointers taken through `get()`/`release()`, use from several threads, destruction that bypasses Sdlx.
- tests: GoogleTest; headless (no hardware: joysticks and gamepads are virtual via `SDL_AttachVirtualJoystick` or `Sdlx::VirtualJoystick`); `GTEST_SKIP() << SDL_GetError();` when `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` fails; fixtures call `SDL_Quit()` in `TearDown`. No existing test is weakened or deleted. Lifetime tests live in suites named `GamepadLifetime...`. A test that asserts SDL behavior Sdlx relies on uses raw SDL only and lives in suite `GamepadLifetimeSdlBehavior` (as `JoystickLifetimeSdlBehavior` in `test/JoystickTest.cpp`).
- real controllers may be attached on the Windows machine: never assert exact device counts or `hasAny() == false`; assert that the virtual device's ID is contained.

### Kernel and helper APIs used (`include/Sdlx/Lifetime.h`, everything in `Sdlx::detail`; `include/Sdlx/Memory.h`)
- `std::uint64_t detail::currentSession() noexcept` — current SDL session number (changes exactly when `SDL_Quit` runs); 0 on failure (e.g. SDL cannot create its global properties).
- `bool detail::isCurrentSession(std::uint64_t session) noexcept` — true if nonzero and current; makes no SDL call.
- `class detail::SubsystemHold`: `explicit SubsystemHold(SDL_InitFlags flags)` takes one shared share per flag (exactly one `SDL_InitSubSystem` per flag across all holds; accepts `SDL_INIT_GAMEPAD`); empty on failure with `SDL_GetError` set. Copyable (copies share), movable, `explicit operator bool`, `reset()`, `swap()`, `flags()`. The last hold quits the subsystem; the quit is skipped after a session change.
- `std::string detail::takeString(char *text) noexcept` — copies and `SDL_free`s SDL-allocated text (null → "").
- `std::vector<std::string> detail::takeStrings(char **items, Count const &count) noexcept` — copies an array of strings in one allocation and frees it with one `SDL_free`. Use as `int count = 0; return detail::takeStrings(SDL_GetGamepadMappings(&count), count);`.
- `detail::takeArray(T *items, Count const &count, Convert convert)` — converts and frees an SDL array; for an array of pointers into one allocation: `int count = 0; return detail::takeArray(SDL_GetGamepadBindings(raw, &count), count, [](SDL_GamepadBinding *binding) { return *binding; });`.

### Classes this milestone builds on
- `Sdlx::Joystick` (`include/Sdlx/Joystick.h`, `src/Joystick.cpp`, merged in Milestone 20): move-only owner of one SDL joystick open reference; observes the joystick through its properties (`get()` returns `nullptr` once SDL really closes it, i.e. at the last close or joystick quit's force-close); owner holds `SDL_INIT_JOYSTICK`. `static Joystick borrow(SDL_Joystick *)` → handle with `owns()` false that holds nothing and never closes but still observes. `static Joystick open(SDL_JoystickID)`, `fromID`, `fromPlayerIndex`, `getProperties()` (returns `Properties::borrow(...)`), `getID()`, `isConnected()`, `getName()` and more. Empty-handle members set `SDL_InvalidParamError("joystick")`. `Joystick::sendEffect` refuses `size < 0` (`SDL_InvalidParamError("size")`) and `data == nullptr && size > 0` (`SDL_InvalidParamError("data")`); `Joystick::getPowerInfo` on an empty handle writes `-1` to a non-null `percent` and returns `SDL_POWERSTATE_ERROR`. `Joystick::update()` wraps `SDL_UpdateJoysticks`. `src/Joystick.cpp` is the style model for `src/Gamepad.cpp` (empty-handle checks, `toString(char const *)` helper for strings SDL keeps).
- `Sdlx::VirtualJoystick` (`include/Sdlx/VirtualJoystick.h`): `explicit VirtualJoystick(SDL_VirtualJoystickDesc const &desc, Callbacks callbacks = {})` attaches (holding `SDL_INIT_JOYSTICK`) and opens its own `Joystick`; destructor detaches. `getID()`, `getJoystick()` (borrowed), `setAxis(int, Sint16)`, `setButton(int, bool)`, `setHat`, `setTouchpad(int touchpad, int finger, bool down, float x, float y, float pressure)`, `sendSensorData(SDL_SensorType, Uint64 sensorTimestamp, float const *data, int numValues)`. `Callbacks` struct of `std::function`s: `update`, `setPlayerIndex`, `rumble(Uint16, Uint16) -> bool`, `rumbleTriggers(Uint16, Uint16) -> bool`, `setLED(Uint8, Uint8, Uint8) -> bool`, `sendEffect(void const *, int) -> bool`, `setSensorsEnabled(bool) -> bool`; only callbacks with a callable are given to SDL, so a missing one makes the output call fail with SDL's "not supported" error. Set values arrive at the next `Joystick::update()` / `SDL_UpdateJoysticks()` / `SDL_UpdateGamepads()`.
- `Sdlx::Properties` (`include/Sdlx/Properties.h`): `static Properties borrow(SDL_PropertiesID)` → non-owning handle (`owns()` false).
- `Sdlx::IOStream` (`include/Sdlx/IOStream.h`): move-only owner of `SDL_IOStream`. `get()` (nullptr if empty), `bool close() noexcept`, factories `fromFile(char const *file, char const *mode)`, `fromConstMemory(void const *memory, std::size_t size)`, `fromMemory`, `fromBuffer(std::vector<Uint8>)`, `dynamic()`, `borrow(SDL_IOStream *)`. Convention for every SDL function with a `closeio` flag: two overloads — `IOStream &` leaves the stream open; `IOStream &&` calls SDL with `closeio` false and then closes the stream itself, on success or failure; an empty stream is refused with `SDL_InvalidParamError("src")`. Model (`src/IOStream.cpp`): `SdlPtr<Uint8[]> IOStream::loadFile(IOStream &&src, std::size_t &size) noexcept { IOStream stream(std::move(src)); SdlPtr<Uint8[]> data = loadFile(stream, size); stream.close(); return data; }`.
- session-check model: `Sdlx::Cursor` (`include/Sdlx/Cursor.h`, `src/Cursor.cpp`): members `cursor_`, `session_` (0 if empty), `hold_`; `get()` returns the pointer only while `isCurrentSession(session_)`; owner takes its `SubsystemHold` before creating; `Cursor::borrow` records `currentSession()` (empty if 0) and holds nothing.

### SDL facts (read in `build/_deps/sdl3-src/src/` at SDL 3.4.20, repo commit a94f3bd; line numbers are a snapshot — re-verify against live source)
- F1 `SDL_OpenGamepad(id)` (`joystick/SDL_gamepad.c:3326-3400`) walks the open-gamepad list first under `SDL_LockJoysticks` and, if `gamepad->joystick->instance_id == id`, increments `ref_count` and returns the same pointer — before any connection or mapping check. So reopening an open gamepad by `SDL_GetGamepadID(raw)` always succeeds and returns the same pointer, even after the device was detached. This is what makes `Gamepad` copyable: a copy reopens by ID.
- F2 a new open needs a mapping (`Couldn't find mapping for device (<id>)` otherwise) and calls `SDL_OpenJoystick(id)`: the gamepad owns one joystick open reference, closed in the real close.
- F3 `SDL_CloseGamepad` (`:4303-4344`) ignores an invalid pointer (`SDL_ObjectValid`), decrements `ref_count`, and only at 0 closes its joystick, unlinks and frees the gamepad.
- F4 `SDL_QuitGamepads` (`:4350-4375`, called when the gamepad subsystem quits, including in `SDL_Quit`) force-closes every gamepad (sets `ref_count = 1` and closes).
- F5 `SDL_GetGamepadProperties` (`:3966-3978`) returns `SDL_GetJoystickProperties(gamepad->joystick)`: a gamepad has no properties of its own, so observation cannot tell a gamepad's close from its joystick's (the joystick may outlive the gamepad when someone else holds it open). Hence `Gamepad` uses the session check, not observation.
- F6 `SDL_GetGamepadJoystick` (`:4172-4185`) returns `gamepad->joystick`, which belongs to the gamepad: never close it (wrap with `Joystick::borrow`). `SDL_OpenJoystick` on the same ID returns the same `SDL_Joystick *` with its own counted reference, so a separate `Joystick` owner keeps the joystick (and its properties) alive after the gamepad closes.
- F7 device removal (`SDL_PrivateGamepadRemoved`, `:434-456`) only pushes an event; a detached gamepad stays open and valid until closed; `SDL_GamepadConnected` then returns false.
- F8 `CHECK_GAMEPAD_MAGIC` (`:153-159`) validates the gamepad (`SDL_ObjectValid` and `SDL_IsJoystickValid`) only through `CHECK_PARAM`; every function taking an `SDL_Gamepad *` relies on it (directly or through `SDL_GetGamepadJoystick`). So every `Gamepad` member checks for an empty handle itself: `SDL_InvalidParamError("gamepad")` and SDL's failure sentinel.
- F9 other `CHECK_PARAM`-only checks Sdlx must repeat: `SDL_AddGamepadMapping(NULL)` → `SDL_InvalidParamError("mappingString")`, -1 (`:2580-2583`); `SDL_SetGamepadMapping` with an ID whose GUID is all zero (unknown ID) → `SDL_InvalidParamError("instance_id")`, false (`:2914-2921`); `SDL_AddGamepadMappingsFromFile` with null or empty `file` → `SDL_InvalidParamError("file")`, -1 (`io/SDL_iostream.c:877-879`); `SDL_AddGamepadMappingsFromIO` with a null stream → `SDL_InvalidParamError("src")`, -1 (`io/SDL_iostream.c:1257-1258`).
- F10 `SDL_GetGamepadSensorData` (`:3932-3955`) does `SDL_memcpy(data, ..., min(num_values, 3) * sizeof(float))` with no check of `data` or a negative `num_values`: Sdlx refuses `numValues < 0` (`SDL_InvalidParamError("num_values")`) and `data == nullptr` (`SDL_InvalidParamError("data")`). A sensor the gamepad lacks → false, `That operation is not supported`.
- F11 `SDL_SendGamepadEffect` forwards to `SDL_SendJoystickEffect`: repeat `Joystick::sendEffect`'s checks (`size < 0` → `"size"`, `data == nullptr && size > 0` → `"data"`).
- F12 range checks SDL makes itself (no Sdlx check needed): touchpad and finger indexes in `SDL_GetNumGamepadTouchpadFingers` (returns 0) and `SDL_GetGamepadTouchpadFinger` (`SDL_InvalidParamError("touchpad")` / `("finger")`, `:3715-3780`); axis/button enums in `SDL_GamepadHasAxis`, `SDL_GetGamepadAxis`, `SDL_GamepadHasButton`, `SDL_GetGamepadButton` (loop over bindings); `SDL_GetGamepadStringForType/Axis/Button` return NULL out of range; `SDL_GetGamepadTypeFromString/AxisFromString/ButtonFromString` accept NULL (return the INVALID/UNKNOWN value).
- F13 returned memory: `SDL_GetGamepadMapping`, `SDL_GetGamepadMappingForID`, `SDL_GetGamepadMappingForGUID` return `char *` to `SDL_free` (→ `detail::takeString`); `SDL_GetGamepadMappings(int *count)` returns one allocation of `char *[count+1]` plus strings (→ `detail::takeStrings`); `SDL_GetGamepadBindings(gamepad, int *count)` returns one allocation of `SDL_GamepadBinding *[count+1]` plus elements (→ `detail::takeArray` with a dereferencing converter). Names, paths, serial, the string tables and the Apple SF Symbols names are `const char *` SDL keeps (copy to `std::string`). `SDL_GetGamepads(int *count)` returns an `SDL_JoystickID` array to free (→ `detail::takeArray(SDL_GetGamepads(&count), count)`).
- F14 mappings are global: stored in SDL's mapping list, initialized by `SDL_InitJoysticks` (`joystick/SDL_joystick.c:861`) and freed by `SDL_QuitJoysticks` (`:2294`), so mappings added by the API last until the joystick subsystem quits (in tests: until `SDL_Quit` in `TearDown`). There is no remove function; `SDL_SetGamepadMapping(id, NULL)` sets the placeholder `"*,*,"`. `SDL_ReloadGamepadMappings` (`joystick/SDL_gamepad.c:2470-2490`) quits and re-inits the mapping list (API-added mappings are dropped). `SDL_AddGamepadMapping` returns 1 when a new mapping was added, 0 when an existing one was updated, -1 on error. `SDL_AddGamepadMappingsFromIO` (`:2409-2459`) adds only lines containing `platform:<name>,` whose name matches the running platform (`SDL_GetPlatform()`: `Windows`, `Linux`) and returns the count added. `CreateMappingString` (`:2743-2793`) appends `platform:<SDL_GetPlatform()>,` to a mapping that lacks it, so a mapping read back is not byte-equal to the one added: compare with `find`.
- F15 `SDL_GetGamepadMappings` skips mappings with an all-zero GUID; the mapping functions and by-ID statics need the joystick/gamepad subsystem initialized (they take no hold).
- F16 `SDL_GetGamepadFromID` / `SDL_GetGamepadFromPlayerIndex` return the already-open gamepad (no reference added) or NULL.
- F17 `SDL_GetGamepadAppleSFSymbolsNameForButton/ForAxis` return NULL except on Apple MFi builds (`:4518-4550`): wrap them; on Windows/Linux they return "".
- F18 virtual gamepads (`joystick/virtual/SDL_virtualjoystick.c`): a virtual device whose `desc.type == SDL_JOYSTICK_TYPE_GAMEPAD` gets an automatic mapping (`VIRTUAL_JoystickGetGamepadMapping`, `:793`), so `SDL_IsGamepad(id)` is true and `SDL_OpenGamepad(id)` succeeds right after attach. With `button_mask == 0`, virtual button i maps to `SDL_GamepadButton` i (0 `SOUTH`, 1 `EAST`, 2 `WEST`, 3 `NORTH`, ...; `:201-205`, `:803-857`). With `axis_mask == 0` and `naxes == 6`, virtual axis i maps to `SDL_GamepadAxis` i (`LEFTX`, `LEFTY`, `RIGHTX`, `RIGHTY`, `LEFT_TRIGGER`, `RIGHT_TRIGGER`; `:207-217`); trigger joystick axes start at `SDL_JOYSTICK_AXIS_MIN` (gamepad trigger value 0; `:245-250`), and a trigger joystick value of 32767 reads as gamepad 32767. `desc.ntouchpads` + `desc.touchpads` (`SDL_VirtualJoystickTouchpadDesc{nfingers}`) and `desc.nsensors` + `desc.sensors` (`SDL_VirtualJoystickSensorDesc{type, rate}`) give touchpads and sensors reachable through the gamepad API; `SDL_GetGamepadSensorDataRate` returns the desc's rate. Sensor data reaches the gamepad only if the sensor is enabled: call `setSensorEnabled(type, true)` (works without a `setSensorsEnabled` callback), then `VirtualJoystick::sendSensorData`, then update, then `getSensorData`. SDL auto-assigns player index 0 to a GAMEPAD-type virtual device. SDL 3.4.20 virtual joysticks never copy `nballs` (0 balls).
- F19 `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` also initializes the joystick and events subsystems; headless on both platforms (no video needed).
- F20 instance IDs are never reused, even across `SDL_Quit` (asserted by `JoystickLifetimeSdlBehavior.InstanceIdsAreNeverReused`).
- F21 SDL message for an empty-handle check: `Parameter 'gamepad' is invalid`. `SDL_Unsupported()` sets `That operation is not supported`.

### Design: `class Sdlx::Gamepad` (`include/Sdlx/Gamepad.h`, `src/Gamepad.cpp`)
Includes: `"IOStream.h"`, `"Joystick.h"`, `"Lifetime.h"`, `"Properties.h"`, `<SDL3/SDL.h>`, `<cstdint>`, `<string>`, `<vector>`.

Lifetime (deliverable 1):
- form: owner sharing SDL's count. Copyable: the copy constructor of an owner calls `SDL_OpenGamepad(SDL_GetGamepadID(raw))` (F1), so each copy holds its own SDL reference, and copies the session and the hold; if the reopen fails the copy is empty. A copy of a borrowed handle is a borrowed handle (no SDL call). A copy of an empty handle is empty. Copy assignment = copy-and-swap (self-assignment safe). Moves are `noexcept` and leave the source empty.
- suggested private members: `SDL_Gamepad *gamepad_ = nullptr; std::uint64_t session_ = 0; bool owns_ = false; detail::SubsystemHold hold_;`.
- session check: `get()` returns `gamepad_` only while `detail::isCurrentSession(session_)`, else `nullptr`. After `SDL_Quit` every owner, copy and borrowed handle reads as empty and the destructor makes no `SDL_CloseGamepad` call (F4: SDL already freed it).
- subsystem hold: an owner holds `detail::SubsystemHold(SDL_INIT_GAMEPAD)`, taken BEFORE opening, so only `SDL_Quit` (or an unbalanced raw `SDL_QuitSubSystem` in application code — a documented residual rule) can force-close its gamepad. No observation is installed (F5).
- `Gamepad() noexcept = default;` empty.
- `explicit Gamepad(SDL_Gamepad *gamepad) noexcept` adopts one reference: null → empty; takes the hold, then `currentSession()`; if either fails, `SDL_CloseGamepad(gamepad)` and stay empty.
- `[[nodiscard]] static Gamepad open(SDL_JoystickID id) noexcept`: hold first (empty on failure), then `SDL_OpenGamepad(id)`; failure → empty, SDL's error kept.
- `[[nodiscard]] static Gamepad share(SDL_Gamepad *gamepad) noexcept`: adds a reference to a gamepad someone else holds (reopen by `SDL_GetGamepadID`); null → empty.
- `[[nodiscard]] static Gamepad borrow(SDL_Gamepad *gamepad) noexcept`: records `currentSession()` (empty if 0 or null), holds nothing, `owns()` false, never closes. Document (plain text, as `Cursor::borrow` does) that it is not told when the owners close the gamepad; SDL validates gamepad pointers, so a stale one is rejected unless a new gamepad reuses the address.
- `[[nodiscard]] static Gamepad fromID(SDL_JoystickID id) noexcept` = `borrow(SDL_GetGamepadFromID(id))`; `[[nodiscard]] static Gamepad fromPlayerIndex(int playerIndex) noexcept` = `borrow(SDL_GetGamepadFromPlayerIndex(playerIndex))` (F16).
- standard members: `~Gamepad()` (owner with non-null `get()` → `SDL_CloseGamepad`, then drop the hold last), `SDL_Gamepad *get() const noexcept`, `bool owns() const noexcept` (owner and `get() != nullptr`), `SDL_Gamepad *release() noexcept` (returns `get()`, forgets the reference without closing, drops the hold — document that if this was the last gamepad-subsystem hold, the subsystem quits and force-closes the released gamepad), `void reset(SDL_Gamepad *gamepad = nullptr) noexcept` (closes the current reference, then adopts as the adopting constructor), `void swap(Gamepad &other) noexcept`, `friend void swap(Gamepad &a, Gamepad &b) noexcept`, `explicit operator bool() const noexcept` (`get() != nullptr`). No implicit conversion to `SDL_Gamepad *`.
- `Joystick getJoystick() const noexcept` → `Joystick::borrow(SDL_GetGamepadJoystick(get()))` (F6): `owns()` false, never closes; it observes the joystick, so it reads as empty once the joystick is really closed (the last gamepad copy closed and no other `Joystick` owner holds the ID).
- `Properties getProperties() const noexcept` → `Properties::borrow(SDL_GetGamepadProperties(get()))` (same ID as the joystick's, F5).

Members (deliverable 2), each refusing an empty handle (F8) with `SDL_InvalidParamError("gamepad")` and SDL's sentinel (in parentheses):
- identity/state: `SDL_JoystickID getID()` (0), `std::string getName()`, `std::string getPath()`, `std::string getSerial()` (""), `SDL_GamepadType getType()`, `SDL_GamepadType getRealType()` (`SDL_GAMEPAD_TYPE_UNKNOWN`), `int getPlayerIndex()` (-1), `bool setPlayerIndex(int playerIndex)` (false), `Uint16 getVendor()`, `getProduct()`, `getProductVersion()`, `getFirmwareVersion()` (0), `Uint64 getSteamHandle()` (0), `SDL_JoystickConnectionState getConnectionState()` (`SDL_JOYSTICK_CONNECTION_INVALID`), `SDL_PowerState getPowerInfo(int *percent = nullptr)` (`SDL_POWERSTATE_ERROR`, writes -1 to a non-null `percent`), `bool isConnected()` ← `SDL_GamepadConnected` (false), `std::string getMapping()` ← `SDL_GetGamepadMapping` (""), `std::vector<SDL_GamepadBinding> getBindings()` (empty).
- axes/buttons: `bool hasAxis(SDL_GamepadAxis)`, `Sint16 getAxis(SDL_GamepadAxis)` (0), `bool hasButton(SDL_GamepadButton)`, `bool getButton(SDL_GamepadButton)` (false), `SDL_GamepadButtonLabel getButtonLabel(SDL_GamepadButton)` (`SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN`), `std::string getAppleSFSymbolsNameForButton(SDL_GamepadButton)`, `std::string getAppleSFSymbolsNameForAxis(SDL_GamepadAxis)` ("").
- touchpads: `int getNumTouchpads()` (0), `int getNumTouchpadFingers(int touchpad)` (0), `bool getTouchpadFinger(int touchpad, int finger, bool *down, float *x, float *y, float *pressure)` (false; null outputs allowed).
- sensors: `bool hasSensor(SDL_SensorType)`, `bool setSensorEnabled(SDL_SensorType, bool enabled)`, `bool isSensorEnabled(SDL_SensorType)` ← `SDL_GamepadSensorEnabled`, `float getSensorDataRate(SDL_SensorType)` (0.0f), `bool getSensorData(SDL_SensorType, float *data, int numValues)` (false; plus F10 checks).
- outputs: `bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs)`, `bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs)`, `bool setLED(Uint8 red, Uint8 green, Uint8 blue)`, `bool sendEffect(void const *data, int size)` (F11 checks).
- query members are `const`; members that change device state (`setPlayerIndex`, `setSensorEnabled`, outputs) are non-const.

Statics (deliverable 3), no hold taken, need the gamepad subsystem initialized:
- enumeration: `bool hasAny()` ← `SDL_HasGamepad`, `std::vector<SDL_JoystickID> getAll()` ← `SDL_GetGamepads`, `bool isGamepad(SDL_JoystickID)`, `std::string getNameForID(id)`, `std::string getPathForID(id)`, `int getPlayerIndexForID(id)`, `SDL_GUID getGUIDForID(id)`, `Uint16 getVendorForID(id)`, `getProductForID(id)`, `getProductVersionForID(id)`, `SDL_GamepadType getTypeForID(id)`, `getRealTypeForID(id)`, `std::string getMappingForID(id)`.
- events/update: `void setEventsEnabled(bool)`, `bool eventsEnabled()` ← `SDL_GamepadEventsEnabled`, `void update()` ← `SDL_UpdateGamepads`.
- strings and labels: `SDL_GamepadType getTypeFromString(char const *)`, `std::string getStringForType(SDL_GamepadType)`, `SDL_GamepadAxis getAxisFromString(char const *)`, `std::string getStringForAxis(SDL_GamepadAxis)`, `SDL_GamepadButton getButtonFromString(char const *)`, `std::string getStringForButton(SDL_GamepadButton)`, `SDL_GamepadButtonLabel getButtonLabelForType(SDL_GamepadType, SDL_GamepadButton)`.
- mappings (F9, F13, F14): `int addMapping(char const *mapping)`; `int addMappingsFromFile(char const *file)` ← `SDL_AddGamepadMappingsFromFile`; `int addMappingsFromFile(IOStream &src)` and `int addMappingsFromFile(IOStream &&src)` ← `SDL_AddGamepadMappingsFromIO(src.get(), false)` per the IOStream overload convention (the `&&` overload closes the stream on success or failure); `bool reloadMappings()`; `std::vector<std::string> getMappings()`; `std::string getMappingForGUID(SDL_GUID)`; `bool setMapping(SDL_JoystickID id, char const *mapping)` (null mapping = placeholder `"*,*,"`, F14).

SDL function → wrapper coverage: all 73 functions of `SDL_gamepad.h` appear above exactly once (`SDL_OpenGamepad` in `open`/copy/`share`, `SDL_CloseGamepad` in the destructor/`reset`).

### Test plan facts (`test/GamepadTest.cpp`, one executable `Sdlx_GamepadTest`)
- fixtures: `SetUp` → `if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) GTEST_SKIP() << SDL_GetError();`, `TearDown` → `SDL_Quit();`. Virtual gamepad desc: `SDL_VirtualJoystickDesc desc; SDL_INIT_INTERFACE(&desc); desc.type = SDL_JOYSTICK_TYPE_GAMEPAD; desc.naxes = 6; desc.nbuttons = <n ≥ 4>; desc.name = "Sdlx test gamepad";` plus touchpad/sensor arrays where needed (F18).
- static_asserts: copy-constructible, copy-assignable, nothrow move-constructible and move-assignable, not convertible to `bool`.
- suite `GamepadLifetimeSdlBehavior` (raw SDL only, one test per fact): F1 (same pointer on reopen, also after `SDL_DetachVirtualJoystick`), F3 (close decrements; `SDL_GetGamepadFromID` returns NULL only after the last close), F4 (gamepad subsystem quit force-closes while the joystick subsystem stays up via its own init count), F5 (gamepad properties == its joystick's), F6 (joystick pointer equals `SDL_OpenJoystick(id)`; that extra reference keeps the joystick's properties alive after the gamepad's last close), F14 (an added mapping is gone after `SDL_Quit` and re-init).
- suite `GamepadTest`: open/failure (unknown ID, non-gamepad virtual joystick of type `SDL_JOYSTICK_TYPE_UNKNOWN` → no mapping), empty object (every member's sentinel and `Parameter 'gamepad' is invalid`), copy/move/swap, `borrow`/`share`/`fromID`/`fromPlayerIndex` (player index 0, F18), `release`/`reset`, statics by ID equal members and raw SDL values (do not assume a literal gamepad type), axes/buttons after update (F18 mapping), touchpads, sensors (enable first), rumble/LED/effect with and without `VirtualJoystick::Callbacks`, F10/F11 argument messages, bindings non-empty for the virtual gamepad, string/label statics round-trip (`getStringForAxis(SDL_GAMEPAD_AXIS_LEFTX) == "leftx"`, `getAxisFromString("leftx") == SDL_GAMEPAD_AXIS_LEFTX`), mappings: `addMapping` (1 new, 0 update, -1 + message for null), `getMappingForGUID` contains the added name, `getMappings` grows by one, `addMappingsFromFile(IOStream &&)` with a memory stream whose line ends `platform:` + `SDL_GetPlatform()` + `,` returns 1 and leaves the stream empty, `IOStream &` overload leaves it open, empty stream/null file refused, `setMapping` changes `getMapping` and refuses an unknown ID with `Parameter 'instance_id' is invalid`, `reloadMappings` succeeds.
- suite `GamepadLifetime`: copies share one pointer and each holds a reference (destroying the original leaves the copy valid; `SDL_GetGamepadFromID(id)` is NULL after the last copy); copying after detach succeeds and `isConnected()` is false; `SDL_Quit` with owner, copy and borrowed handle alive → all empty, no crash at destruction; `getJoystick()` is borrowed, equals `SDL_GetGamepadJoystick`, reads empty after the last copy goes, but stays valid while a `Joystick::open(id)` owner exists; owner holds the gamepad subsystem (a test's balanced `SDL_InitSubSystem`/`SDL_QuitSubSystem(SDL_INIT_GAMEPAD)` leaves `SDL_WasInit(SDL_INIT_GAMEPAD)` nonzero and the gamepad open); destroying a borrowed handle does not close.

### Documentation (restated from the project rules)
- `README.md` Status list: one bullet for gamepads (`Gamepad`) after the Joysticks bullet: copies share the gamepad, it holds the gamepad subsystem and reads as empty after `SDL_Quit`, `getJoystick` returns a borrowed `Joystick`, statics enumerate and manage mappings (including from an `IOStream`).
- `CLAUDE.md`: add `Gamepad` to the class list in the first paragraph (after `VirtualJoystick`), and one "Things that aren't obvious" bullet `**\`Gamepad\` (\`SDL_gamepad.h\`):**` after the Joystick bullet stating F1, F5 (session check, no observation), the hold, `getJoystick`/F6, F8-F11 own checks, F14 mappings, and the virtual-gamepad test setup (F18).
- `DEVELOPMENT.md`: one line for `Gamepad` in the Architecture list after the `VirtualJoystick` entry (`- **Gamepad** (\`Gamepad.h\`): ...`), nothing about progress.

## Constraints
- C++17; MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`, zero warnings (warnings are errors in both gates); every public header compiles on its own.
- SDL pinned at `release-3.4.20`; never edit anything under `build/`.
- public API may break, but no existing test is weakened or deleted; existing classes (`Joystick`, `VirtualJoystick`, `IOStream`) change only if a step's instructions say so.
- no wrapper stores a raw pointer to another wrapped object.
- all 73 `SDL_gamepad.h` functions wrapped; nothing added to `docs/sdl-exclusions.txt`.
- tests headless; no real windows; no hardware.
- `project(... VERSION ...)` unchanged; nothing pushed; `sudo` never used; `CMakePresets.json` and CI workflows unchanged.
- formatting/lint (clang-format, clang-tidy) are project rules, not gates; never run a formatter on files under `implementation-artifacts/`.
- an SDL behavior that contradicts F1-F21 or the design (a test of honest behavior failing) is a finding: stop and report (needs-human / amendment), never work around it in code or by weakening a test.
- at most two C++ steps run at once (memory).

## Assumptions
- Milestone 20 (`Joystick`, `VirtualJoystick`) and Milestone 15 (`IOStream`) are merged on the working branch at a94f3bd and their gates pass.
- `tools/build-and-test.sh`, `tools/check-linux.sh` and `tools/SdlCoverage.cmake` work as described; WSL Ubuntu has CMake ≥ 3.25 and a filled dependency cache.
- `SDL_InitSubSystem(SDL_INIT_GAMEPAD)` succeeds headless on Windows and in WSL; virtual GAMEPAD-type devices get a mapping on both.

## Out of scope
- `SDL_joystick.h` changes beyond what a Gamepad step strictly needs; haptic, sensor (`SDL_sensor.h`), HID, `SDL_timer.h` (Milestone 22).
- a `Gamepad::Lock` (use `Joystick::Lock`), any observation of gamepads, gamepad event wrappers beyond `setEventsEnabled`/`eventsEnabled`.
- version bump, release, push, CI workflow or preset changes, clang-format/clang-tidy/Doxygen as automated gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# SDL_gamepad.h is fully wrapped
cmd: cmake -DHEADERS=SDL_gamepad.h -P tools/SdlCoverage.cmake
expect: exit 0
# No gamepad function is excluded or deferred
cmd: grep -ci 'gamepad' docs/sdl-exclusions.txt || true
expect: 0
# Gamepad tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Gamepad' --no-tests=error
expect: exit 0
# Gamepad lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GamepadLifetime' --no-tests=error
expect: exit 0
# Gamepad SDL behavior tests exist and pass
cmd: ctest --test-dir build -C Release -R '^GamepadLifetimeSdlBehavior\.' --no-tests=error
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Gamepad\.h' CMakeLists.txt && grep -q 'src/Gamepad\.cpp' CMakeLists.txt && grep -q 'Gamepad' README.md && grep -q 'Gamepad' CLAUDE.md && grep -q 'Gamepad' DEVELOPMENT.md
expect: exit 0
# Version unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
