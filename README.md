# Sdlx

[![CI](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/jambolo/Sdlx/branch/develop/graph/badge.svg)](https://codecov.io/gh/jambolo/Sdlx)

Sdlx is a C++ wrapper library around [SDL3](https://www.libsdl.org/). Its main purposes are to provide
[RAII](https://en.cppreference.com/w/cpp/language/raii) ownership of SDL resources and higher-level abstractions
over SDL's C API.

Sdlx is a library only. It has no executable, and it needs SDL3 and SDL3_image, which CMake fetches for you if they
aren't already installed.

## Status

Sdlx is early in its SDL3 port. What exists today:

- SDL initialization and shutdown: `Session`, a scope that calls `SDL_Init` and then `SDL_Quit`, with static functions
  for app metadata and the main thread, and `Subsystem`, a copyable hold that keeps SDL subsystems up until its last
  copy goes.
- Property sets: `Properties`, a move-only owner of an `SDL_PropertiesID` with typed getters and setters, which the
  wrappers take to create objects from properties and return, borrowed, from `getProperties()`.
- I/O streams: `IOStream`, a move-only owner of an `SDL_IOStream` over a file, memory, an owned buffer, a growing
  memory buffer or a custom `IOStreamInterface`, with typed reads and writes. Loading and saving files and surfaces
  (`IOStream::loadFile`, `Surface::loadBMP`, ...) take a stream either by `IOStream &`, which leaves it open, or by
  `IOStream &&`, which closes it.
- Surfaces (`Surface`) that share SDL's reference count, with `Surface::share` for a surface that something else
  holds a reference to, `Surface::borrow` for one that SDL owns (a borrowed `Surface` reads as empty once SDL frees
  the surface), and a constructor that copies caller pixels. Every `Surface` reads as empty after `SDL_Quit`.
- Windows (`Window`) that hold the video subsystem and read as empty once SDL destroys their window, with its
  parent or at `SDL_Quit`, with `Window::borrow` for a window that something else owns. `getParent`, `getSurface`
  and `Event::getWindow` return borrowed handles.
- Displays (`Display`, an `SDL_DisplayID` held by value) with their bounds, orientation, content scale and display
  modes; static functions for the video drivers, the system theme and the screen saver (`Video`); and pixel formats
  (`PixelFormat`, an `SDL_PixelFormat` held by value) with their names, masks, details and color mapping.
  `Window::getAll`, `Window::fromID`, `Window::getGrabbed` and `Renderer::fromWindow` return borrowed handles.
- Keyboard and mouse input through static functions (`Keyboard`, `Mouse`): devices, focus, key and button state,
  modifiers, key names, warping, capture and the relative motion transform, with relative mouse mode and
  `Window::warpMouse` on `Window`. Text input is started by a guard, `Window::TextInput`, and stops when the last
  guard on its window ends.
- Audio devices (`AudioDevice`) that open a logical playback or recording device, list drivers and devices, pause and
  resume, set the gain, bind streams to the device and set a postmix callback that is a `std::function`.
- Audio streams (`AudioStream`) that convert audio between formats and queue it: get and put callbacks that are
  `std::function`s, no-copy puts with a completion callable, and a scoped lock (`AudioStream::Lock`). `openDevice`
  makes a stream that owns its device. A stream reads as empty once audio quit destroys it. Static functions load
  WAV data from a file or an `IOStream`, mix and convert samples.
- Joysticks (`Joystick`) that hold the joystick subsystem and read as empty once SDL closes them. Static functions
  enumerate joysticks and query them by ID, `Joystick::Lock` is a scoped lock, and virtual joysticks
  (`VirtualJoystick`) take `std::function` callbacks.
- Gamepads (`Gamepad`) whose copies share the gamepad, that hold the gamepad subsystem and read as empty after
  `SDL_Quit`. `getJoystick` returns a borrowed `Joystick`, and static functions enumerate gamepads, query them by ID
  and manage mappings, including from an `IOStream`.
- Renderers (`Renderer`) and textures (`Texture`) that can be destroyed in any order: a `Texture` reads as empty
  once its renderer, or the renderer's window, is destroyed, and a `Renderer` reads as empty once its window is. A
  renderer for a window holds the video subsystem; a software `Renderer` keeps its `Surface` alive. `Renderer::borrow`
  observes a renderer that something else owns; `getWindow`, `getTarget` and `Texture::getRenderer` return wrappers.
- Cursors (`Cursor`) and OpenGL contexts (`GLContext`) that hold the video subsystem and read as empty after
  `SDL_Quit`, without a destroy call. `Cursor::borrow` and `GLContext::borrow` wrap a cursor or context that
  something else owns; `Cursor::getCurrent`, `Cursor::getDefault` and `GLContext::getCurrent` return borrowed
  handles, and `GLContext::getCurrentWindow` returns a borrowed `Window`.
- A GPU device (`GPUDevice`) whose copies share it, holding the video subsystem and reading as empty after
  `SDL_Quit`, and GPU resources, fences and command buffers created from a `GPUDevice` that they keep alive (their
  `getDevice` returns it). `GPUDevice::borrow` observes a device that something else owns, such as the one a GPU
  `Renderer` makes for itself, and a GPU `Renderer` keeps alive the `GPUDevice` it was given. A window claimed by a
  device releases the claim before Sdlx destroys it.
- Image loading into a `Surface`, with optional color keying (`loadSurface`, `loadColorKeyedSurface`), via SDL3_image.
- A simple event loop with idle processing (`eventLoop`), whose handler and idle callback are `std::function`s.
- RAII wrappers for `SDL_Surface` (`Surface`), `SDL_Palette` (`Palette`), `SDL_Window` (`Window`), `SDL_Renderer`
  (`Renderer`), `SDL_Texture` (`Texture`), `SDL_Cursor` (`Cursor`), `SDL_GPUDevice` (`GPUDevice`),
  `SDL_GPUTexture` (`GPUTexture`), `SDL_GPUBuffer` (`GPUBuffer`), `SDL_GPUTransferBuffer` (`GPUTransferBuffer`),
  `SDL_GPUSampler` (`GPUSampler`), `SDL_GPUShader` (`GPUShader`), `SDL_GPUGraphicsPipeline`
  (`GPUGraphicsPipeline`) and `SDL_GPUComputePipeline` (`GPUComputePipeline`).
- RAII scopes for GPU render, copy and compute passes (`GPURenderPass`, `GPUCopyPass`, `GPUComputePass`), which begin
  the pass and end it, and for GPU command buffers (`GPUCommandBuffer`), which submit or cancel them. A command buffer
  ends its open pass when another pass begins or the buffer is finished, and the swapchain textures it acquires read
  as empty once it is submitted. A transfer buffer unmaps its `GPUTransferBuffer::Map` before it is released, and the
  copy pass functions that take wrappers refuse a mapped transfer buffer.
- An RAII wrapper for `SDL_GPUFence` (`GPUFence`), which a submitted command buffer returns.
- An RAII wrapper for `SDL_GPURenderState` (`GPURenderState`), for custom fragment shaders with a GPU `Renderer`. A
  state destroyed while current is cleared from its renderer first, and a `Renderer` destroys its states before it is
  destroyed.
- An RAII wrapper for OpenGL contexts (`SDL_GLContext`, `GLContext`), with SDL's OpenGL functions.
- A value wrapper for `SDL_Event` (`Event`), with the event queue functions, and registrations that own a
  `std::function`: event watches (`EventWatch`) and a scoped event filter (`EventFilter`).
- Callback timers (`Timer`) that own a `std::function`, run it on SDL's timer thread in milliseconds or nanoseconds,
  can be ended from inside their own callback, and read as empty after `SDL_Quit`.
- 2D sprites and time-based sprite animation (`Sprite`, `AnimatedSprite`) that blit from a sheet `Surface`. A sprite
  keeps its sheet alive, and an `AnimatedSprite` shares its animation group through a `std::shared_ptr`.

Keep a `Session` or a `Subsystem` alive for as long as the application uses SDL. A subsystem quits when the last hold
on it goes, so once wrappers hold the subsystems they need (video for a `Window`), a subsystem such as video would
otherwise quit with its last object and initialize again with the next. Holds made before a `Session` ends, or before
any `SDL_Quit`, read as empty afterwards and quit nothing.

## Requirements

- CMake 3.24 or later
- A C++17 compiler
- Git, to let CMake fetch SDL3 and SDL3_image when they are not installed
- On Linux, the X11 or Wayland development packages, which SDL3 needs when it is built from source (see
  [SDL's build dependencies](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies)). For a build that needs
  no windows, pass `-DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF` to CMake instead.

## Using Sdlx in your project

Sdlx exports the target `Sdlx::Sdlx`. Linking to it also gives you SDL3 (`SDL3::SDL3`) and the `include/` directory,
so you can write `#include <Sdlx/Sdlx.h>`.

### With FetchContent (recommended)

```cmake
include(FetchContent)
FetchContent_Declare(
    Sdlx
    GIT_REPOSITORY https://github.com/jambolo/Sdlx.git
    GIT_TAG        master   # or a release tag, e.g. v0.0.1
)
FetchContent_MakeAvailable(Sdlx)

add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE Sdlx::Sdlx)
```

### As a subdirectory

```cmake
add_subdirectory(external/Sdlx)
target_link_libraries(myapp PRIVATE Sdlx::Sdlx)
```

With either method, if your project already defines the targets `SDL3::SDL3` or `SDL3_image::SDL3_image` before it
adds Sdlx, Sdlx uses them and does not fetch its own. Sdlx adds no install rules to your project unless you set
`Sdlx_INSTALL` to `ON`.

### As an installed package

Build and install Sdlx, then find it:

```sh
cmake -S . -B build
cmake --build build --config Release
cmake --install build --config Release --prefix /path/to/prefix
```

```cmake
find_package(Sdlx REQUIRED)    # add /path/to/prefix to CMAKE_PREFIX_PATH
target_link_libraries(myapp PRIVATE Sdlx::Sdlx)
```

Sdlx's package config looks for SDL3 and SDL3_image with `find_dependency`, so both must be findable by your project
too.

### Example

```cpp
#include <Sdlx/Sdlx.h>
#include <Sdlx/Sprite.h>

Sdlx::Surface sheet = Sdlx::loadColorKeyedSurface("sprites.png", SDL_Color{255, 0, 255, 255});
Sdlx::Sprite sprite(sheet, SDL_Rect{0, 0, 32, 32}, 16, 16, 100.0f, 100.0f);
// ...
Sdlx::Surface screen = window.getSurface(); // window is an Sdlx::Window
sprite.draw(screen);
```

## Documentation

API documentation is generated with Doxygen and published at <https://jambolo.github.io/Sdlx>.

## Development

See [DEVELOPMENT.md](DEVELOPMENT.md) for the architecture, file layout, and how to build and test.

## License

MIT. See [LICENSE](LICENSE).
