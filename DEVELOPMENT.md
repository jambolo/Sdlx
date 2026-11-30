# Developing Sdlx

## Architecture

Sdlx is a small C++17 library in the `Sdlx` namespace, built on SDL3 and SDL3_image. It provides RAII ownership of
SDL resources and abstractions over SDL's C API.

- **Surface** (`Surface.h`): a reference-counted owner of an `SDL_Surface`, with member functions that wrap SDL's
  surface functions. Copies share the surface. `Surface::borrow` makes a handle that never touches the count and
  reads as empty once SDL frees the surface; use it for a surface SDL keeps, such as a window's. `Surface::Lock` is
  an RAII lock on its pixels that holds a copy of its `Surface`.
- **Cursor** (`Cursor.h`): a move-only owner of an `SDL_Cursor`, with static functions for the current cursor. A
  `Cursor` holds the video subsystem, so only `SDL_Quit` can free its cursor, after which it reads as empty.
  `Cursor::borrow` makes a handle for a cursor that something else owns, such as the default cursor.
- **GLContext** (`GLContext.h`): a move-only owner of an OpenGL context (`SDL_GLContext`, a pointer to
  `SDL_GLContextState`), with static functions for SDL's OpenGL attributes, swap interval, buffer swaps and library.
  A `GLContext` holds the video subsystem and reads as empty after `SDL_Quit`, after which SDL can't destroy it.
  `GLContext::borrow` makes a handle for a context that something else owns, such as the current one.
- **Event** (`Event.h`): an `SDL_Event` held by value. It owns nothing, so copies are independent, but the strings in
  some events belong to SDL and are freed the next time it pumps events. Static functions wrap the event queue.
- **GPUDevice** (`GPUDevice.h`): a copyable owner of an `SDL_GPUDevice`, with its device-level functions (drivers,
  windows and swapchains, command buffers, fences, format support). Copies share the device, and the last one
  destroys it. A `GPUDevice` holds the video subsystem and reads as empty after `SDL_Quit`, when it leaks the device
  rather than destroy it. `GPUDevice::borrow` makes a handle that observes a device without owning it, such as the
  one a GPU `Renderer` makes for itself. `createTexture`, `createBuffer`, `createTransferBuffer`, `createSampler`,
  `createShader`, `createGraphicsPipeline` and `createComputePipeline` return the matching wrappers. A window claimed
  with `claimWindow` keeps a copy of its device until the claim is released or the window is destroyed.
- **GPUTexture**, **GPUBuffer**, **GPUTransferBuffer**, **GPUSampler**, **GPUShader**, **GPUGraphicsPipeline** and
  **GPUComputePipeline** (each in its own header): move-only owners of a GPU resource, created from a `GPUDevice`
  that they keep a copy of, so the device lives as long as they do. Each keeps a copy of its description, since SDL
  can't report it; the shader's and pipelines' copies have their pointers cleared. `GPUTransferBuffer::Map` is an
  RAII mapping of a transfer buffer's memory, tracked by the transfer buffer, which unmaps it before it lets go of
  the transfer buffer.
- **GPURenderPass**, **GPUCopyPass** and **GPUComputePass** (each in its own header): RAII passes. The constructor
  begins the pass on a `GPUCommandBuffer` and the destructor (or `end`) ends it; it frees nothing, since the pass
  belongs to the command buffer. They are move-only. The command buffer tracks its open pass and ends it when another
  pass begins or the buffer is finished, after which the pass object reads as empty. `GPURenderPass` wraps the
  functions that set state, bind resources and draw within the pass, `GPUCopyPass` the uploads, copies and
  downloads, and `GPUComputePass` the bindings and dispatches. Their binding, upload and download functions also
  take wrappers.
- **GPUCommandBuffer** (`GPUCommandBuffer.h`): a move-only owner of an acquired `SDL_GPUCommandBuffer`, which must be
  submitted or cancelled exactly once (`GPUDevice::acquireCommandBuffer` returns one). If still pending when
  destroyed, it is cancelled, or submitted if it acquired a swapchain texture, which SDL doesn't allow cancelling. It
  begins the three kinds of pass, tracks the one that is open, and wraps the commands recorded outside them. Its
  swapchain textures are borrowed `GPUTexture`s that read as empty once the buffer is finished. It keeps a copy of
  its `GPUDevice`, because SDL can't report a command buffer's device, and `submitAndAcquireFence` needs it for the
  fence.
- **GPUFence** (`GPUFence.h`): a move-only owner of an `SDL_GPUFence`, with a copy of the `GPUDevice` it needs to
  release the fence. `query` and `wait` tell when the command buffer's work has finished.
- **GPURenderState** (`GPURenderState.h`): a move-only owner of an `SDL_GPURenderState`, a custom fragment shader
  for a GPU renderer (an `SDL_Renderer` using the "gpu" driver; `Renderer` has a constructor for one, and
  `createGPURenderState` and `setGPURenderState`). It is created from a `Renderer`, which tracks its states: a state
  destroyed while current is cleared from the renderer first, and the renderer destroys its remaining states before
  Sdlx destroys the renderer.
- **Palette** (`Palette.h`): a reference-counted owner of an `SDL_Palette`, like `Surface`: copies share the
  palette. Surfaces and textures add their own reference to a palette they are given.
