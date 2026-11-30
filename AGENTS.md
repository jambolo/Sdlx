# AGENTS.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Sdlx is a C++17 library wrapping SDL3 with RAII ownership and higher-level abstractions. The Doxygen comments in `include/Sdlx/` and `src/` document every symbol. `README.md` covers usage and `DEVELOPMENT.md` covers architecture, build, test, docs and CI in detail. Read them rather than duplicating them here.

## Commands

```sh
cmake -S . -B build                                   # first run downloads SDL3 and SDL3_image
cmake --build build --config Release
cmake -S . -B build -DSdlx_BUILD_TESTS=ON             # enable tests (top-level project only)
ctest --test-dir build -C Release --output-on-failure
ctest --test-dir build -C Release -R Suite.TestName   # single test
cmake -S . -B build -DSdlx_DOXYGEN_OUTPUT_DIRECTORY=docs && cmake --build build --target docs
cmake --workflow --preset ci                          # what CI runs on Windows (ci-linux on Linux); builds in build/ci
```

- Keep the build directory path short on Windows. A long path breaks the SDL3_image clone ("Filename too long").
- On Linux, a fetched SDL3 fails to configure without the X11 or Wayland development packages. For a headless build, add `-DSDL_UNIX_CONSOLE_BUILD=ON -DSDL_X11=OFF -DSDL_WAYLAND=OFF`, as the `*-linux` presets do.
- **CI settings live in `CMakePresets.json`:** the workflows only run `cmake --workflow --preset <name>`, so change a CI build there, not in the YAML. The `ci` presets turn on `Sdlx_WARNINGS_AS_ERRORS` (set per target, so it doesn't reach the dependencies) and `CMAKE_VERIFY_INTERFACE_HEADER_SETS`, which builds `Sdlx_verify_interface_header_sets`: every public header must compile on its own.
- **`cmake_minimum_required(VERSION 3.24...4.5)`:** the minimum stays 3.24, so a feature from a newer CMake needs a `CMAKE_VERSION` guard (as `SYSTEM`, `EXCLUDE_FROM_ALL` and the `SemanticVersion` package compatibility have). In `FetchContent_Declare`, `FIND_PACKAGE_ARGS` must be last, because it takes every argument after it.
- Tests: each `*.cpp` in `test/` becomes its own executable `Sdlx_<filename>`. The tests run headless, so keep them free of real windows. A test that needs a renderer uses `SDL_CreateSoftwareRenderer` on an in-memory surface, as `TextureTest.cpp` does. A test that needs a window or the mouse initializes video with the `dummy` driver (`SDL_HINT_VIDEO_DRIVER`), as `WindowTest.cpp` and `CursorTest.cpp` do; that driver accepts a parent at creation (`SDL_PROP_WINDOW_CREATE_PARENT_POINTER`: the child is linked and destroyed with its parent, as `DummyDriverParentAtCreation` in `LifetimeTest.cpp` asserts) but `SDL_SetWindowParent` fails on it, and it doesn't support icons, popups or system cursors.
- Doxygen must build with zero warnings. It reads only `src/` and `include/Sdlx/` (`INPUT` in `Doxyfile.in`); `README.md` and `DEVELOPMENT.md` are not part of the generated docs. Doxygen comments follow the rules in "Doxygen comment rules" in `DEVELOPMENT.md`.
- The `*SdlBehavior*` test suites assert the SDL behavior the wrappers rely on; re-run them whenever the SDL pin moves. SDL validates GPU create infos only on a debug-mode device (with `SDL_assert_release`), so tests must not pass invalid descriptions.

## Things that aren't obvious from one file

- **Include paths:** sources include headers by bare name (`#include "Sdlx.h"`) through the private include path `include/Sdlx`. Public consumers use `<Sdlx/Sdlx.h>`. A new public header goes in `include/Sdlx/` and must be added to the `PUBLIC_HEADERS` list in `CMakeLists.txt`; that list is the header file set that `cmake --install` copies. A new source file must be added to the `SOURCES` list.
- **Internal headers live in `src/`, not `include/`:** `Lifetime.h` (the kernel), `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h`, `GPUShaderLoad.h` and `HapticState.h` are in the `PRIVATE_HEADERS` list, are not installed, and no public header may include them. Sources include them by bare name; the tests get `src/` on their include path (`test/CMakeLists.txt`). A public header names an internal type only through a forward declaration in its own `namespace detail { ... }` block, and stores it behind a pointer: `std::shared_ptr<detail::ObjectState>`, `std::shared_ptr<detail::SubsystemHoldState>` for a hold, `std::shared_ptr<detail::SharedBlock<T>>` for a `Shared<T>`, and a bare `std::shared_ptr<void>` token for a `CallbackRegistration` (`get()` is its userdata, `reset()` unregisters). An rvalue `SubsystemHold`, `Shared<T>` or `CallbackRegistration` converts to the stored pointer, and each has an explicit constructor that turns it back. The stored pointer's `operator bool` doesn't see staleness, so test a stored hold with `detail::heldFlags(hold_)` and a stored share with `detail::sharedGet(shared_)`. Any member function that needs a complete internal type (`get()`, which calls `ObjectState::alive` or `isCurrentSession`, and `owns()` where it tests the hold) is defined in the source file, not inline.
- **SDL3 only:** the code was ported from SDL 1.2. Don't reintroduce `SDL_DisplayFormat`, `SDL_FreeSurface`, `SDL_QUIT` or similar. `SDL3::SDL3` is a public link dependency because the public headers include `<SDL3/SDL.h>`. `SDL3_image::SDL3_image` is private.
- **Dependency fetch flags in `CMakeLists.txt` are deliberate:** SDL3_image is fetched without submodules (`GIT_SUBMODULES ""`), `SDLIMAGE_VENDORED` is off, and AVIF, JXL, TIFF and WebP are disabled. Each fetch is skipped when its target (`SDL3::SDL3`, `SDL3_image::SDL3_image`) already exists, so a parent project can provide its own SDL. Install and export rules are behind the `Sdlx_INSTALL` option, which defaults to on only for the top-level project; when it is on, `SDL_INSTALL` and `SDLIMAGE_INSTALL` are forced on, because Sdlx's export set fails to generate without them. The package config (`cmake/SdlxConfig.cmake.in`) must keep matching the public dependencies. An installed SDL3 must be 3.4 or later (`FIND_PACKAGE_ARGS 3.4 CONFIG`, `find_dependency(SDL3 3.4 CONFIG)`), because Sdlx calls SDL 3.4 functions such as `SDL_CreateAnimatedCursor`; the SDL3_image requirement stays at 3.
- **Build settings don't leak:** the default build type is set only for the top-level project, and the `d` debug postfix is a property of the Sdlx target, not `CMAKE_DEBUG_POSTFIX`.
- **Style:** Doxygen comments use `//!` with `@param` for every parameter. Type names are PascalCase (`AnimatedSprite`). Member functions and free functions are camelCase (`get`, `loadSurface`). Class member variables, public and private, are camelCase with a `_` suffix (`time_`, `position_`), not an `m_` prefix. File-scope variables are camelCase with a `g_` prefix (`g_events`); class-scope and function-scope static variables are camelCase with an `s_` prefix. Compile-time constants (`constexpr` and the like), macros and enum values are UPPER_SNAKE_CASE (`PING_PONG`, `BLACK`), with no prefix. A runtime constant (a `const` variable whose value is computed at run time) follows the variable rules above (`pivot`). Fields of the plain structs (`TextureAtlas::Region`, `TextureAtlas::Grid`, `SpriteAnimation::Frame`) have no suffix.

## Releases

When a push to `master` touches `CMakeLists.txt`, `cd.yml` tags `v<version>` if the `project()` `VERSION` has no tag yet, then merges `master` into `develop`. Don't change `VERSION` casually.
