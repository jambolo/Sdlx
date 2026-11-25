# Sdlx implementation plan

Written 2026-11-24 against SDL 3.4.20 and Sdlx 0.1.0 (`develop`). This file is the design reference. It does not
track progress: tiers 0 and 1 are scheduled in `implementation-artifacts/implementation-project-plan.md` and
tracked in `implementation-artifacts/implementation-project-ledger.md`.

**Terms.** The work is grouped into four *tiers* by priority, and each tier is a list of numbered *items*. The
project plan maps items to *milestones*. "Phase" and "step" are not used here; they belong to the pipeline that
executes a milestone.

## 1. Goal and scope

Sdlx ports the SDL3 C API to an object-oriented C++17 API:

- An entity that SDL creates or opens, and destroys or closes, becomes a class that does so in its constructor and
  destructor.
- An entity that a family of SDL functions operates on becomes a class with member functions and state.
- Lifetimes are managed and enforced by the library wherever that is feasible, so the user has no destruction order
  to remember.
- The underlying SDL entity stays reachable through an escape hatch.

Three decisions shape everything below:

1. **Hybrid lifetime model** (section 2.3).
2. **The existing API may break.** Sdlx is at 0.1.0 with no release tag. Constructors take wrappers instead of raw
   parents and getters return wrappers. Raw pointers remain only as explicit escape hatches.
3. **Nothing the C++ standard library covers is wrapped** (section 5).

### Baseline

Function counts come from `extern SDL_DECLSPEC` declarations in SDL's headers and from the SDL calls in `src/` and
`include/Sdlx/`.

| Area | SDL header | Declared | Called today | Planned in |
|---|---|---:|---:|---|
| Init | `SDL_init.h` | 10 | 1 | 1.1 |
| Properties | `SDL_properties.h` | 21 | 0 | 1.2 |
| Video | `SDL_video.h` | 114 | 84 | 1.3, 1.6, 3.7 |
| Surfaces, pixels | `SDL_surface.h`, `SDL_pixels.h` | 76 | 60 | 1.3, 1.5, 1.6 |
| 2D rendering | `SDL_render.h` | 102 | 95 | 1.3, 1.6 |
| GPU | `SDL_gpu.h` | 97 | 91 | 1.4, 1.6 |
| I/O streams | `SDL_iostream.h` | 48 | 0 | 1.5 |
| Events | `SDL_events.h` | 20 | 20 | 1.7 |
| Keyboard, mouse | `SDL_keyboard.h`, `SDL_mouse.h` | 48 | 11 | 1.7 |
| Audio | `SDL_audio.h` | 58 | 0 | 1.8 |
| Joystick, gamepad | `SDL_joystick.h`, `SDL_gamepad.h` | 131 | 0 | 1.9 |
| Timers | `SDL_timer.h` | 10 | 1 | 1.10 (3 functions) |
| Hints, log | `SDL_hints.h`, `SDL_log.h` | 26 | 0 | 2.1 |
| Clipboard | `SDL_clipboard.h` | 11 | 0 | 2.2 |
| Dialogs | `SDL_dialog.h`, `SDL_messagebox.h` | 6 | 0 | 2.3 |
| Paths | `SDL_filesystem.h` | 11 | 0 | 2.4 (4 functions) |
| Touch, pen | `SDL_touch.h`, `SDL_pen.h` | 5 | 0 | 2.5 |
| Haptic | `SDL_haptic.h` | 31 | 0 | 2.6 |
| Sensor | `SDL_sensor.h` | 14 | 0 | 2.7 |
| Camera | `SDL_camera.h` | 15 | 0 | 2.8 |
| Process | `SDL_process.h` | 9 | 0 | 3.1 |
| Storage | `SDL_storage.h` | 17 | 0 | 3.2 |
| Async I/O | `SDL_asyncio.h` | 11 | 0 | 3.3 |
| Tray | `SDL_tray.h` | 23 | 0 | 3.4 |
| HID | `SDL_hidapi.h` | 23 | 0 | 3.5 |
| Shared objects | `SDL_loadso.h` | 3 | 0 | 3.6 |
| Vulkan, Metal | `SDL_vulkan.h`, `SDL_metal.h` | 10 | 0 | 3.7 |
| Platform, app entry | `SDL_system.h`, `SDL_main.h` | 39 | 0 | 3.8 |
| Locale, assertions | `SDL_locale.h`, `SDL_assert.h` | 7 | 0 | 3.9 |
| Not wrapped | 14 whole headers (section 5) | 275 | 2 | — |
| **Total** | | **1271** | **365** | |

## 2. Design rules

These apply to every item. Each existing class is brought into line by the retrofit items (1.3, 1.4).

### 2.1 What each kind of SDL thing becomes

