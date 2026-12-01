# Sdlx

[![CI](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/jambolo/Sdlx/branch/develop/graph/badge.svg)](https://codecov.io/gh/jambolo/Sdlx)

Sdlx is a C++ wrapper library around [SDL3](https://www.libsdl.org/). Its main purposes are to provide
[RAII](https://en.cppreference.com/w/cpp/language/raii) ownership of SDL resources and higher-level abstractions
over SDL's C API.

Sdlx is a library only. It has no executable, and it needs SDL3 and SDL3_image, which CMake fetches for you if they
aren't already installed.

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
#include <Sdlx/TextureAtlas.h>

// renderer is an Sdlx::Renderer
Sdlx::TextureAtlas atlas(Sdlx::loadColorKeyedTexture(renderer, "sprites.png", SDL_Color{255, 0, 255, 255}));
std::size_t const first = atlas.addGrid("walk", Sdlx::TextureAtlas::Grid{4, 1, 32.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, SDL_FPoint{16.0f, 32.0f}});
auto walk = Sdlx::SpriteAnimation::create(atlas, {{first, 0.1}, {first + 1, 0.1}, {first + 2, 0.1}, {first + 3, 0.1}});
Sdlx::AnimatedSprite hero(walk);
hero.setPosition(100.0f, 100.0f);
// each frame:
hero.advance(elapsedSeconds);
hero.draw(renderer);
```

### Keeping SDL initialized

Keep a `Session` or a `Subsystem` alive for as long as the application uses SDL. A subsystem quits when the last hold
on it goes, so once wrappers hold the subsystems they need (video for a `Window`), a subsystem such as video would
otherwise quit with its last object and initialize again with the next. Holds made before a `Session` ends, or before
any `SDL_Quit`, read as empty afterwards and quit nothing.

A program driven by SDL's main callbacks (needed on Emscripten, iOS and Android) derives from `Application` instead,
started by `Application::run<T>` from its own `main` or by `SDLX_APPLICATION_MAIN(T)` from
`<Sdlx/ApplicationMain.h>` where SDL owns `main`. An `Application` takes the place of the `Session`, so do not hold a
`Session` in one.

## Documentation

API documentation is generated with Doxygen and published at <https://jambolo.github.io/Sdlx>.

## Development

See [DEVELOPMENT.md](DEVELOPMENT.md) for the architecture, file layout, and how to build and test.

## License

MIT. See [LICENSE](LICENSE).

## Examples

The SDL3 examples, rewritten with Sdlx, are in `examples/`. They are off by default:

```sh
cmake -S . -B build -DSdlx_BUILD_EXAMPLES=ON
cmake --build build
```

Each example is its own executable (`renderer-clear`, `audio-load-wav`, ...) in `build/examples/`, next to the data files it loads.
