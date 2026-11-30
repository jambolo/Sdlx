# expansion-m11 — Brief

## Goal
Wrap all 31 functions of SDL 3.4.20's `SDL_haptic.h` in a new public header `include/Sdlx/Haptic.h`: `Haptic` (move-only owner with the session check, holding the haptic subsystem) and `HapticEffect` (move-only owner of one effect slot, tracked by its `Haptic`, so a stale effect never addresses a slot SDL reused). Delete `deferred SDL_haptic.h` from `docs/sdl-exclusions.txt`; document the classes.

## Context

### Repository and build
- Repo root: `C:\Users\John\Projects\Sdlx` (Git Bash: `/c/Users/John/Projects/Sdlx`). Working branch `milestone/11-haptic`. Brief facts read at commit `19178ac`; line numbers below shift with edits, so re-verify against live source.
- C++17 library wrapping SDL3, pinned `release-3.4.20` (sources in `build/_deps/sdl3-src/`; never edit anything under `build/` or `out/`).
- Layout: public headers `include/Sdlx/<Class>.h` (installed; consumers `#include <Sdlx/X.h>`, sources `#include "X.h"` by bare name); sources `src/<Class>.cpp`; internal headers in `src/` (not installed); tests `test/*.cpp`, GoogleTest, each file is its own executable `Sdlx_<filename>`, registered with `gtest_discover_tests`, ctest name `<Suite>.<Test>`; `test/CMakeLists.txt` puts `src/` on the test include path and globs `*.cpp` (no CONFIGURE_DEPENDS: a new test file needs a re-configure, `cmake -S . -B build`).
- `CMakeLists.txt` lists (alphabetical; add new entries in order):
  - `set(PUBLIC_HEADERS` (~line 150-200): add `include/Sdlx/Haptic.h` between `include/Sdlx/GPUUploader.h` and `include/Sdlx/Hints.h`.
  - `set(SOURCES` (~line 225-257): add `src/Haptic.cpp` and `src/HapticEffect.cpp` before `src/Hints.cpp`.
  - `set(PRIVATE_HEADERS` (~line 259-266): add `src/HapticState.h` between `src/GPUShaderLoad.h` and `src/Lifetime.h`.