| SDL shape | Sdlx form | Examples |
|---|---|---|
| Pointer handle with create/destroy or open/close | Owner class; the constructor creates, the destructor destroys | `Window`, `AudioStream`, `IOStream` |
| Handle that SDL reference-counts | Copyable owner; a copy adds a reference | `Surface`, `Texture`, `Palette`, `Gamepad` |
| ID with open/close | Owner class holding the ID | `AudioDevice`, `Properties` |
| ID that names something SDL owns | Value class holding the ID, with member functions and a static enumerator | `Display` |
| Callback registered with add/remove | Move-only registration object that owns a `std::function` | `Timer`, `EventWatch`, `HintCallback` |
| Paired calls (lock/unlock, begin/end, start/stop, map/unmap) | Scoped guard | `Surface::Lock`, `GPURenderPass`, `Window::TextInput` |
| Functions on subsystem-wide state | Static member functions of the most closely related class | `Keyboard::getState`, `Clipboard::setText` |
| Function that returns memory to `SDL_free` | Returns `std::string`, `std::vector`, or an owning `SdlPtr` | `Display::getAll`, `Clipboard::getText` |
| Plain struct | Used as is | `SDL_Rect`, `SDL_Color`, `SDL_AudioSpec` |
| Stateless query with nothing to own | Not wrapped; call SDL | `SDL_GetPlatform`, `SDL_GetPowerInfo` |

### 2.2 The standard shape and its escape hatches

Every owner keeps the members the existing classes share: an `explicit` constructor that adopts a raw handle,
`get()`, `release()`, `reset()`, `swap()` and `explicit operator bool`, with no implicit conversion to the raw
handle. Three additions make the hatches uniform:

- **`X::borrow(raw)`** returns a non-owning `X` for an object SDL or someone else owns. Getters that used to return
  raw pointers return borrowed handles (`Window::getParent`, `Renderer::getWindow`, `Cursor::getDefault`,
  `Properties::global`). `owns()` tells the two apart.
- **`X::share(raw)`** on reference-counted classes adds a reference, as `Palette::share` does today.
- **Constructors take the parent's wrapper**, not its raw pointer: `Texture(Renderer const &, ...)`,
  `GPUTexture(GPUDevice const &, ...)`. The adopting constructor still takes the raw child.

### 2.3 Lifetime model

**Principle: mirror SDL's ownership tree instead of fighting it.**

- Where SDL destroys dependents along with a parent, the parent is destroyed the moment its owner says so, and
  every dependent wrapper reads as empty from then on: `get()` returns `nullptr`, `operator bool` is false and the
  destructor does nothing. This covers a window and its child windows, a renderer and its textures, and `SDL_Quit`
  and everything.
- Where a dependent only needs its parent to exist, and nobody can see when the parent is destroyed, the dependent
  keeps the parent alive. This covers GPU resources and their device.
- Where SDL counts references itself, copies and dependents use that count.

The mechanisms, each used only where the catalog in section 4 calls for it:

| Mechanism | Used when | How it works |
|---|---|---|
| **SDL share** | SDL counts references | A copy adds a reference. A dependent that needs the object holds a copy. |
| **Sdlx share** | A dependent needs its parent alive, SDL has no count, and delay is invisible | The parent is a copyable handle over an Sdlx-counted block that destroys the SDL object when the last holder lets go. |
| **Observe** | SDL can destroy the object along with something else | A flag attached to the SDL object's own properties is cleared when SDL destroys the object by any path. Wrappers that see it cleared are empty. |
| **Session check** | `SDL_Quit` destroys or invalidates the object | The wrapper records a process-wide session number that changes at `SDL_Quit`. A different number means empty, and no destroy call. |
| **Subsystem hold** | The object needs a subsystem to stay up | The wrapper shares Sdlx's single hold on that subsystem, so only `SDL_Quit` can take it down. |
| **Guard** | Paired calls | A scoped object made only from an lvalue. It holds a share of a counted subject, or is tracked by a move-only subject that ends it first if the subject finishes. |
| **Attached state** | An SDL object needs a C++ callable or bookkeeping for as long as it exists | It lives in the object's state block, not the wrapper, so moving or releasing the wrapper doesn't strand it. |
| **Pre-destroy step** | Something must be undone while the object is still intact | The wrapper runs it before calling SDL's destroy function. It runs only when destruction goes through Sdlx. |

Rules the kernel must follow. Each comes from SDL's source (appendix):

1. One state block per SDL object, reached through one pointer property with a cleanup callback. Get-or-create runs
   inside `SDL_LockProperties`, because a second unlocked set would fire the first block's cleanup.
2. If the property can't be installed, creation fails like any other failure and leaves an empty wrapper.
3. A cleanup callback does atomic writes and plain C++ only. It makes no SDL call: during the final sweep of
   `SDL_Quit`, anything that creates a properties object (including `SDL_Log` and `SDL_SetHint`) spins forever. It
   never writes to the properties being destroyed, and never drops the last share of another object.
4. Observation is installed only where something other than the owner can destroy the object. A sole owner of an
   object that SDL never destroys (`IOStream`, `Storage`, `SharedObject`) needs none.
5. Sdlx makes exactly one `SDL_InitSubSystem` call per subsystem flag and shares it. SDL's own count is a
   non-atomic `Uint8` that wraps at 255. The matching quit call is skipped if the session changed, or it would tear
   down a later session.