- **Renderer** (`Renderer.h`): a move-only owner of an `SDL_Renderer`, with member functions that wrap SDL's 2D
  rendering functions and create `Texture`s. An `SDL_Renderer` has no reference count, so a `Renderer` can't be
  copied. A `Renderer` observes its renderer and reads as empty once its window is destroyed, after which it still
  frees what SDL left allocated. A renderer for a window holds video; a software renderer holds its `Surface`, and a
  GPU renderer the `GPUDevice` it was given. `Renderer::borrow` makes a handle that observes a renderer without
  owning it.
- **Texture** (`Texture.h`): a reference-counted owner of an `SDL_Texture`, like `Surface`: copies share the texture.
  A `Texture` is created from a `Renderer` and reads as empty once the renderer, or the renderer's window, is
  destroyed. `Texture::Lock` is an RAII lock on a streaming texture's pixels that holds a share of the texture.
- **Window** (`Window.h`): a move-only owner of an `SDL_Window`, with member functions that wrap SDL's window
  functions. An `SDL_Window` has no reference count, so a `Window` can't be copied. A `Window` holds video and
  observes its window, so it reads as empty once SDL destroys the window (with its parent, or at `SDL_Quit`), and it
  runs the pre-destroy steps of the window and its descendants before it destroys the window. `Window::borrow` makes
  a handle that observes a window without owning it.
- **Session** (`Session.h`): a scope over SDL's initialization, neither copyable nor movable. The constructor calls
  `SDL_Init`; the destructor runs every pending pre-destroy step, then `SDL_Quit`, after which every `Subsystem` and
  kernel object of that session reads as empty. Static functions wrap the app metadata, `SDL_IsMainThread` and
  `SDL_RunOnMainThread`.
- **Subsystem** (`Subsystem.h`): a copyable share of the lifetime kernel's hold on SDL subsystems. A subsystem quits
  when the last hold on it goes, so an application keeps a `Session` or a `Subsystem` at application scope, which
  keeps video, for example, from quitting with its last window.
- **Properties** (`Properties.h`): a move-only owner of an SDL property set (`SDL_PropertiesID`), with typed getters
  and setters, pointer properties with a cleanup function, and `Properties::Lock`, an RAII lock on the set.
  `Properties::borrow` and `Properties::global` return handles that never destroy their set; every `getProperties()`
  returns one, because a set that belongs to an SDL object, or SDL's global set, must not be destroyed by the
  application.
- **IOStream** (`IOStream.h`): a move-only owner of an `SDL_IOStream` (a file, caller memory, an owned buffer, a
  dynamic memory stream, or an `IOStreamInterface`, an abstract base class that SDL deletes when it closes the
  stream), with reads, writes, seeks, the typed little- and big-endian reads and writes, and whole-file loads and
  saves. A function that takes an `IOStream &&` closes the stream after it, even if it fails.
- **Display** (`Display.h`): an `SDL_DisplayID` held by value, with static functions that list the displays and find
  the one at a point or rectangle, and member functions for a display's name, bounds, orientation, content scale,
  properties and display modes, which it returns as copies. SDL rejects the ID of a display that is gone, so a
  `Display` needs no observation. `Window::getDisplay` returns one.
- **Video** (`Video.h`): static functions for the video drivers, the system theme and the screen saver.
- **PixelFormat** (`PixelFormat.h`): an `SDL_PixelFormat` held by value, with its name, masks and details and the
  mapping between pixel values and colors.
- **Keyboard** (`Keyboard.h`) and **Mouse** (`Mouse.h`): static functions for the input devices, the focus window
  (a borrowed `Window`), the key and button state, the modifiers, key and scancode names, warping, capture and the
  relative motion transform. They return device lists and names as copies.
- **Window::TextInput** (`Window.h`): a guard that starts text input on a window and stops it when the last guard on
  that window ends. It observes the window, so it does nothing once the window is gone.
- **EventWatch** (`EventWatch.h`) and **EventFilter** (`EventFilter.h`): registrations that own a `std::function`.
  An `EventWatch` sees every event added to the queue; an `EventFilter` decides which events are queued, and
  restores the filter it replaced when it ends.
- **AudioDevice** (`AudioDevice.h`): a move-only owner of a logical `SDL_AudioDeviceID`, which holds the audio
  subsystem, pauses, resumes, sets the gain, binds streams, has an owner-only postmix callback, and has static
  functions that list drivers and devices. Tests use the `dummy` or `disk` audio driver (`SDL_HINT_AUDIO_DRIVER`).
- **AudioStream** (`AudioStream.h`): a move-only owner of an `SDL_AudioStream`, which converts audio between
  formats and queues it, can own an `AudioDevice`'s logical device (`openDevice`), reads as empty once audio quit
  destroys it, with get and put callbacks that own a `std::function`, no-copy puts with a completion
  callable, a scoped lock (`AudioStream::Lock`), and static functions that load WAV data and mix and convert samples.
- **Joystick** (`Joystick.h`): a move-only owner of an `SDL_Joystick`, which holds the joystick subsystem, reads as
  empty once SDL closes it at joystick quit, makes its own argument checks with SDL's messages, and has borrowed
  handles that hold nothing, static functions that enumerate and query by ID, and a scoped lock (`Joystick::Lock`).
- **VirtualJoystick** (`VirtualJoystick.h`): a virtual joystick that attaches in its constructor and detaches in its
  destructor, opens its own device, and owns its `std::function` callbacks, which SDL frees through its Cleanup
  callback; only callbacks with a callable are given to SDL.
