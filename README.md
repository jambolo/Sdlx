# Sdlx

[![CI](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/jambolo/Sdlx/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/jambolo/Sdlx/branch/develop/graph/badge.svg)](https://codecov.io/gh/jambolo/Sdlx)

Sdlx is an adaptation of [SDL3](https://www.libsdl.org/) to C++ that maintains compatibility with SDL3. It provides
[RAII](https://en.cppreference.com/w/cpp/language/raii) ownership of windows, renderers, textures, audio streams and
other resources, and higher-level abstractions such as sprites, texture atlases and an application framework. SDL3's
types, constants and functions can be used alongside it: an Sdlx object gives access to the SDL3 object it owns.

Sdlx is a library only. It has no executable, and it needs SDL3 and SDL3_image, which CMake fetches for you if they
aren't already installed.

## Requirements

- CMake 3.28 or later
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
    GIT_TAG        master   # or a release tag, e.g. v0.0.4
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

Installing Sdlx doesn't install SDL3 or SDL3_image, even when the build fetched them. Sdlx's package config looks for
SDL3 (3.4 or later) and SDL3_image with `find_dependency`, so install them yourself where your project can find them,
and ship their DLLs with your program when they are shared libraries.

### Example

A program derives from `Sdlx::Application`, which runs the main loop: `init` runs once, `iterate` runs once per frame,
and the default `event` ends the program when the window is closed. The application owns its objects, and it is
destroyed before everything quits, so they free their resources in time.

```cpp
#include <Sdlx/Application.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Sdlx.h>
#include <Sdlx/Sprite.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/TextureAtlas.h>
#include <Sdlx/Window.h>

#include <chrono>

class Game : public Sdlx::Application
{
  public:
    Result init(std::vector<std::string> const &) override
    {
        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_ || !Sdlx::Renderer::createWithWindow("Game", 640, 480, Sdlx::Window::Flags{}, window_, renderer_))
        {
            return Result::FAILURE;
        }

        Sdlx::TextureAtlas atlas(Sdlx::loadColorKeyedTexture(renderer_, "sprites.png", SDL_Color{255, 0, 255, 255}));
        std::size_t const first = atlas.addGrid("walk", Sdlx::TextureAtlas::Grid{4, 1, 32.0f, 32.0f, 0.0f, 0.0f, 0.0f, 0.0f, SDL_FPoint{16.0f, 32.0f}});
        std::chrono::milliseconds const step{100};
        hero_ = Sdlx::AnimatedSprite(Sdlx::SpriteAnimation::create(atlas, {{first, step}, {first + 1, step}, {first + 2, step}, {first + 3, step}}));
        hero_.setPosition(100.0f, 100.0f);
        last_ = std::chrono::steady_clock::now();
        return Result::CONTINUE;
    }

    Result iterate() override
    {
        std::chrono::steady_clock::time_point const now = std::chrono::steady_clock::now();
        hero_.advance(now - last_);
        last_ = now;

        renderer_.clear();
        hero_.draw(renderer_);
        renderer_.present();
        return Result::CONTINUE;
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::AnimatedSprite hero_;
    std::chrono::steady_clock::time_point last_;
};

int main(int argc, char *argv[])
{
    return Sdlx::Application::run<Game>(argc, argv);
}
```

On a platform where a program can't define `main` itself (Emscripten, iOS, Android), include
`<Sdlx/ApplicationMain.h>` and replace `main` with `SDLX_APPLICATION_MAIN(Game)`.

### Keeping subsystems initialized

An `Application` takes the place of a `Session`: everything quits after the application is destroyed. Do not hold a
`Session` in one. A subsystem quits when the last hold on it goes. Objects hold the subsystems they need (video for a
`Window`), so without another hold a subsystem such as video would quit with its last object and initialize again with
the next. Hold the subsystems the application uses in a `Subsystem` member, as `video_` does above.

A program that runs its own loop instead keeps a `Session` or a `Subsystem` alive for as long as it uses Sdlx. Holds
made before a `Session` ends, or before any `SDL_Quit`, read as empty afterwards and quit nothing.

## Documentation

API documentation is generated with Doxygen and published at <https://jambolo.github.io/Sdlx>.

## Development

See [DEVELOPMENT.md](DEVELOPMENT.md) for the architecture, file layout, and how to build and test.

## License

MIT. See [LICENSE](LICENSE).

## Examples

Example programs are in `examples/`. They are off by default:

```sh
cmake -S . -B build -DSdlx_BUILD_EXAMPLES=ON
cmake --build build
```

Each example is its own executable (`renderer-clear`, `audio-load-wav`, ...) in `build/examples/` (in a subdirectory
named for the configuration, such as `Release/`, with Visual Studio and other multi-config generators), next to the
data files it loads. Each one is an `Application` started with `SDLX_APPLICATION_MAIN`.