6. A software renderer takes no video hold, so it keeps working with video uninitialized.
7. Kernel statics are never destroyed, so wrappers with static storage duration can still consult them.
8. Every member function reaches SDL through `get()`. SDL calls that crash on `nullptr` get a guard, as now.

**What stays a documented rule**, because it can't be enforced:

- Raw pointers taken through `get()` or `release()`, pixel pointers kept after a lock ends, and function pointers
  from a `SharedObject`.
- Memory SDL keeps by pointer (a surface over caller pixels, a memory I/O stream, no-copy audio data). Each gets an
  owning alternative; the borrowing form carries a `@warning`.
- Use from several threads. "Check alive, then use" is not atomic; SDL's threading rules still apply.
- Destruction that bypasses Sdlx (a raw `SDL_DestroyWindow`, a raw `SDL_Quit`) skips pre-destroy steps, so a GPU
  swapchain claim leaks.
- An unbalanced `SDL_QuitSubSystem` in application code can take a subsystem down without a session change.
- Two objects are safe but leak if destroyed after `SDL_Quit`: a `Process` (its pipes) and a `GPUDevice`.

### 2.4 Errors, callbacks, returned memory

- **Errors** are unchanged: no exceptions. A failed constructor leaves an empty object, functions return SDL's
  `bool` or sentinel, and the caller reads `SDL_GetError`.
- **Callbacks** are `std::function`s behind `noexcept` trampolines. A callable that throws terminates the program,
  since an exception can't cross SDL's C frames. The Doxygen comment names the thread each callback runs on.
- **A callable is never deleted while SDL may still call it.** Registrations unregister first; one-shot records
  delete themselves when SDL calls back.
- **Returned memory** never reaches the caller as a raw pointer to free. Strings come back as `std::string`, short
  lists as `std::vector`, large buffers as `SdlPtr<T>` (a `std::unique_ptr` that calls `SDL_free`).

### 2.5 Definition of done for one item

1. Header in `include/Sdlx/` and in `PUBLIC_HEADERS`; source in `src/` and in `SOURCES`.
2. Every function of the SDL family is wrapped or listed in the exclusions file with a reason. The coverage script
   (0.3) reports nothing missing for that header.
3. No wrapper stores a raw pointer to another object. Each row of section 4 that names the class is implemented.
   `@warning` appears only for the residual rules in 2.3.
4. `test/<Class>Test.cpp` covers creation, failure, the empty object, moves and the escape hatches, as existing
   tests do, plus **lifetime tests**: destroy in the wrong order and assert the result (empty, or parent still
   alive), and quit with the object alive where the session check applies.
5. Tests pass headless on both CI runners (2.6). clang-format and clang-tidy are clean. Doxygen has no warnings.
6. `README.md` Status list and `CLAUDE.md` updated, replacing any `CLAUDE.md` bullet the change reverses.
   `DEVELOPMENT.md` gets one line per new component and nothing about progress.
7. One item, or one class of a large item, per commit.

### 2.6 Headless testing rules

- Set driver hints before initializing: video `dummy` (`offscreen` for OpenGL and Vulkan), audio `dummy` or `disk`,
  camera `dummy`.
- No hardware: joysticks and gamepads are virtual (`SDL_AttachVirtualJoystick`).
- Never show UI. A message-box test must set `SDL_HINT_VIDEO_DRIVER=dummy` first; unset, SDL tries every driver's
  message box and would probably open a real, blocking dialog on Windows.
- Skip with `GTEST_SKIP` when a capability is missing, as the GPU tests do.
- Where a subsystem has no headless device (haptic, sensor, camera, tray), test enumeration, failure paths and
  empty-object behavior.

## 3. Tiers and items

Size is relative: S (a day or two), M, L (a week or more).

### Tier 0: Foundations

| # | Item | Size |
|---|---|:-:|
| 0.1 | Lifetime kernel | M |
| 0.2 | Memory and callback helpers | S |
| 0.3 | Coverage script and exclusions file | S |
| 0.4 | Housekeeping | S |

**0.1 Lifetime kernel.** `include/Sdlx/Lifetime.h` (public, because wrappers have members of these types; all in
`Sdlx::detail`), `src/Lifetime.cpp`, `test/LifetimeTest.cpp`. It provides the session number, the per-object state
block (alive flag, session, attached callables, pre-destroy steps), the per-subsystem hold and the Sdlx-share block.
The tests assert every SDL behavior in the appendix under the dummy driver, so they double as the tripwire when the
SDL pin moves. One open point for the tests to settle: whether the dummy driver accepts a parent window at
creation. SDL's source suggests it does; the project notes say parents are unsupported.

**0.2 Memory and callback helpers.** `include/Sdlx/Memory.h`: `SdlPtr<T>`, helpers that copy an SDL-allocated array
or string into a `std::vector` or `std::string`, and the two callback records (registration, one-shot).

**0.3 Coverage script.** A CMake script (`cmake -P`, so no new tool) that lists every function SDL declares and
marks each one wrapped (Sdlx calls it), excluded (listed with a reason in `docs/sdl-exclusions.txt`) or missing. The
plan is complete when nothing is missing.