- **Gamepad** (`Gamepad.h`): a copyable owner of an `SDL_Gamepad` (each copy holds its own SDL reference), which holds
  the gamepad subsystem, reads as empty once `SDL_Quit` runs, makes its own argument checks with SDL's messages, and
  has borrowed handles that hold nothing, `getJoystick` returning a borrowed `Joystick`, and static functions that
  enumerate, query by ID and manage mappings.
- **Timer** (`Timer.h`): a move-only registration of a millisecond or nanosecond callback timer that owns its
  `std::function`, registers it before the add call, never waits when it ends, and reads as empty after `SDL_Quit`.
- **Lifetime kernel** (`src/Lifetime.h`, not installed): internal building blocks in `Sdlx::detail` for wrapper lifetimes: a session
  number that changes when `SDL_Quit` runs, an object state block per SDL object (reached through a property of the
  object, so it learns when SDL destroys the object), a shared hold on SDL subsystems and a copyable shared owner
  (`Shared<T>`). They are not for application use.
- **Memory and callback helpers** (`Memory.h`; internal `src/Take.h` and `src/Callbacks.h`): `SdlPtr<T>`, a
  `std::unique_ptr` that frees with `SDL_free`, and internal `Sdlx::detail` helpers for wrappers: functions that copy SDL-allocated strings and arrays into `std::string`
  and `std::vector` and free the original, and records that keep a C++ callable behind an SDL C callback
  (`CallbackRegistration`, which lives until unregistered, and `OneShotCallback`, which deletes itself when SDL calls
  it).
- **Helpers** (`Sdlx.h`): image loading through SDL3_image, which returns a `Surface`, and a simple event loop.
- **Sprites** (`Sprite.h`): sprites drawn from a sheet `Surface`, which a sprite keeps alive, and time-based sprite
  animation over an animation group that sprites share through a `std::shared_ptr`.

The API reference, generated by Doxygen, describes what each class and function does.

### Dependencies

SDL3 and SDL3_image are linked through CMake targets. If the targets `SDL3::SDL3` or `SDL3_image::SDL3_image`
already exist, because a parent project added the library itself, Sdlx uses them. Otherwise they are fetched with
`FetchContent`, but only when they are not already installed (`FIND_PACKAGE_ARGS`). An installed SDL3 must be version
3.4 or later, because Sdlx calls functions that SDL added in 3.4, and the package config (`cmake/SdlxConfig.cmake.in`)
asks for the same version. `SDL3::SDL3` is a public dependency, because the public headers include `<SDL3/SDL.h>`.
`SDL3_image::SDL3_image` is private. Notes on the fetch:

- SDL3_image is fetched without its git submodules, with `SDLIMAGE_VENDORED` off and the AVIF, JXL, TIFF and WebP
  formats disabled. Cloning the submodules fails on Windows when the build path is long. PNG, JPEG and the other
  built-in formats still work.
- The option `Sdlx_INSTALL` controls whether Sdlx generates install and export rules. It is on by default only when
  Sdlx is the top-level project. When it is on, `SDL_INSTALL` and `SDLIMAGE_INSTALL` are forced on, so a fetched
  SDL can be part of Sdlx's export set, and installing Sdlx also installs a fetched SDL3 and SDL3_image. If a
  parent project provides the SDL targets and turns `Sdlx_INSTALL` on, its SDL must have install rules too.
- On Linux, SDL3's own configure step fails unless the X11 or Wayland development packages are installed. For a
  build that needs no windows, such as the tests, pass
  `-DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF`. The `*-linux` presets do this.
- With CMake 3.25 or later, the fetched dependencies are added as `SYSTEM`, so Sdlx's warning flags don't report
  problems in their headers. With CMake 3.28 or later, GoogleTest is also `EXCLUDE_FROM_ALL`, so only the parts the
  tests use are built, and its install rules are turned off (`INSTALL_GTEST`). SDL3 and SDL3_image are not excluded,
  because Sdlx's install rules may install them.

## Wrapper design

These rules apply to every wrapper. Their principle is to mirror SDL's ownership tree instead of fighting it.

### Handle forms

Each kind of SDL object becomes one form of handle:

| Form | SDL shape | Copyable | Destroys the SDL object |
|---|---|---|---|
| Owner | handle or ID with create and destroy, or open and close | no (move-only) | yes |
| Owner sharing SDL's count | handle that SDL reference-counts | yes; a copy adds a reference | when SDL's count is 0 |
| Owner sharing an Sdlx count | uncounted handle that a dependent must keep alive | yes | when the last copy goes |
| Borrowed handle (`X::borrow(raw)`) | object that SDL or another owner owns | as its class | never |
| ID value | ID that names something SDL owns | yes | not applicable |
| Guard | paired calls: lock and unlock, begin and end, map and unmap | no; made from an lvalue | no; ends the pairing |
| Registration | callback registered with add and remove | no (move-only) | no; it unregisters the callback |
| Static members | functions on subsystem-wide state | not applicable | not applicable |

Functions on subsystem-wide state are static members of the most closely related class. Plain SDL structs
(`SDL_Rect`, `SDL_Color`, `SDL_AudioSpec`, create-info structs) are used as they are. Stateless queries with nothing
to own are not wrapped, and neither is anything the C++ standard library covers (threads, mutexes, atomics, time).

### Standard members

Every owner has an `explicit` constructor that adopts a raw handle, `get()`, `release()`, `reset()`, `swap()` and
`explicit operator bool`, and no implicit conversion to the raw handle. In addition:

- `static X borrow(raw)` returns a non-owning `X` for an object that SDL or someone else owns, and `owns()` tells an
  owning handle from a borrowed one. A getter that would return a raw pointer to a wrapped object returns a borrowed
  handle instead.
- `static X share(raw)`, on a class that shares SDL's count, adds a reference.
- A constructor takes its parent's wrapper (`X(Parent const &, ...)`), never the parent's raw pointer. Only the
  adopting constructor, `borrow` and `share` take a raw handle, and it is the handle of the object itself.
- No wrapper stores a raw pointer to another wrapped object. It holds that object's wrapper or a share of it.
- Member functions are named for the SDL function without `SDL_` and the entity noun, in camelCase
  (`SDL_SetWindowTitle` becomes `Window::setTitle`).

### Lifetime mechanisms

Where SDL destroys dependents along with a parent, the parent is destroyed when its owner says so, and every dependent
wrapper reads as empty from then on: `get()` returns `nullptr`, `operator bool` is false and the destructor does
nothing. Where a dependent only needs its parent to exist, and nobody can see when the parent is destroyed, the
dependent keeps the parent alive. Where SDL counts references itself, copies and dependents use that count.

Each mechanism is used only where a relationship between objects calls for it:

- **SDL share** (SDL counts references): a copy adds a reference, and a dependent that needs the object holds a copy.
- **Sdlx share** (a dependent needs its parent alive, SDL has no count, and the delay is invisible): the parent is a
  copyable handle over a `Shared<T>`, which destroys the object when the last copy goes.
- **Observe** (SDL can destroy the object along with something else): the object's `ObjectState` hangs from a property
  of the object's own properties. SDL's cleanup of that property clears `alive()` whatever path destroys the object,
  and a wrapper that sees it cleared is empty.
- **Session check** (`SDL_Quit` destroys or invalidates the object): the wrapper records `currentSession()` when it
  takes the object. Once `isCurrentSession` returns false for that number, the wrapper is empty and makes no destroy
  call, unless SDL left the object allocated and its destroy function is safe after `SDL_Quit`: a `Surface` still
  frees its surface.
- **Subsystem hold** (the object needs a subsystem to stay up): the wrapper keeps a `SubsystemHold`, so only
  `SDL_Quit` can take the subsystem down.
- **Guard** (paired calls): a scoped object made only from an lvalue. It holds a share of a counted subject, or is
  tracked by a move-only subject that ends it first if the subject finishes.
- **Attached state** (an SDL object needs a C++ callable or bookkeeping for as long as it exists): it is stored in the
  object's `ObjectState` (`attach`, `attached`, `detach`), not in the wrapper, so moving or releasing the wrapper
  doesn't strand it.
- **Pre-destroy step** (something must be undone while the object is still intact): it is added with
  `ObjectState::addPreDestroyStep`, and the wrapper calls `runPreDestroySteps` before SDL's destroy function. It runs
  only when destruction goes through Sdlx.

### Lifetime kernel