- Do NOT change `project(... VERSION 0.0.1 ...)` in `CMakeLists.txt` (a change triggers a release tag).
- Gate commands (run from repo root, Git Bash; run ONE build or test command at a time, the host runs out of memory when builds overlap):
  - `bash tools/build-and-test.sh` — Windows: configure with CI settings if needed (preset `ci`, Visual Studio 17 2022, Release, `Sdlx_WARNINGS_AS_ERRORS=ON`, MSVC `/W4`), build, build `Sdlx_verify_interface_header_sets` (every public header compiles alone with only `include/` on the path), run all tests serially. Exit 0 = pass.
  - `bash tools/check-linux.sh` — the same inside WSL Ubuntu 22.04 (g++ 11.4, `-Wall -Wextra -Wpedantic` as errors, headless). Exit 0 = pass.
  - Worker worktree build: `bash tools/build-and-test.sh <short absolute dir outside the worktree, e.g. ~/sb/m11-<step>>` (reuses the primary checkout's fetched dependency sources; long paths break the SDL3_image clone on Windows).
  - Single test: `ctest --test-dir build -C Release -R '^Haptic' --output-on-failure`, or `build/test/Release/Sdlx_HapticTest.exe --gtest_filter=Suite.Test`.
  - Coverage: `cmake -DHEADERS=SDL_haptic.h -P tools/SdlCoverage.cmake` — exits 1 and prints `missing SDL_haptic.h <function>` for each function neither called (`name(` appears under `src/` or `include/Sdlx/`) nor listed in `docs/sdl-exclusions.txt`.
- No clang-format/clang-tidy on PATH; formatting is not a gate, but follow `.clang-format` (Microsoft style, 120 columns, 4-space indent, braces on their own line).

### Conventions (restate in every step that writes code)
- Errors: no exceptions. Failed constructor/factory → empty object; functions return SDL's `bool` or failure sentinel; caller reads `SDL_GetError`. A cleanup path never overwrites `SDL_GetError` (no SDL destroy call on a null/dead handle).
- Every member function reaches SDL through `get()`. SDL calls that crash on `nullptr` or check a parameter only with `CHECK_PARAM` (compiled out under `SDL_DISABLE_INVALID_PARAMS`) get an Sdlx check first, with SDL's exact message (`SDL_InvalidParamError("x")` produces `Parameter 'x' is invalid`).
- Standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `owns()`, `release()`, `reset()`, `swap()`, `explicit operator bool`; no implicit conversion to raw; copy deleted for move-only; `static X borrow(raw)` gives a non-owning handle. No wrapper stores a raw pointer to another wrapped object (it holds that object's wrapper).
- Returned memory: `std::string` copies for strings, `std::vector` for short lists; never a raw pointer the caller frees. `detail::takeArray(SDL_GetHaptics(&count), count)` (`src/Take.h`) copies and frees an SDL array (count taken by reference).
- Public/internal separation: no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`, `GPUShaderLoad.h`, `HapticState.h` or any other `src/` header. A public header names an internal type only by forward declaration in its own `namespace detail { struct X; }` block and stores it behind `std::shared_ptr` (`std::shared_ptr<detail::SubsystemHoldState>` for a hold, `std::shared_ptr<detail::HapticState>` here). An rvalue `detail::SubsystemHold` converts to `std::shared_ptr<detail::SubsystemHoldState>`; test a stored hold with `detail::heldFlags(hold_)`. Any member function needing a complete internal type (`get()` calling `isCurrentSession`, anything touching `HapticState`) is defined in the `.cpp`, not inline.
- Kernel (`src/Lifetime.h`, namespace `Sdlx::detail`): `std::uint64_t currentSession()` (0 on failure), `bool isCurrentSession(std::uint64_t)` (no SDL call; false after `SDL_Quit`), `SubsystemHold(Uint32 flags)` (one shared `SDL_InitSubSystem` per flag; quits when the last hold goes; `operator bool` false on failure; skips the quit after a session change). `ErrorSaver` (public `ErrorSaver.h`) saves/restores `SDL_GetError` across cleanup.
- Style: Doxygen `//!` comments on every public declaration with `@param` for every parameter and `@return`; zero Doxygen warnings. PascalCase types; camelCase functions; members camelCase with `_` suffix (`haptic_`); fields of plain internal structs without suffix; `constexpr`/enum values UPPER_SNAKE_CASE. All public functions `noexcept`. `[[nodiscard]]` on static factories (as `Gamepad::open`). Unenforceable rules documented with `@warning` only.
- Shape references in the repo: `include/Sdlx/Gamepad.h` + `src/Gamepad.cpp` (session check, subsystem hold taken before opening, adopting ctor closes the handle if hold/session fail, move-assign via `X moved(std::move(other)); swap(moved);`, `get()` = `ptr && isCurrentSession(session_) ? ptr : nullptr`), `include/Sdlx/Sensor.h` + `src/Sensor.cpp` + `test/SensorTest.cpp` (latest owner, empty-handle checks, fixture that skips when the subsystem can't init), `include/Sdlx/Joystick.h` (`static Joystick open(SDL_JoystickID)`, `getID()`, `get()`, move-only owner holding `SDL_INIT_JOYSTICK`), `test/JoystickTest.cpp` (virtual joystick: `SDL_VirtualJoystickDesc desc; SDL_INIT_INTERFACE(&desc); ... SDL_AttachVirtualJoystick(&desc)`), `include/Sdlx/GPURenderState.h` + `src/GPURenderStateRegistry.h` (bookkeeping in an internal header).

### SDL 3.4.20 haptic facts (from `build/_deps/sdl3-src/src/`, read at `19178ac`)
- `SDL_HapticID` is `Uint32`; `SDL_HapticEffectID` is `int` (slot index, -1 on failure); `SDL_HapticEffect` is a union whose first field is `SDL_HapticEffectType type` (`Uint16`); `SDL_HAPTIC_INFINITY` is `4294967295U`. Instance IDs come from `SDL_GetNextObjectID()` (global counter, never reused, never 0).
- `SDL_INIT_HAPTIC` (0x1000) implies no other subsystem (`SDL_init.h`; `SDL.c` ~506-520). On Windows, init creates the helper window. Haptic init enumerates devices; with none attached the list is empty.
- Every function taking `SDL_Haptic *` validates it only with `CHECK_HAPTIC_MAGIC` = `CHECK_PARAM(!SDL_ObjectValid(...)) { SDL_InvalidParamError("haptic"); return <fail>; }` (`haptic/SDL_haptic.c:110`). `SDL_InitHapticRumble` reads `haptic->rumble_id` after the check (crash on null when the check is compiled out). → Sdlx refuses an empty handle first in EVERY member: `Parameter 'haptic' is invalid`.
- `SDL_OpenHaptic(id)`: unknown id → NULL, error `Haptic device <id> not found` (`SDL_GetHapticIndex`, used also by `SDL_GetHapticNameForID`, which returns NULL with the same error). If the device is already open, returns the SAME pointer and `++ref_count` (`SDL_haptic.c:208`). A new open sets gain 100 and autocenter 0 on the device when supported. `SDL_OpenHapticFromJoystick` likewise reuses an open haptic and adds a count (`:347`).
- `SDL_GetHapticFromID(id)`: walks the open list, no reference, NULL with no error when not open (`:255`).
- `SDL_CloseHaptic`: `--ref_count`; only at 0 it destroys every effect slot (`SDL_DestroyHapticEffect(haptic, i)` loop, `:428-441`), closes the backend and frees the haptic. `SDL_QuitHaptics` (haptic quit, `:471`) calls `SDL_CloseHaptic` until the list is empty: force-closes every haptic whatever its count, freeing effects. `SDL_Quit` → `SDL_QuitSubSystem(SDL_ALL_SUBSYSTEM_FLAGS)` quits, in order, sensor, gamepad, joystick, then haptic (`SDL.c` ~607-636).
- Effects: `SDL_CreateHapticEffect` returns the first free slot index (`:525-560`); `SDL_DestroyHapticEffect` frees the slot, which the next create reuses at once. So a bare `SDL_HapticEffectID` can silently address a different effect. `ValidEffect` checks only the range `0 <= id < neffects` (`:567`), not whether the slot is in use.
- CHECK_PARAM-only checks besides the haptic: `SDL_HapticEffectSupported` null effect (returns false, no error); `SDL_CreateHapticEffect` null effect (`Parameter 'effect' is invalid`); `SDL_UpdateHapticEffect`: range (`Haptic: Invalid effect identifier.`), null data (`Parameter 'data' is invalid`), type differs from the created effect's type (`Haptic: Updating effect type is illegal.`). Real checks SDL always makes: effect not supported (`Haptic: Effect not supported by haptic device.`), no free slot (`Haptic: Device has no free space left.`), gain/autocenter outside 0-100, no gain/autocenter/pause/status feature, rumble not initialized (`Haptic: Rumble effect not initialized on haptic device`).
- `SDL_GetHapticEffectStatus`: returns true while playing; false with `SDL_ClearError()` when not playing; false with an error otherwise (e.g. `Haptic: Device does not support status queries.`). `SDL_ResumeHaptic` returns true when the device has no pause feature.
- Rumble: `SDL_InitHapticRumble` creates one effect in a slot SDL owns (`haptic->rumble_id`), counted in `SDL_GetMaxHapticEffects`; `SDL_PlayHapticRumble` clamps strength to 0..1 with `<`/`>` comparisons (a NaN strength reaches a float→`Sint16` cast: undefined behavior).
- `SDL_IsMouseHaptic()` / `SDL_OpenHapticFromMouse()`: mouse not haptic → `SDL_OpenHapticFromMouse` returns NULL with `Haptic: Mouse isn't a haptic device.`. SDL bug: when it is haptic, `SDL_OpenHapticFromMouse` passes the backend's device INDEX to `SDL_OpenHaptic` as an instance ID (`SDL_haptic.c:300`), so it usually fails or opens the wrong device; and on Linux `SDL_SYS_HapticMouse` returns 0 (`return SDL_SetError(...)`) when a device can't be opened, so `SDL_IsMouseHaptic` can report true wrongly. Sdlx wraps both as they are and documents this.
- `SDL_IsJoystickHaptic(joystick)`: false (no error) for an invalid joystick, for a gamepad, and for any joystick whose driver is not the platform's force-feedback driver (Windows DirectInput with `DIDC_FORCEFEEDBACK`, Linux evdev) or a HIDAPI haptic; a VIRTUAL joystick is never haptic. `SDL_OpenHapticFromJoystick` on a non-haptic joystick → NULL, `Haptic: Joystick isn't a haptic device.`.
- A haptic opened from a joystick takes NO reference on the joystick. Windows DirectInput borrows the joystick's device (`haptic/windows/SDL_dinputhaptic.c:486-487`: released on haptic close only when `is_joystick == 0`; the joystick releases it at its close, `joystick/windows/SDL_dinputjoystick.c:1136`); Linux opens its own fd on the joystick's path (`haptic/linux/SDL_syshaptic.c:542-578`). So closing the joystick first leaves a Windows haptic using a released device. Because `SDL_Quit` quits joysticks before haptics, a haptic opened from a joystick still open at a raw or `Session` `SDL_Quit` hits that path inside SDL; Sdlx cannot prevent it and documents it with `@warning`.
- `SDL_GetHaptics(&count)` and `SDL_GetHapticNameForID` work only with the haptic subsystem initialized (otherwise the device count is 0); `SDL_GetHapticNameForID` returns a persistent string Sdlx must copy.
- `SDL_OpenJoystick` on an already-open joystick returns the same pointer and adds a reference (so `Joystick::open(joystick.getID())` gives the `Haptic` its own reference to the same `SDL_Joystick`).

### Design (decided; implement exactly)

#### Internal header `src/HapticState.h` (namespace `Sdlx::detail`, in `PRIVATE_HEADERS`)
Header-only bookkeeping shared by one owning `Haptic` and its `HapticEffect`s; includes `<SDL3/SDL.h>`, `"Lifetime.h"`, `<cstdint>`, `<vector>`, `<algorithm>`, `<utility>`.
```cpp
struct HapticState
{
    SDL_Haptic *haptic = nullptr;              // null once the owner closed or released it
    std::uint64_t session = 0;                 // session the owner opened it in
    std::vector<SDL_HapticEffectID> effects;   // slots created through HapticEffect and not yet destroyed or released
    SDL_Haptic *live() const noexcept;         // haptic if non-null and isCurrentSession(session), else nullptr
    void track(SDL_HapticEffectID id);         // push_back (may throw std::bad_alloc)
    bool untrack(SDL_HapticEffectID id) noexcept; // erase one entry; returns whether it was present
    std::vector<SDL_HapticEffectID> close() noexcept; // haptic = nullptr; returns std::exchange(effects, {})
};
```
Not synchronized: a `Haptic` and its effects are used from one thread at a time (`@warning` in the public header).

#### `Haptic` (`include/Sdlx/Haptic.h`, `src/Haptic.cpp`)
- Header includes `<SDL3/SDL.h>`, `"Joystick.h"` (a `Joystick` member), `<cstdint>`, `<memory>`, `<string>`, `<vector>`; forward-declares `namespace detail { struct SubsystemHoldState; struct HapticState; }`. `class HapticEffect;` is in the same header.
- Members (private): `SDL_Haptic *haptic_ = nullptr; std::uint64_t session_ = 0; bool owns_ = false; std::shared_ptr<detail::SubsystemHoldState> hold_; std::shared_ptr<detail::HapticState> state_; Joystick joystick_;` — `state_` and `hold_` only for an owner; `joystick_` only for an owner opened from a joystick. `friend class HapticEffect;` (it reads `state_` and `owns_`).
- Construction / standard members:
  - `Haptic() noexcept = default;` copy deleted; move ctor (exchange all members); move assign = `Haptic moved(std::move(other)); swap(moved); return *this;`; destructor closes (below).
  - `explicit Haptic(SDL_Haptic *haptic) noexcept` adopts one SDL open reference: null → empty; take `detail::SubsystemHold(SDL_INIT_HAPTIC)`, then `currentSession()`, then `std::make_shared<detail::HapticState>()` (catch `std::bad_alloc`); on any failure call `SDL_CloseHaptic(haptic)` before the hold is dropped and stay empty. `@warning`: an adopted haptic opened from a joystick does not keep that joystick open.
  - `[[nodiscard]] static Haptic open(SDL_HapticID id) noexcept`: hold first (`SDL_OpenHaptic` does not init the subsystem: without it the id is "not found"), session, state, then `SDL_OpenHaptic(id)`; NULL → empty with SDL's error.
  - `[[nodiscard]] static Haptic openFromMouse() noexcept`: same order with `SDL_OpenHapticFromMouse()`. Doc the SDL index bug (above).
  - `[[nodiscard]] static Haptic openFromJoystick(Joystick const &joystick) noexcept`: (1) `joystick.get() == nullptr` → `SDL_InvalidParamError("joystick")`, empty; (2) haptic hold; (3) session; (4) `Joystick own = Joystick::open(joystick.getID())` — the Haptic's own SDL reference, since SDL takes none; empty → fail; (5) state; (6) `SDL_OpenHapticFromJoystick(own.get())`; NULL → fail. On failure every acquired resource is dropped (own joystick reference closed, hold released) and SDL's error from the failing call is preserved (wrap the cleanup in `ErrorSaver` if it could change it). On success `joystick_ = std::move(own)`. `@warning`: SDL quits joysticks before haptics, so end such a `Haptic` before `SDL_Quit` (Windows DirectInput haptics use their joystick's device).
  - `[[nodiscard]] static Haptic borrow(SDL_Haptic *haptic) noexcept`: records the pointer and `currentSession()` only (no other SDL call, no hold, no state, `owns_` false). `[[nodiscard]] static Haptic fromID(SDL_HapticID id) noexcept` = `borrow(SDL_GetHapticFromID(id))`. `@warning`: a borrowed handle is not told when its owners close the haptic.
  - `SDL_Haptic *get() const noexcept` (in .cpp): `haptic_ != nullptr && isCurrentSession(session_) ? haptic_ : nullptr`. `bool owns() const noexcept` = `owns_ && get() != nullptr`. `explicit operator bool` = `get() != nullptr`.
  - Close (private, used by destructor, `reset`, move-assign via the temporary): if `owns_` and `state_` and `SDL_Haptic *raw = state_->live()`: for each id in `state_->close()` call `SDL_DestroyHapticEffect(raw, id)`, then `SDL_CloseHaptic(raw)`; else if `state_`: `state_->close()` (no SDL call: session changed). Then `joystick_.reset()`, `hold_.reset()`, clear `haptic_`, `session_`, `owns_`, `state_`. Order matters: effects, then haptic, then the joystick reference, then the hold.
  - `SDL_Haptic *release() noexcept`: `raw = get()`; `state_->close()` if any (its effects read as empty; their slots stay in SDL until SDL closes the haptic); `joystick_.reset()`; `hold_.reset()`; clear; return `raw`. `@warning`: releasing the last haptic hold quits the subsystem, which force-closes the released haptic; a released haptic opened from a joystick no longer keeps its joystick open.
  - `void reset(SDL_Haptic *haptic = nullptr) noexcept` = `Haptic adopted(haptic); adopted.swap(*this);`. `void swap(Haptic &other) noexcept` swaps every member.
- Member functions (each refuses an empty handle first with `SDL_InvalidParamError("haptic")` and returns the failure value in brackets):
  `SDL_HapticID getID()` [0] · `std::string getName()` [""; copy of `SDL_GetHapticName`] · `Uint32 getFeatures()` [0] · `int getMaxEffects()` [-1] · `int getMaxEffectsPlaying()` [-1] · `int getNumAxes()` [-1] · `bool isEffectSupported(SDL_HapticEffect const &effect)` [false] · `bool setGain(int gain)` [false] · `bool setAutocenter(int autocenter)` [false] · `bool pause()` · `bool resume()` · `bool stopEffects()` (SDL_StopHapticEffects) · `bool isRumbleSupported()` · `bool initRumble()` · `bool playRumble(float strength, Uint32 lengthMs)` — after the empty check, refuses NaN strength with `SDL_InvalidParamError("strength")` (`std::isnan`, `<cmath>`) · `bool stopRumble()`. Queries are `const`. Rumble works on borrowed handles too (SDL owns the rumble slot).
- Statics (no hold; need the haptic subsystem initialized): `static std::vector<SDL_HapticID> getAll() noexcept` (`takeArray(SDL_GetHaptics(&count), count)`) · `static std::string getNameForID(SDL_HapticID id) noexcept` ("" on failure, SDL's error) · `static bool isMouseHaptic() noexcept` · `static bool isJoystickHaptic(Joystick const &joystick) noexcept` (`SDL_IsJoystickHaptic(joystick.get())`; false for an empty joystick, no Sdlx error needed: SDL checks validity itself).

#### `HapticEffect` (`include/Sdlx/Haptic.h`, `src/HapticEffect.cpp`)
- Members: `std::shared_ptr<detail::HapticState> state_; SDL_HapticEffectID id_ = -1; SDL_HapticEffectType type_ = 0;`.
- `HapticEffect() noexcept = default;` copy deleted; move ctor (exchange; `id_` → -1 in source); move assign = temp + swap; destructor = `reset()`.
- `HapticEffect(Haptic const &haptic, SDL_HapticEffect const &effect) noexcept`: checks in order — `haptic.get() == nullptr` → `SDL_InvalidParamError("haptic")`; `!haptic.owns_ || !haptic.state_` → `SDL_SetError("The haptic effect needs an owned, open haptic device")` (no SDL call is made with the haptic before these two checks); then `SDL_CreateHapticEffect(raw, &effect)`; -1 → empty with SDL's error; then `state_->track(id)` (on `std::bad_alloc`: `SDL_DestroyHapticEffect(raw, id)`, `SDL_OutOfMemory()`, empty). Store `state_ = haptic.state_`, `id_`, `type_ = effect.type`. SDL copies the effect; it need not outlive the call.
- No adopting constructor and no `borrow`: a raw slot ID carries neither its haptic nor its type (same reasoning as `Timer`).
- `SDL_HapticEffectID get() const noexcept` (in .cpp): `id_ >= 0 && state_ && state_->live() ? id_ : -1`. `explicit operator bool` = `get() >= 0`.
- `Haptic getHaptic() const noexcept`: `Haptic::borrow(state_ ? state_->live() : nullptr)` when `get() >= 0`, else empty.
- `void reset() noexcept`: if `get() >= 0`: `state_->untrack(id_)`, `SDL_DestroyHapticEffect(state_->live(), id_)`; then `state_.reset()`, `id_ = -1`, `type_ = 0` (no SDL call when the haptic was closed, released or the session changed).
- `SDL_HapticEffectID release() noexcept`: `id = get()`; if `id >= 0` `state_->untrack(id)`; clear; return `id` (the slot stays allocated in SDL; the caller destroys it with `SDL_DestroyHapticEffect` or the haptic's close frees it).
- `void swap(HapticEffect &other) noexcept`.
- Operations (an empty effect — default, moved-from, reset, released, or whose `Haptic` closed, released or was invalidated by `SDL_Quit` — fails with `SDL_SetError("Haptic: Invalid effect identifier.")`, SDL's `ValidEffect` message, and returns false):
  `bool update(SDL_HapticEffect const &data) noexcept` — then `data.type != type_` → `SDL_SetError("Haptic: Updating effect type is illegal.")`; then `SDL_UpdateHapticEffect` · `bool run(Uint32 iterations = 1) noexcept` (`SDL_HAPTIC_INFINITY` repeats forever) · `bool stop() noexcept` · `bool getStatus() const noexcept` (true while playing; false with an empty `SDL_GetError` when not playing; false with an error otherwise).
- Class doc: a `HapticEffect` owns one slot and is tracked by the owning `Haptic` it was made from (through the shared `HapticState`, so it follows the `Haptic` across moves); closing that `Haptic` destroys its tracked effects first and every such `HapticEffect` reads as empty; `SDL_Quit` makes it empty with no SDL call. Two owning `Haptic`s of the same device share one SDL haptic (SDL counts opens) but each destroys only its own effects.

### Tests (all suites start with `Haptic`; headless)
- Files: `test/HapticTest.cpp` (suites `HapticTest`, `HapticLifetime`, `HapticLifetimeSdlBehavior`), `test/HapticEffectTest.cpp` (suite `HapticEffectTest`), `test/HapticStateTest.cpp` (suite `HapticState`, includes `"HapticState.h"` by bare name).
- Fixture: `SetUp` calls `SDL_InitSubSystem(SDL_INIT_HAPTIC)` and `GTEST_SKIP() << SDL_GetError()` on failure; `TearDown` calls `SDL_Quit()`. Tests needing a virtual joystick also init `SDL_INIT_JOYSTICK` (skip on failure) and attach with `SDL_AttachVirtualJoystick` (pattern: `test/JoystickTest.cpp`).
- Hard rules: NEVER open an enumerated (real) haptic device (opening changes gain/autocenter), never run an effect or rumble on hardware, never assert a device count (real controllers may be attached). If `SDL_IsMouseHaptic()` is true, skip the mouse failure test rather than open. Every wait has a timeout (none expected here).
- Required coverage:
  - `HapticTest`: empty object (`get()` null, `owns()` false, bool false, move/swap of empty); every member on an empty `Haptic` fails with `Parameter 'haptic' is invalid` and its failure value; `getAll()` equals `SDL_GetHaptics` element-wise; `getNameForID(id)` equals SDL's name for each enumerated id (no open); `getNameForID(0)` → "" and `Haptic device 0 not found`; `open(0)` empty with that error; `fromID(0)` and `borrow(nullptr)` empty; `isMouseHaptic()` equals `SDL_IsMouseHaptic()`; `openFromMouse()` when not mouse-haptic → empty, `Haptic: Mouse isn't a haptic device.`; `isJoystickHaptic(virtual Joystick)` false and `isJoystickHaptic(Joystick())` false; `openFromJoystick(virtual)` → empty, `Haptic: Joystick isn't a haptic device.`; `openFromJoystick(Joystick())` → `Parameter 'joystick' is invalid`.
  - `HapticLifetime`: after `SDL_Quit()`, `open(0)` fails and leaves `SDL_WasInit(SDL_INIT_HAPTIC) == 0` (hold dropped); after `SDL_Quit()`, `SDL_InitSubSystem(SDL_INIT_JOYSTICK)`, attaching a virtual joystick (`id`) and opening it with the test's own `Joystick j = Joystick::open(id)`, `Haptic::openFromJoystick(j)` fails, leaves `SDL_WasInit(SDL_INIT_HAPTIC) == 0`, and after `j.reset()` `SDL_GetJoystickFromID(id) == nullptr` (the Haptic's extra reference was closed); `Haptic::borrow(fake)` with `fake = reinterpret_cast<SDL_Haptic *>(&local)` reads non-empty, `owns()` false, and reads empty after `SDL_Quit()` (no SDL call is made with the fake pointer).
  - `HapticLifetimeSdlBehavior` (asserts SDL facts the design relies on; re-run when the SDL pin moves): after `SDL_Quit()`, `SDL_InitSubSystem(SDL_INIT_HAPTIC)` leaves `SDL_WasInit(SDL_INIT_JOYSTICK | SDL_INIT_EVENTS) == 0`; `SDL_OpenHaptic(0)` → NULL and `Haptic device 0 not found`; `SDL_GetHapticFromID(0)` → NULL; with haptic quit, `SDL_GetHaptics` returns an empty list; `SDL_IsJoystickHaptic(virtual)` false and `SDL_OpenHapticFromJoystick(virtual)` → NULL with `Haptic: Joystick isn't a haptic device.`; when `!SDL_IsMouseHaptic()`, `SDL_OpenHapticFromMouse()` → NULL with `Haptic: Mouse isn't a haptic device.`.
  - `HapticEffectTest`: default effect empty (`get()` -1, bool false, `getHaptic()` empty, `release()` -1, `reset()` harmless); `update`/`run`/`stop`/`getStatus` on an empty effect fail with `Haptic: Invalid effect identifier.`; constructing from an empty `Haptic` → empty, `Parameter 'haptic' is invalid`; constructing from `Haptic::borrow(fake)` → empty, `The haptic effect needs an owned, open haptic device` (no SDL call with the fake); move/swap of empty effects.
  - `HapticState`: with `haptic` = a fake non-null pointer and `session = currentSession()` (SDL initialized): `live()` returns it; `track` 0 and 1; `untrack(0)` true then false; `close()` returns `{1}`, then `live()` null and `effects` empty; a state with the current session reads null from `live()` after `SDL_Quit()`; a null `haptic` reads null.

### Documentation edits
- `docs/sdl-exclusions.txt`: delete the line `deferred SDL_haptic.h      2.6` (under `# Deferred headers`). All 31 functions are wrapped, so no `excluded` line is added. The file must not contain `;`, `[` or `]`.
- `README.md` Status list: one bullet after the `Sensor` bullet (~line 73): haptic devices (`Haptic`) that hold the haptic subsystem, open by ID, from the mouse or from a `Joystick` (keeping that joystick open), read as empty after `SDL_Quit`; effects (`HapticEffect`) that own a slot and read as empty once their `Haptic` closes; rumble; static functions enumerate and name devices.
- `AGENTS.md`: add `Haptic` and `HapticEffect` to the class list in the first paragraph (after `Sensor`); add `HapticState.h` to the "Internal headers live in `src/`" bullet; add one "Things that aren't obvious" bullet `**`Haptic` and `HapticEffect` (`Haptic.h`, `SDL_haptic.h`):**` after the `Sensor` bullet (~line 63) stating: move-only owner, session check, `SDL_INIT_HAPTIC` hold taken before opening; SDL counts opens and haptic quit / `SDL_Quit` force-close; from-joystick keeps its own `Joystick::open` reference (SDL takes none; DirectInput borrows the joystick's device; SDL quits joysticks first at `SDL_Quit`); borrowed handles; effect tracking through `src/HapticState.h` and why (slot reuse); the CHECK_PARAM checks and messages; the `SDL_OpenHapticFromMouse` index bug; the test rules (no real device opened, suites and files).
- `DEVELOPMENT.md`: one line in the Architecture component list after `- **Sensor** (`Sensor.h`)...` (~line 127): `- **Haptic** (`Haptic.h`): ...` (one sentence covering `Haptic` and `HapticEffect`); add `HapticState.h` to the § Internal headers sentence listing internal headers (~line 354). Nothing about progress.

## Constraints
- C++17, no extensions; `cmake_minimum_required(VERSION 3.24...4.5)` unchanged; zero warnings under MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` (warnings are errors in the gates).
- `include/Sdlx/Haptic.h` compiles on its own (only `include/` on the path) and includes no `src/` header.
- SDL pinned `release-3.4.20`; never edit `build/` or `out/`; SDL3_image stays private.
- No existing test is weakened or deleted; no change to `CMakePresets.json`, CI workflows, or the project `VERSION`.
- An SDL behavior found to contradict this brief is a finding: stop and report it (step `fail` with evidence), do not work around it.
- Tests headless; no real haptic device opened, no effect run on hardware, no device counts asserted.
- Nothing is pushed; no `sudo`.
- One build/test command at a time.

## Assumptions
- No headless haptic device exists on Windows or in WSL (owner decision: headless only); the success paths of `open`/`openFromMouse`/`openFromJoystick` and real effect playback are verified by source reading and these SDL facts, not by tests.
- Effect tracking is tested through `detail::HapticState` and the refusal/empty paths of `HapticEffect`.
- The `SDL_Quit` joystick-before-haptic ordering and the `SDL_OpenHapticFromMouse` index bug are SDL defects documented with `@warning`/AGENTS notes, not worked around.
- Haptic initialization succeeds on both the Windows host and WSL; if not, the fixture skips.

## Out of scope
- `Haptic::getJoystick` or any API not listed in Design; a copyable `Haptic`; haptic support in `Gamepad` or `Joystick`.
- Tests on real haptic hardware; any change to `SDL_HINT_JOYSTICK_HAPTIC_AXES` handling.
- Other milestones' headers (`SDL_camera.h`, `SDL_main.h`, ...), CI, presets, version.

## Definition of Done (project)
```dod
# Reconfigure build so new test files are globbed
cmd: cmake -S . -B build > /dev/null
expect: exit 0
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^Haptic' --no-tests=error
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Header is no longer deferred
cmd: ! grep -Eq '^deferred[[:space:]]+SDL_haptic\.h' docs/sdl-exclusions.txt
expect: exit 0
# Header is wrapped or excluded
cmd: cmake -DHEADERS=SDL_haptic.h -P tools/SdlCoverage.cmake
expect: exit 0
# Header is listed and documented
cmd: grep -q 'Haptic\.h' CMakeLists.txt && grep -q 'Haptic' README.md && grep -q 'HapticEffect' AGENTS.md
expect: exit 0
# Internal state header is private and listed
cmd: grep -q 'src/HapticState.h' CMakeLists.txt && grep -q 'HapticState' DEVELOPMENT.md
expect: exit 0
# No public header includes an internal header
cmd: ! grep -rqE '#include[[:space:]]*[<"](Sdlx/)?(Lifetime|Callbacks|Take|GPUCommandBufferState|GPURenderStateRegistry|GPUShaderLoad|HapticState)\.h' include/Sdlx
expect: exit 0
# The version is unchanged
cmd: grep -c 'VERSION 0.0.1' CMakeLists.txt
expect: 1
```