**0.4 Housekeeping.**
- Add a short "Wrapper design" section and an "Adding a wrapper" procedure to `DEVELOPMENT.md`, drawn from section 2.
- Ignore `docs/html/`: the documented local Doxygen command writes there, beside this file.
- Require SDL 3.4 in `FIND_PACKAGE_ARGS` and `SdlxConfig.cmake.in`. Sdlx already calls 3.4 functions
  (`SDL_CreateAnimatedCursor`), but CMake accepts any SDL 3.
- Reconcile the docs with `Doxyfile.in`: they say Doxygen reads `README.md` and `DEVELOPMENT.md`, but `INPUT` lists
  only `src` and `include/Sdlx`.

### Tier 1: Core

| # | Item | Depends on | Size |
|---|---|---|:-:|
| 1.1 | `Library`, `Subsystem` | 0.1 | S |
| 1.2 | `Properties` | 0.2 | M |
| 1.3 | Retrofit: windows, 2D rendering, surfaces, helpers | 0.1, 1.1, 1.2 | L |
| 1.4 | Retrofit: GPU | 1.3 | L |
| 1.5 | `IOStream` and the `_IO` overloads | 0.2, 1.2 | M |
| 1.6 | Video completion: `Display`, `PixelFormat`, drivers | 1.3 | M |
| 1.7 | Input and events: `Keyboard`, `Mouse`, text input, `EventWatch` | 1.3 | M |
| 1.8 | Audio: `AudioDevice`, `AudioStream` | 1.2, 1.5 | L |
| 1.9 | `Joystick`, `VirtualJoystick`, `Gamepad` | 1.2, 1.5 | L |
| 1.10 | `Timer` | 0.2 | S |

**1.1 `Library` and `Subsystem`** (`SDL_init.h`).
- `Subsystem(flags)` is copyable; copies share Sdlx's hold on those subsystems.
- `Library(flags)` calls `SDL_Init`; its destructor runs any pending pre-destroy steps and then `SDL_Quit`. After
  that, every wrapper of the old session is empty.
- Statics on `Library`: app metadata, `isMainThread`, `runOnMainThread(std::function<void()>, bool wait)`.
- Because wrappers now hold the subsystem themselves, video quits when the last video object goes. Document "keep a
  `Subsystem` or `Library` at application scope" so a lone window doesn't re-initialize video each time.
- Tests use `SDL_INIT_EVENTS` only: quit and re-initialize in one process, and check that old holds do nothing.

**1.2 `Properties`** (`SDL_properties.h`).
- Move-only owner of an ID; `Properties::borrow(id)` for sets that must not be destroyed; `Properties::global()`.
- Typed `set`/`get` for pointer, string, number, float and boolean; `has`, `getType`, `clear`, `copyTo`;
  `names()` returns a vector; `setPointer` with a `std::function` cleanup; `Properties::Lock`.
- Stale IDs are validated by SDL, so no observation is needed.
- Sweep the existing classes: `getProperties()` returns a borrowed `Properties`, and constructors that took an
  `SDL_PropertiesID` take a `Properties const &`.

**1.3 Retrofit: windows, 2D rendering, surfaces, helpers.** One commit per class.

| Class | Change |
|---|---|
| `Window` | Observes its own window and holds video, so a child is empty after its parent is destroyed. Runs pre-destroy steps for itself and its descendants. Getters that return windows return borrowed `Window`s. `getSurface()` returns a borrowed `Surface` that empties when SDL replaces it on resize. |
| `Renderer` | Observes itself. If its window dies first it reads as empty and still frees SDL's leftover allocation. A software renderer holds its `Surface` and takes no video hold. A GPU renderer holds a `GPUDevice` share. It empties its `GPURenderState`s before it is destroyed. `getWindow` and `getTarget` return wrappers. |
| `Texture` | Constructed from a `Renderer const &`; observes its renderer, so it is empty once the renderer or the renderer's window is gone. Adds `share` and `getRenderer`. |
| `Surface` | Adds `share` and `borrow`. `Lock` holds a share. `addAlternateImage` takes a `Surface`. A constructor that copies caller pixels is the owning alternative to wrapping them. `get()` returns `nullptr` after `SDL_Quit`, because SDL frees the format data surfaces point into. |
| `Cursor`, `GLContext` | Hold video and use the session check. `getCurrent`, `getDefault` and `getCurrentWindow` return borrowed handles. |
| `Event` | `getWindow` returns a borrowed `Window`. |
| Helpers | `loadSurface` and `loadColorKeyedSurface` return a `Surface`. `Sprite` holds its sheet `Surface`; `AnimatedSprite` holds a `std::shared_ptr<AnimationGroup const>`. Remove the deprecated `makeColor` and `makeRect`. |

**1.4 Retrofit: GPU.** Keep-alive is required here, not merely tidy: SDL only null-checks the device, so any
release or submit after the device is destroyed uses freed memory, and no backend frees resources the application
didn't release.