The mechanisms are built from the lifetime kernel, `src/Lifetime.h`. It is in namespace `Sdlx::detail`, is not
installed and is not for application use. See [Internal headers](#internal-headers) for how a public header refers to
its types.

- `currentSession()` returns the number of the current SDL session, or 0 on failure. It installs a pointer property,
  `SESSION_PROPERTY`, on SDL's global properties, whose cleanup changes the number exactly when `SDL_Quit` runs.
  `isCurrentSession(session)` compares a recorded number with the current one and makes no SDL call.
- `getObjectState(props)` returns the one `ObjectState` of an SDL object, creating it on first use under the pointer
  property `STATE_PROPERTY` of the object's properties, or `nullptr` on failure. An `ObjectState` reports `alive()`
  and `session()`, holds attached values (`attach`, `attached`, `detach`) and holds pre-destroy steps
  (`addPreDestroyStep`, `removePreDestroyStep`, `runPreDestroySteps`, which runs them newest first, and only if the
  object is alive).
- `SubsystemHold(flags)` takes a share of Sdlx's single `SDL_InitSubSystem` call for each subsystem flag. Copies share
  it. The subsystem quits when the last hold on it goes, and a hold made before `SDL_Quit` quits nothing.
- `Shared<T>(object, destroy)` owns an object that has no SDL reference count. Copies share it, and the last copy
  destroys it unless the session changed. `release()` disowns the object for every copy.
- `runDeferredReleases()` frees the state blocks that property cleanups handed over. `currentSession` and
  `getObjectState` call it.
- `runPendingPreDestroySteps()` runs the pre-destroy steps still pending on every live object of the current
  session, the most recently registered object first, and discards those of dead objects. `Session` calls it before
  `SDL_Quit`, so the steps run while SDL is intact.

### Kernel rules

The kernel follows these rules, and so does every wrapper that uses it. Each comes from SDL's source;
`test/LifetimeTest.cpp` asserts the SDL behavior they rely on, so run it whenever the SDL version changes.

1. One state block per SDL object, reached through one pointer property with a cleanup callback. Get-or-create runs
   inside `SDL_LockProperties`, because a second set of the property would fire the first one's cleanup.
2. If the property can't be installed, creation fails like any other failure and leaves an empty wrapper.
3. A cleanup callback does atomic writes and plain C++ only. It makes no SDL call: during the final sweep of
   `SDL_Quit`, anything that creates a properties object (`SDL_Log` and `SDL_SetHint` included) never returns. It
   never writes to the properties being destroyed, and never drops the last share of another object.
4. Observation is installed only where something other than the owner can destroy the object. The sole owner of an
   object that SDL never destroys needs none.
5. Sdlx makes exactly one `SDL_InitSubSystem` call per subsystem flag and shares it, because SDL's own count is a
   non-atomic `Uint8` that wraps at 255. The matching quit call is skipped if the session changed, or it would take
   down a later session.
6. A software renderer takes no video hold, so it keeps working with video uninitialized.
7. Kernel statics are never destroyed, so wrappers with static storage duration can still use them at exit.
8. Every member function reaches SDL through `get()`. An SDL call that crashes on `nullptr` gets a guard.

Some rules can't be enforced, so they are documented with `@warning` where they apply, and nothing else is:

- raw pointers taken through `get()` or `release()`, and pixel pointers kept after a lock ends;
- memory SDL keeps by pointer, such as a surface over caller pixels or a memory I/O stream (each such function has
  an owning alternative);
- use from several threads: "check alive, then use" is not atomic, and SDL's threading rules still apply;
- destruction that bypasses Sdlx (a raw `SDL_DestroyWindow` or `SDL_Quit`), which skips pre-destroy steps;
- an unbalanced `SDL_QuitSubSystem` in application code, which can take a subsystem down without a session change.

### Errors, callbacks and returned memory

- Errors: no exceptions. A failed constructor leaves an empty object, functions return SDL's `bool` or sentinel, and
  the caller reads `SDL_GetError`.
- Callbacks: a `std::function` behind a `noexcept` trampoline. A callable that throws terminates the program, since
  an exception can't cross SDL's C frames. The Doxygen comment names the thread each callback runs on. A callable is
  never deleted while SDL may still call it.
- Returned memory never reaches the caller as a raw pointer to free: strings come back as `std::string`, short lists
  as `std::vector` and large buffers as `SdlPtr<T>`.

The helpers for these are in the public `include/Sdlx/Memory.h` and the internal `src/Take.h` and `src/Callbacks.h`:

- `SdlPtr<T>` (namespace `Sdlx`, `Memory.h`) is a `std::unique_ptr` whose deleter, `SdlDeleter`, calls `SDL_free`.
- `takeString`, `takeArray` and `takeStrings` (namespace `Sdlx::detail`, `Take.h`) copy SDL-allocated memory into a
  `std::string` or `std::vector` and always free the original. They accept only non-const pointers, since SDL returns
  memory it keeps as const. `takeArray` takes its count by reference, so `takeArray(SDL_GetDisplays(&count), count)`
  reads the count after SDL writes it, whatever the order the arguments are evaluated in.
- `CallbackRegistration<R(Args...)>` (namespace `Sdlx::detail`, `Callbacks.h`) is for a callback registered with add
  and remove.
  Pass SDL its static `trampoline` and its `userdata()`, which is a registry key, not a pointer. `unregister()`
  removes the key without waiting: a call in progress keeps the callable alive, and a call that finds no key returns
  `R{}`. `registerCallback`, `findCallback` and `unregisterCallback` are the registry underneath, for a trampoline
  of another shape.
- `OneShotCallback<R(Args...)>` (namespace `Sdlx::detail`, `Callbacks.h`) is for a callback SDL calls once. Pass SDL its
  `trampoline` and `userdata()`, then `release()` it if SDL accepted it; the trampoline deletes it after the call. If
  SDL refused, let it go and it is deleted uncalled.

## File structure

```
include/Sdlx/        Public headers (include as <Sdlx/Sdlx.h>)
src/                 Implementation files and internal headers (not installed)
test/                GoogleTest tests; each .cpp becomes its own executable
cmake/               Package config template (SdlxConfig.cmake.in)
Doxyfile.in          Doxygen configuration, filled in by CMake
.clang-format        Formatting style (Microsoft)
.clang-tidy          Lint checks
.github/workflows/   CI and CD
tools/               Verification scripts: build-and-test, Linux check in WSL, SDL coverage
docs/sdl-exclusions.txt  SDL functions Sdlx does not wrap, or defers
```

The source files include the headers by bare name (`#include "Sdlx.h"`). This works through the library's private
include path, `include/Sdlx`, and, for the internal headers, because they sit next to the sources.

### Internal headers

The internal headers are in `src/` and in the `PRIVATE_HEADERS` list of `CMakeLists.txt`: `Lifetime.h` (the lifetime
kernel), `Callbacks.h` and `Take.h` (the memory and callback helpers), and `GPUCommandBufferState.h` and
`GPURenderStateRegistry.h` (bookkeeping shared between GPU wrappers). They are not installed, and no public header
includes them. The tests that check internals include them by bare name too, since `test/CMakeLists.txt` puts `src/`
on their include path.

A public header refers to an internal type only through a forward declaration in a `namespace detail { ... }` block,
and stores it behind a pointer whose type needs no definition:

- an object state block as `std::shared_ptr<detail::ObjectState>`;
- a `SubsystemHold` as `std::shared_ptr<detail::SubsystemHoldState>`;
- a `Shared<T>` as `std::shared_ptr<detail::SharedBlock<T>>`;
- a `CallbackRegistration` as `std::shared_ptr<void>`, a token whose `get()` is the registry key and whose last copy
  unregisters it.

An rvalue `SubsystemHold`, `Shared<T>` or `CallbackRegistration` converts to the stored pointer, so a source file
builds one as usual and then assigns it to the member. The stored pointer's `operator bool` does not notice a session
change, so a source file tests a stored hold with `detail::heldFlags` and reads a stored share with
`detail::sharedGet`. A member function that needs an internal type's definition, such as a `get()` that calls
`ObjectState::alive` or `isCurrentSession`, is defined in the source file rather than inline in the header.

## Building

```sh
cmake -S . -B build
cmake --build build --config Release
```

CMake 3.24 or later is required. `cmake_minimum_required` gives a range (`3.24...4.5`), so a newer CMake uses its
newer policies, such as fetching dependencies without a sub-build (CMP0168, 3.30). Features that need more than 3.24
are guarded with `CMAKE_VERSION` checks. The first configure downloads SDL3 and SDL3_image if they aren't installed. On
Windows, keep the build directory path short, since a long path can break the SDL3_image clone. On Linux, see the
note about X11 and Wayland under [Dependencies](#dependencies).

The option `Sdlx_WARNINGS_AS_ERRORS` (off by default) treats compiler warnings in the library and the tests as errors.
It sets the `COMPILE_WARNING_AS_ERROR` property on those targets only, rather than using
`CMAKE_COMPILE_WARNING_AS_ERROR`, which would also apply to the dependencies built from source.

### Presets

`CMakePresets.json` (CMake 3.25 or later) holds the configurations CI uses, so the workflows don't repeat their
arguments. Each preset builds in `build/<preset>`. Run a whole configuration with a workflow preset:

```sh
cmake --workflow --preset ci          # Windows or macOS: configure, build, verify the headers, test
cmake --workflow --preset ci-linux    # the same, with SDL3 built without X11 or Wayland
cmake --workflow --preset coverage-linux
cmake --workflow --preset docs-linux  # HTML in build/docs-linux/doxygen/html
```

The `ci` presets turn on the tests, `Sdlx_WARNINGS_AS_ERRORS`, `CMAKE_EXPORT_COMPILE_COMMANDS` and
`CMAKE_VERIFY_INTERFACE_HEADER_SETS`. The last creates the target `Sdlx_verify_interface_header_sets`, which compiles
each public header on its own, so a header that depends on another being included first fails to build.
`FetchContent_MakeAvailable` turns verification off while it adds a dependency, so only Sdlx's headers are checked.
Put personal presets in `CMakeUserPresets.json`, which is ignored by git.

The library is static unless you pass `-DBUILD_SHARED_LIBS=ON`. The API has no export annotations, so on Windows the
DLL exports every symbol (`WINDOWS_EXPORT_ALL_SYMBOLS`). Debug builds use the postfix `d`.

The public headers are listed in `PUBLIC_HEADERS` in `CMakeLists.txt`. That list is the target's header file set,
which is what `cmake --install` copies, so a new public header must be added to it.

## Testing

Tests use GoogleTest, which CMake fetches. They are off unless you enable them, and can be enabled only when Sdlx
is the top-level project:

```sh
cmake -S . -B build -DSdlx_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Every `*.cpp` file in `test/` is built as its own executable named `Sdlx_<filename>`, and its tests are discovered
automatically. The tests run headless, using in-memory surfaces and the SDL event queue, so keep real windows out of
them. The texture and renderer tests (`TextureTest.cpp`, `RendererTest.cpp`) use a software renderer that draws to
an in-memory surface. The tests that need a window or the mouse (`WindowTest.cpp`, `CursorTest.cpp`, and the window
tests in `RendererTest.cpp`) use SDL's `dummy` video driver, which creates windows without a display. It accepts a
parent at creation (`SDL_PROP_WINDOW_CREATE_PARENT_POINTER`; the child is destroyed with its parent), but
`SDL_SetWindowParent` fails on it, and it doesn't support icons, popups or system cursors, so those can't be tested
this way. The GPU tests (`GPU*Test.cpp`) also initialize the dummy video driver, because SDL
needs video for any GPU device, and they are skipped on a machine with no usable GPU driver, which may include CI
runners. The shader and pipeline tests embed small shaders as DXBC (compiled with the Windows SDK's `fxc`; the HLSL
and commands are in the files) and as MSL source, so their tests that create shaders also skip on a device that
accepts neither, such as a Vulkan device. `GPUGraphicsPipelineTest.cpp` draws a full-screen triangle into a texture
and checks the pixels, and `GPUComputePipelineTest.cpp` fills a storage buffer and checks its contents. The
full-screen, red and fill shaders are shared through `test/GPUTestShaders.h`, which the pass tests also use.
`GPURenderStateTest.cpp` draws with an offscreen GPU renderer and a custom shader, which must link with the
renderer's own DXIL shaders, so it carries its own shader as DXIL (compiled with the Windows SDK's `dxc`) and skips on
other devices.

`LifetimeTest.cpp` asserts the SDL behavior that the lifetime kernel (`Lifetime.h`) relies on, so run it after
moving the SDL pin.

`GLContextTest.cpp` makes its OpenGL contexts with SDL's `offscreen` video driver, through EGL. Where no EGL library is
installed (as on Windows, usually), those tests are skipped. To run them anyway, override the driver with the
environment variable, which takes precedence over the tests' hint; this creates hidden real windows:

```sh
SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GLContextTest.exe
```

The GPU tests run on Direct3D 12 on Windows. In WSL no GPU driver works with the dummy video driver, so they skip
there, but the same variable selects the `offscreen` driver, with which they run on Vulkan. The dummy driver can't
give a GPU device a swapchain, so the tests in `GPUDeviceTest.cpp` that claim a window skip unless a real driver is
set:

```sh
SDL_VIDEO_DRIVER=windows build/test/Release/Sdlx_GPUDeviceTest.exe
SDL_VIDEO_DRIVER=offscreen build/test/Sdlx_GPUDeviceTest    # in WSL
```

Run a single test, by name or by GoogleTest filter:

```sh
ctest --test-dir build -C Release -R Suite.TestName
build/test/Release/Sdlx_<filename> --gtest_filter=Suite.TestName    # multi-config generators
build/test/Sdlx_<filename> --gtest_filter=Suite.TestName            # single-config generators
```

## Tools

The scripts in `tools/` verify a checkout locally. Each works when invoked by path from any directory; it locates the
checkout from its own path.

### build-and-test.sh

`bash tools/build-and-test.sh [<build-dir>]` is the local equivalent of CI's build-and-test job. It uses preset `ci` on
Windows (Git Bash) and `ci-linux` on Linux; any other OS exits 1. The default build directory is `build/` in the
checkout, and a relative directory is relative to the current directory.

The script configures only when the tree is not already configured with the CI settings (warnings as errors, tests,
header verification), so the first run reconfigures an existing plain `build/` (its generator is kept). Then it builds
Release in parallel, builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), and runs
`ctest` serially with `--output-on-failure --no-tests=error`. It exits 0 only if all of that passes, and stops at the
first failure with that failure's exit status.

```sh
bash tools/build-and-test.sh
bash tools/build-and-test.sh ~/sb/<name>
SDLX_DEPS_DIR= bash tools/build-and-test.sh
```

The dependency sources used when configuring depend on the environment variable `SDLX_DEPS_DIR`:

- Non-empty: the script uses `$SDLX_DEPS_DIR/{sdl3-src,sdl3_image-src,googletest-src}` and exits 1 naming any missing
  one.
- Set but empty: normal FetchContent, which may download.
- Unset: the script reuses the primary checkout's `build/_deps/*-src`, except when building the primary `build/`
  itself. The primary checkout is found with `git rev-parse --git-common-dir`.

In a git worktree the primary checkout's sources are required (exit 1 if missing), so a worktree build never downloads
or clones. On Windows give a worktree a short build directory outside it, such as `~/sb/<name>` above, since long paths
break the SDL3_image clone.

### check-linux.sh

`bash tools/check-linux.sh`, run from Git Bash on Windows, builds and tests this checkout headless in WSL by running its
`tools/build-and-test.sh` under Linux (preset `ci-linux`). The distro is `Ubuntu`; override it with the environment
variable `SDLX_WSL_DISTRO`.

The prerequisites are `wsl.exe`, the distro, and CMake 3.25 or later in the distro. A missing one prints one line,
`check-linux: missing prerequisite: ...`, and exits 2.

The script uses the WSL filesystem only: the build tree is `~/sdlx-wsl/build/<checkout name>-<hash>` per checkout, and
the dependency cache `~/sdlx-wsl/deps` is shared (SDL3, SDL3_image and GoogleTest sources). The first run downloads the
sources (it needs network and takes minutes) and fills the cache; later runs build offline from it. It exits 0 only if
everything passes in WSL, else with the inner status.

```sh
bash tools/check-linux.sh
```

### SdlCoverage.cmake

`cmake -P tools/SdlCoverage.cmake` lists every function SDL declares (each `extern SDL_DECLSPEC` line of the SDL
headers) and its state:

- `wrapped`: Sdlx calls it, that is, `name(` appears under `src/` or `include/Sdlx/`.
- `excluded` or `deferred`: it is listed in `docs/sdl-exclusions.txt`.
- `missing`: none of the above.

It prints a table to stdout: a heading row, one row per header that declares functions
(`header declared wrapped excluded deferred missing`), then a `total` row. It exits 0 unless the inputs are bad.

`-DHEADERS=<list>` limits the table to the given headers: comma-separated names such as `SDL_thread.h,SDL_tray.h`, or
`all`. It then also lists each missing function as `missing <header> <function>` and exits 1 if any is missing, which is
the check for a milestone that wraps a header. `-DSDL_INCLUDE_DIR=<dir>` overrides the SDL headers, which default to
`build/_deps/sdl3-src/include/SDL3` of this checkout, else of the primary checkout.

```sh
cmake -P tools/SdlCoverage.cmake
cmake -DHEADERS=SDL_events.h -P tools/SdlCoverage.cmake
```

### docs/sdl-exclusions.txt

This file records the SDL functions Sdlx deliberately does not wrap, or defers. It has one entry per line; blank lines
and `#` comment lines are ignored, and fields are separated by spaces or tabs. The file must not contain `;`, `[` or
`]`.

```
excluded <entry> <reason>
deferred <entry> <item>
```

`excluded` requires a reason. For `deferred`, `item` is a tier 2 or 3 item number such as `2.4` or `3.1`, from
`docs/claude-implementation-plan-for-reference.md`. `entry` is a header (`SDL_thread.h`), an exact function name, or a
prefix pattern ending in `*` (`SDL_EGL_*`).

The precedence is: a called function is always `wrapped`; then an exact function entry, then the longest matching
pattern, then the header entry. A malformed line, unknown header, entry matching nothing or duplicate entry is an error
naming the line.

## Adding a wrapper

To wrap a family of SDL functions as a class `X`:

1. Choose the form from [Handle forms](#handle-forms), and for each relationship between the object and other SDL
   objects (its parent, its dependents, the subsystem it needs, `SDL_Quit`), the mechanism from
   [Lifetime mechanisms](#lifetime-mechanisms). Base the choice on what SDL's source does when it destroys the
   object, and add a test that asserts each SDL behavior the choice relies on, so an SDL version that changes it
   fails the test.
2. Put the class in `include/Sdlx/X.h` and `src/X.cpp`, and add them to `PUBLIC_HEADERS` and `SOURCES` in
   `CMakeLists.txt`. The header must compile on its own, so it includes everything it uses, and the code must build
   without warnings with MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`.
3. Wrap every function of the SDL family, or list it in `docs/sdl-exclusions.txt` with a reason.
   `cmake -DHEADERS=<SDL header> -P tools/SdlCoverage.cmake` must report nothing missing for the header.
4. Give the class the [standard members](#standard-members). Use the kernel (`src/Lifetime.h`) for its lifetimes and
   the helpers (`Memory.h`, `src/Take.h`, `src/Callbacks.h`) for returned memory and callbacks, keeping them out of
   the public header as [Internal headers](#internal-headers) describes. Store no raw pointer to another wrapped
   object, and use `@warning` only for the rules that can't be enforced.
5. Write `test/XTest.cpp`. Cover creation, failure, the empty object, moves and the escape hatches (`borrow`, `share`,
   `release`), as the existing tests do. Add lifetime tests, in GoogleTest suites whose names start with `XLifetime`:
   destroy objects in the wrong order and assert the result (empty, or the parent still alive), and quit SDL with the
   object alive where the session check applies.
6. Keep the tests headless:
   - Set driver hints before initializing: video `dummy` (`offscreen` for OpenGL and Vulkan), audio `dummy` or
     `disk`, camera `dummy`.
   - Use no hardware: joysticks and gamepads are virtual (`SDL_AttachVirtualJoystick`).
   - Never show UI. A message-box test sets `SDL_HINT_VIDEO_DRIVER` to `dummy` first; otherwise SDL tries every
     driver's message box, which can open a real, blocking dialog on Windows.
   - Skip with `GTEST_SKIP` when a capability is missing, as the GPU tests do. Where a subsystem has no headless
     device, test enumeration, failure paths and the empty object.
7. Run `bash tools/build-and-test.sh` and `bash tools/check-linux.sh`; both must pass. Format the changed files with
   clang-format, and keep clang-tidy and Doxygen free of warnings.
8. Add the class to the `Status` list in `README.md`, to `AGENTS.md` (replacing any note the change reverses) and,
   as one line, to [Architecture](#architecture) in this file.
9. Commit one class at a time.

## Documentation

Doxygen must be installed. Graphviz (`dot`) is optional: CMake finds it and passes its location to Doxygen (so it needn't be on `PATH`), and without it the docs are built without graphs. Setting the output directory turns on the `docs` target:

```sh
cmake -S . -B build -DSdlx_DOXYGEN_OUTPUT_DIRECTORY=docs
cmake --build build --target docs
```

The HTML is written to `docs/html`, which git ignores. Doxygen reads only `src/` and `include/Sdlx/` (`INPUT` in
`Doxyfile.in`), so `README.md` and this file are not part of the generated documentation. Keep the build free of
Doxygen warnings.

When CI builds the documentation on `master`, it is deployed to <https://jambolo.github.io/Sdlx>. This requires
GitHub Pages to be enabled for the repository, with the source set to GitHub Actions.

### Doxygen comment rules

1. The brief description goes only in the header file. It is a single sentence ending in a period, so Doxygen
   recognizes it as the brief description.
2. All other Doxygen comments go in the source file when the function is implemented there. Otherwise (inline
   functions, types, members) they are in the header file too.
3. A comment says what the symbol is or does. It contains no implementation details.
4. Document only public and protected symbols.
5. Document every parameter and the return value.
6. Functions and types that wrap SDL symbols document the SDL symbols they wrap.

## CI/CD

Branches are `master`, `develop` and `release/**`.

| Job | Runs | What it does |
|---|---|---|
| Build & test | every push and pull request | The `ci-linux` and `ci` workflow presets on Ubuntu and Windows |
| Lint and format | pull requests only | `clang-format --dry-run --Werror` and `clang-tidy` |
| Docs | `master` only, after build and test | Builds Doxygen and deploys to GitHub Pages |
| Coverage | `develop` only, after build and test | Builds with `--coverage`, uploads to Codecov |

Formatting uses `clang-format` with the Microsoft style (4-space indent, no tabs, 120 columns, braces on their own
line), which is set in `.clang-format` at the repository root. Run `clang-format -i` on the files you change before
opening a pull request. The lint checks are set in `.clang-tidy`: the compiler's diagnostics and the Clang static
analyzer, with every finding treated as an error. The workflows run the [presets](#presets) in `CMakePresets.json`,
so change a CI build's settings there. The test steps fail if no tests are found, and compiler warnings in Sdlx or
its tests fail the build and test job. Coverage upload needs a `CODECOV_TOKEN` repository secret.

### Releases

`cd.yml` runs on pushes to `master` that touch `CMakeLists.txt`. It builds and tests, reads the version from the
`project()` call in `CMakeLists.txt`, and creates the tag `v<version>` if it doesn't exist yet. It then merges
`master` into `develop`, unless `develop` already contains it. The merge doesn't depend on the tag, so if it fails
(a conflict, for example), fix the cause and re-run the job. To release, bump `VERSION` in `CMakeLists.txt` and
merge to `master`.