| Class | Change |
|---|---|
| `GPUDevice` | Becomes a copyable Sdlx share and holds video (video quit unloads the Vulkan loader the device needs). Skips destroy after `SDL_Quit`. `claimWindow` checks that the window is alive and registers a pre-destroy step on it that releases the claim. Fence functions take `GPUFence`s. |
| Resources, `GPUFence` | Constructed from a `GPUDevice const &` and hold a share of it. `getDevice` returns a `GPUDevice`. |
| `GPUCommandBuffer` | Holds a device share. Tracks its one open pass: beginning another pass, submitting or cancelling ends it and empties the stale pass object. `acquireSwapchainTexture` returns a borrowed `GPUTexture` that empties at submit. |
| Passes | Constructed from a `GPUCommandBuffer &`. Binding functions accept wrappers as well as SDL structs. |
| `GPUTransferBuffer::Map` | Tracked by its buffer; the wrapper overloads of upload and download refuse a mapped buffer. |
| `GPURenderState` | Constructed from a `Renderer const &`. Cleared from its renderer automatically if destroyed while current. |

**1.5 `IOStream`** (`SDL_iostream.h`).
- Move-only owner. Factories: `fromFile`, `fromMemory` and `fromConstMemory` (borrowing, documented), `fromBuffer`
  (owns a `std::vector<Uint8>`), `dynamic`.
- `IOStreamInterface`: an abstract base adapted through `SDL_OpenIO`, deleted in SDL's `close` callback.
- Members: status, size, seek, tell, read, write, flush, the typed little- and big-endian reads and writes.
  Statics: `loadFile` (returns `SdlPtr` and size) and `saveFile`.
- SDL's `closeio` flag becomes two overloads: `IOStream &` leaves the stream open, `IOStream &&` hands it over (SDL
  closes it even on failure).
- Then add the stream overloads on `Surface`: `load`, `loadBMP`, `loadPNG`, `saveBMP`, `savePNG`.

**1.6 Video completion.**
- `Display`: an ID value class with `getAll`, `getPrimary`, `forPoint`, `forRect`, name, bounds, usable bounds,
  orientation, content scale, properties and display modes. `Window::getDisplay` returns one.
- `Window::getAll`, `Window::fromID`, `Window::getGrabbed`.
- `Video` (static only): driver enumeration, current driver, system theme, screensaver control.
- `PixelFormat`: a value class over `SDL_PixelFormat` with name, masks, details and RGB mapping.
- `Surface::convertPixels`, `convertPixelsAndColorspace`, `premultiplyAlpha` (statics).
- `Renderer`: driver enumeration, `fromWindow`, `drawDebugTextFormat`, the Metal and Vulkan pass-throughs.
- GPU texture-format helpers as statics on `GPUTexture`.

**1.7 Input and events.**
- `Keyboard` (static only): devices, names, focus, state, modifiers, key and scancode conversion, screen keyboard.
- `Window::TextInput`: a guard for start/stop that observes its window; composition and input area on `Window`.
- `Mouse` (static only): devices, focus, the three state queries, global warp, capture, relative transform.
  `Window` gains relative mouse mode and `warpMouse`.
- `EventWatch` (a registration owning a `std::function`) and a scoped event filter. `eventLoop` takes
  `std::function`s. The existing raw `addWatch`/`removeWatch` remain as escape hatches.
- Mouse capture is unsupported by the dummy driver, so its test expects failure.

**1.8 Audio** (`SDL_audio.h`).
- `AudioDevice`: move-only owner of a logical device ID that holds audio. Statics enumerate physical devices and
  drivers. Members: pause, resume, gain, bind, format, channel map, postmix callback. SDL validates stale device
  IDs, so no observation is needed.
- `AudioStream`: move-only owner, observed because audio quit destroys streams. `openDevice` makes a stream that
  owns its device. Get and put callbacks are attached callables, cleared before the stream is destroyed so no call
  is in flight. `put`, `get`, `available`, `queued`, `flush`, `clear`, `putNoCopy`, and `AudioStream::Lock`.
- Statics: `loadWav` (path or `IOStream`), `mix`, `convertSamples`.
- Tests: the `dummy` driver for devices and callbacks, the `disk` driver for byte-exact output, and converter-only
  streams with no audio initialization.

**1.9 `Joystick`, `VirtualJoystick`, `Gamepad`.**
- `Joystick`: move-only owner of one SDL open reference, observed, holding the subsystem. It isn't copyable because
  reopening by ID fails once the device is unplugged. Statics enumerate and query by ID.
- `VirtualJoystick`: attach and detach as RAII, with callables freed in SDL's own cleanup callback.
  `Joystick::Lock` guards `SDL_LockJoysticks`.
- `Gamepad`: copyable, since SDL reliably reopens a gamepad that is already open. It uses the session check rather
  than observation, because a gamepad's properties belong to its joystick. `getJoystick` returns a borrowed
  `Joystick`. Mapping functions are statics that return `std::string`s and accept an `IOStream`.
- Tests use virtual joysticks of plain and gamepad type, which work on both runners.

**1.10 `Timer`** (`SDL_AddTimer`, `SDL_AddTimerNS`, `SDL_RemoveTimer`). A move-only registration. The callable goes
into a registry before the timer is added, because the callback runs on SDL's timer thread and can fire at once.
`SDL_RemoveTimer` only flags the timer, so the registry keeps the callable alive until a call in progress returns.

### Tier 2: Lesser-used features

| # | Item | Depends on | Size |
|---|---|---|:-:|
| 2.1 | Hints and log | 0.2 | S |
| 2.2 | Clipboard | 1.3 | S |
| 2.3 | File dialogs, `MessageDialog` | 1.3 | S |
| 2.4 | Paths | 0.2 | S |
| 2.5 | Touch and pen | 1.3 | S |
| 2.6 | `Haptic`, `HapticEffect` | 1.9 | M |
| 2.7 | `Sensor` | 1.2 | S |
| 2.8 | `Camera` | 1.3 | M |

- **2.1 Hints and log.** `Hints` statics, `HintCallback` (a registration; SDL fires it once on add), `ScopedHint`
  (sets and restores). `Log` statics and `LogOutput`, a guard that swaps the output function and restores the old
  one. SDL doesn't reset the output function at quit, so the guard is what keeps the callable valid. This item is
  cheap and useful to tests, so it may move ahead of 1.3.
- **2.2 Clipboard.** Static `Clipboard`: text and primary selection as `std::string`; `setData` with a provider
  callable freed in SDL's cleanup callback; `getData` as `SdlPtr`; MIME types as a vector. The dummy driver
  round-trips text through SDL's internal store.
- **2.3 Dialogs.** `FileDialog` statics for open, save and folder. A one-shot record owns the callable and a copy
  of the filters, which SDL requires to live until the callback. `MessageDialog` (named to avoid Windows'
  `MessageBox` macro) wraps both message-box functions. Tests cover failure paths only.
- **2.4 Paths.** `getBasePath`, `getPrefPath`, `getUserFolder` return `std::string`; `globDirectory` returns a
  vector. The rest of `SDL_filesystem.h` is `std::filesystem`'s job.
- **2.5 Touch and pen.** Static-only `Touch` and `Pen`.
- **2.6 Haptic.** `Haptic` is move-only with the session check. Opened from a `Joystick`, it takes its own SDL
  reference on that joystick, because SDL takes none and the backend borrows the joystick's device.
  `HapticEffect` is a move-only owner of an effect slot, tracked by its `Haptic`; SDL reuses slot numbers at once,
  so a bare ID could silently address a different effect. No headless device exists.
- **2.7 Sensor.** Move-only, observed, session check. Gamepad sensors are exercised in 1.9.
- **2.8 Camera.** `Camera` is a copyable Sdlx share with the session check; SDL frees cameras at quit without
  validating pointers. `Camera::Frame` is a guard that holds a camera share and exposes the frame as a borrowed
  `Surface`, with `copy()`. Observation is avoided on purpose (section 6, item 5).

### Tier 3: Niche features

| # | Item | Depends on | Size |
|---|---|---|:-:|
| 3.1 | `Process`, `Environment` | 1.2, 1.5 | M |
| 3.2 | `Storage` | 0.2 | S |
| 3.3 | `AsyncIO`, `AsyncIOQueue` | 0.2 | M |
| 3.4 | `Tray`, `TrayMenu`, `TrayEntry` | 1.3 | M |
| 3.5 | `HidApi`, `HidDevice` | 0.2 | S |
| 3.6 | `SharedObject` | — | S |
| 3.7 | Vulkan, Metal, EGL | 1.3 | M |
| 3.8 | Platform functions, app-callback adaptor | 1.1 | M |
| 3.9 | Locales, assertion handler, final audit | 0.3 | S |

- **3.1 Process.** `Environment` (move-only; the process environment is borrowed). `Process` (move-only; its input
  and output are borrowed, observed `IOStream`s; `read` returns `SdlPtr`). Destroying a `Process` doesn't kill the
  child, as in SDL. Tests spawn `cmake -E echo`, with the CMake path passed in as a compile definition.
- **3.2 Storage.** Move-only owner with `openTitle`, `openUser`, `openFile` and a `StorageInterface` adaptor.
- **3.3 Async I/O.** `AsyncIOQueue` is a copyable Sdlx share. `AsyncIO` is move-only and bound to one queue, because
  SDL's close is itself an asynchronous task reported on a queue; the destructor requests it there.
- **3.4 Tray.** `Tray` owns everything and uses the session check. `TrayMenu` and `TrayEntry` are handles checked
  against the tray's own registry, since SDL validates only the tray pointer. Creation may fail headless.
- **3.5 HID.** `HidApi` is a share over `SDL_hid_init`/`SDL_hid_exit`; each `HidDevice` holds one. Enumeration is
  copied into a vector.
- **3.6 `SharedObject`.** Move-only, with a typed `loadFunction<T>`.
- **3.7 Graphics interop.** `VulkanLibrary` (a share; video quit force-unloads the loader), `VulkanSurface`
  (destroyed before its window by a pre-destroy step), `MetalView` (Apple only), static `Egl`.
- **3.8 Platform and app entry.** `SDL_system.h` as `#ifdef`-guarded statics on `System`, plus an optional `App`
  base class for SDL's main callbacks. SDL calls `SDL_Quit` after the app's quit callback, so the session check
  matters there.
- **3.9 Wrap-up.** `getPreferredLocales` as a vector, an assertion-handler guard, then the final audit: the coverage
  script reports nothing missing and every exclusion has a reason.

## 4. Lifetime catalog

How each relationship is handled. "SDL safe" means SDL already validates or cleans up, so Sdlx adds nothing.

| Relationship | What SDL does | Mechanism | Item |
|---|---|---|:-:|
| Window → child windows | Destroys children with the parent | Observe | 1.3 |
| Window or renderer → textures | Frees all textures, whatever their counts | Observe (the renderer's flag) | 1.3 |
| Window → its renderer | Leaves the renderer allocated but unusable | Observe; destructor still frees | 1.3 |
| Window → window surface | Replaces it on resize; frees it with the window | Borrowed `Surface`, observed; never shared | 1.3 |
| Software renderer → its surface | Adds no reference | SDL share held by the `Renderer` | 1.3 |
| `Surface::Lock`, `Texture::Lock` → subject | Nothing | Guard holding an SDL share | 1.3 |
| Cursors, GL contexts → video | Frees cursors at quit; contexts can't be destroyed after | Subsystem hold + session check | 1.3 |
| Anything → `SDL_Quit` | Forces every subsystem down; sweeps all properties | Session check | 1.1 |
| GPU resources, fences, command buffers → device | Nothing; the device is only null-checked | Sdlx share | 1.4 |
| GPU renderer → device | Nothing | Sdlx share held by the `Renderer` | 1.3 |
| GPU device → claimed window | Leaks the swapchain if the window goes first | Pre-destroy step on the window | 1.4 |
| Command buffer → open pass, swapchain texture | Both invalid after submit | Guard tracked by the buffer | 1.4 |
| Renderer → GPU render state | Never clears it; destroying the state uses the renderer | Tracked; cleared and emptied by the renderer | 1.4 |
| Process → its I/O streams | Owns them | Borrowed `IOStream`, observed | 3.1 |
| Audio device → bound streams | Unbinds on close; a stream unbinds on destroy | SDL safe | 1.8 |
| Device-owning stream → device | Closes the device with the stream | `AudioStream` owns both | 1.8 |
| Audio quit → streams | Destroys them | Observe | 1.8 |
| Stale audio, timer, window, display, properties IDs | Looked up and rejected | SDL safe | — |
| Joystick open count | Counts opens; quit force-closes | One reference per owner; observe | 1.9 |
| Gamepad → its joystick | Owns one joystick reference | Borrowed `Joystick`, observed | 1.9 |
| Haptic → joystick it was opened from | Takes no reference | `Haptic` holds its own SDL reference | 2.6 |
| Haptic → effects | Frees them at close; reuses slot IDs | Owner tracked by its `Haptic` | 2.6 |
| Camera → acquired frames | Destroys them at close | Guard holding an Sdlx share | 2.8 |
| Tray → menus → entries | Destroys them with the tray | Handles checked by the tray's registry | 3.4 |
| Async I/O handle → queue | Close completes on a queue | Sdlx share of the queue | 3.3 |
| HID devices → `SDL_hid_init` | Counted init and exit | Sdlx share | 3.5 |
| Event watches, hint callbacks, clipboard data | Dropped or cleaned up at quit | SDL safe | 1.7, 2.1, 2.2 |
| Timer callback still running at remove | Remove only flags the timer | Registry keeps the callable | 1.10 |

## 5. Not wrapped

| SDL API | Functions | Reason |
|---|---:|---|
| `SDL_thread.h`, `SDL_mutex.h`, `SDL_atomic.h` | 58 | `std::thread`, `std::mutex`, `std::condition_variable`, `std::atomic`, `thread_local` |
| `SDL_time.h`; ticks, counters and delays in `SDL_timer.h` | 16 | `std::chrono`, `std::this_thread` |
| `SDL_stdinc.h` | 166 | libc replacements. The environment functions are the exception (3.1). |
| File operations in `SDL_filesystem.h` | 7 | `std::filesystem` |
| `SDL_error.h` | 5 | The error string is read with `SDL_GetError` directly. |
| `SDL_rect.h`, `SDL_blendmode.h`, `SDL_guid.h` | 13 | Functions on plain structs, which Sdlx uses as is |
| `SDL_cpuinfo.h`, `SDL_power.h`, `SDL_platform.h`, `SDL_misc.h`, `SDL_version.h` | 24 | Stateless queries with nothing to own |
| `SDL_bits.h`, `SDL_endian.h`, `SDL_intrin.h`, key and scancode headers | 0 | Macros, inline functions and enums |
| SDL_image, SDL_ttf, SDL_mixer | — | Separate libraries; out of scope |

Sdlx still calls excluded functions internally where it needs them (`SDL_free`, `SDL_SetError`, `SDL_Delay`).

## 6. Risks and open questions

1. **The kernel relies on SDL behavior the headers don't promise**: when cleanup callbacks run, and the order of
   `SDL_Quit`. The kernel tests (0.1) assert each behavior, and the appendix records where it was read. Re-check
   both whenever the SDL pin moves.
2. **Size of the retrofit.** Items 1.3 and 1.4 change every existing class and about 550 tests. Work class by class
   and keep the suite green at each commit.
3. **Surface after `SDL_Quit`.** `get()` returning `nullptr` while the destructor still frees is the proposed
   behavior. SDL's destroy path was read except for RLE surfaces; confirm before relying on it.
4. **GPU device after `SDL_Quit`.** The plan skips the destroy call (a leak) on every backend. On Vulkan a destroy
   would call through the unloaded loader; that part is inferred, not run.
5. **Probable SDL bug: a camera's properties ID isn't reset when the camera closes**, so the ID is dead after a
   reopen. The design avoids it. If it is reported upstream, a person has to write the report: SDL doesn't accept
   AI-written reports or patches.
6. **SDL code not read**: the io_uring and Windows IoRing async backends, hardware joystick ID allocation, the Unix
   tray backend, and the platform dialog backends ("the callback runs exactly once" is confirmed only for error
   paths).
7. **Per-object cost.** Each observed wrapper carries a shared pointer and a session number, and each call makes
   one atomic load. Measure in 1.3 before applying it to the rest.
8. **Versioning.** The API break lands with 1.3 and 1.4, which suggests a minor version bump then. Changing
   `VERSION` triggers a tag, so it remains a release decision.

## Appendix: SDL behavior this plan relies on

Read in the SDL 3.4.20 source unless marked inferred. Paths are under SDL's `src/`.

| Behavior | Where |
|---|---|
| `SDL_DestroyWindow` destroys child windows, half-destroys the window's renderer, then destroys the window's properties before the driver destroys the native window | `video/SDL_video.c:4518-4583` |
| Destroying a renderer frees all its textures and then its properties; via the window path the `SDL_Renderer` stays allocated until `SDL_DestroyRenderer` | `render/SDL_render.c:5639-5733` |
| A texture's properties are destroyed first when it is destroyed | `render/SDL_render.c:5549-5557` |
| Video quit destroys every renderer, then every window, but only when the subsystem count reaches its last holder | `SDL.c:653-663`, `render/SDL_render.c:158-162` |
| `SDL_Quit` forces all subsystems down, then trays, timers and async I/O, zeroes the subsystem counts, and last of all destroys every properties object, global first | `SDL.c:705-746`, `SDL_properties.c:111-135` |
| Property cleanup callbacks run on the destroying thread; creating properties from one during the final sweep never returns | `SDL_properties.c:57-66, 812-824`, `thread/SDL_thread.c:556-568` |
| The subsystem count is a non-atomic `Uint8` | `SDL.c:198-220` |
| GPU backends find their window data through the window's properties, so releasing a claim from a cleanup callback is too late | `gpu/d3d12/SDL_gpu_d3d12.c:7206-7251`, `gpu/vulkan/SDL_gpu_vulkan.c:9992-10046` |
| `SDL_DestroyGPUDevice` frees nothing the application didn't release, and device arguments are only null-checked | `gpu/SDL_gpu.c:25-29`, `gpu/d3d12/SDL_gpu_d3d12.c:1627-1786` |
| Video quit unloads the Vulkan loader that Vulkan's device destroy calls through | `video/SDL_video.c:4702-4705`, `gpu/vulkan/SDL_gpu_vulkan.c:5074-5081` |
| `SDL_OpenJoystick` fails for an unplugged device before it checks the open list; quit force-closes all joysticks | `joystick/SDL_joystick.c:1343-1357, 2261-2264` |
| `SDL_OpenGamepad` checks the open list first; a gamepad's properties are its joystick's | `joystick/SDL_gamepad.c:3334-3343, 3966-3975` |
| Audio quit destroys streams, then all devices; stale device IDs fail lookup | `audio/SDL_audio.c:1127-1164, 412-461` |
| A haptic opened from a joystick takes no reference on it; effect IDs are reused slot numbers | `haptic/SDL_haptic.c:549-574`, `haptic/windows/SDL_dinputhaptic.c:486-487` |
| Closing a camera destroys its frame surfaces and leaves a stale properties ID | `camera/SDL_camera.c:252-277, 1380-1397` |
| `SDL_RemoveTimer` only flags the timer; its callback may still be running | `timer/SDL_timer.c:162-169, 397-399` |
| Surfaces point into a format cache that `SDL_Quit` frees | `video/SDL_surface.c:153`, `video/SDL_pixels.c:815-822` |
| The dummy audio and camera drivers, virtual joysticks, and dummy-video clipboard and text input work headless | `audio/dummy/`, `camera/dummy/`, `joystick/virtual/`, `video/SDL_clipboard.c:125-160` |
