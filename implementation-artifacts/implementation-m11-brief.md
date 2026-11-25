# implementation-m11 — Brief

## Goal
Milestone 11 (Retrofit helpers and sprites, design reference item 1.3 part 5 of 5, slug `retrofit-helpers-sprites`) of the Sdlx implementation project: remove raw surface pointers and unenforced ownership from Sdlx's own helper layer. `loadSurface` and `loadColorKeyedSurface` return a `Surface`; `Sprite` holds its sheet as a `Surface` (a copy, so it keeps the sheet alive); `AnimatedSprite` holds its `AnimationGroup` as a `std::shared_ptr<AnimationGroup const>`; the deprecated `makeColor` and `makeRect` are removed. Why: today the loaders hand out an `SDL_Surface *` the caller must free with `SDL_DestroySurface`, a `Sprite` stores a raw sheet pointer that dangles when the caller frees the sheet, and an `AnimatedSprite` stores a raw `AnimationGroup const *` that dangles when the caller's group goes — the rules exist only as documentation (`CLAUDE.md`: "`Sprite` does not own its sheet surface, and `AnimatedSprite` does not own its `AnimationGroup`").

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/11-retrofit-helpers-sprites`, starting commit `0bc4345f2ada74e69a0590e43fc4ea00601290fd`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (one class per header); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/`; `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. All tests go into the existing `test/SdlxTest.cpp` and `test/AnimatedSpriteTest.cpp` (a new `test/*.cpp` would not be seen by an already-configured tree). `CMakeLists.txt` is NOT changed.
- at the start (`ctest --test-dir build -C Release -N`, primary `build/` configured with preset `ci`, built at the starting commit): `Total Tests: 897`; `-R '^HelpersTest\.'` 2; `-R '^LoadSurfaceTest\.'` 3; `-R '^LoadColorKeyedSurfaceTest\.'` 6; `-R '^SpriteDrawTest\.'` 7; `-R '^SpriteTest\.'` 2; `-R '^AnimatedSprite'` 27 (suites `AnimatedSpriteTest`, `AnimatedSpriteEmptyGroupTest`, `AnimatedSpriteWithoutGroupTest` — the last is compiled only when `NDEBUG` is defined, i.e. in Release); `-R '^AnimationGroupTest\.'` 2; `-R '^EventLoop'` 7; `-R '^SpriteLifetime'` 0. Source counts: `grep -c '^TEST' test/SdlxTest.cpp` 25, `test/AnimatedSpriteTest.cpp` 31.
- files and their state at the starting commit (line numbers read at `0bc4345`; every edit shifts them — locate by the quoted text, not the number):
  - `include/Sdlx/Sdlx.h` (37 lines): includes `"Event.h"`, `<SDL3/SDL.h>`. Declares in `namespace Sdlx`: `SDL_Surface *loadSurface(char const *filename);` (~12, doc `//! Loads an image file (using SDL3_image). Free the result with SDL_DestroySurface.`), `SDL_Surface *loadColorKeyedSurface(char const *filename, SDL_Color key);` (~15), typedefs `EventLoopIdleCallback`, `EventLoopEventHandler`, `bool eventLoop(EventLoopEventHandler pEH = 0, EventLoopIdleCallback pIdle = 0);` (unchanged by this milestone), and `[[deprecated("Use SDL_Color{ r, g, b, 255 } instead")]] SDL_Color makeColor(int red, int green, int blue);` (~30-31), `[[deprecated("Use SDL_Rect{ x, y, w, h } instead")]] SDL_Rect makeRect(int x, int y, int w, int h);` (~34-35), each with a one-line `//!` comment above.
  - `src/Sdlx.cpp` (200 lines): includes `"Sdlx.h"`, `<SDL3_image/SDL_image.h>`; anonymous-namespace `defaultEventLoopEventHandler`; `loadSurface` (~34, `return IMG_Load(filename);`, Doxygen block above it ending `//! @return		pointer to the loaded surface (free with SDL_DestroySurface), or 0 if error`); `loadColorKeyedSurface` (~59-90: `loadSurface`; on 0 return 0; if `SDL_ISPIXELFORMAT_INDEXED(image->format)` → `SDL_ConvertSurface(image, SDL_PIXELFORMAT_RGBA32)`, `SDL_DestroySurface(image)`, return 0 if conversion failed; `SDL_MapSurfaceRGB(image, key.r, key.g, key.b)`; `SDL_SetSurfaceColorKey(image, true, colorkey)`; a comment block explaining the paletted conversion (`// On a paletted surface, a color maps to the nearest palette entry ...`) and one explaining no RLE (`// Note: RLE acceleration (SDL_SetSurfaceRLE) is deliberately not enabled. ...`), both kept; same `@return` wording as `loadSurface`); `eventLoop` (unchanged); `makeColor` (~175) and `makeRect` (~193) with Doxygen blocks (~163-198) — removed by this milestone.
  - `include/Sdlx/Sprite.h` (204 lines): includes `"Sdlx.h"`, `<SDL3/SDL.h>`, `<vector>`; a stale forward declaration `class SpriteAnimationGroup;` (left as is). `class Sprite`: `Sprite();`, `Sprite(SDL_Surface *sheet, SDL_Rect const &rect = SDL_Rect{0, 0, 0, 0}, int offsetX = 0, int offsetY = 0, float x = 0, float y = 0);` (~27-28), `virtual ~Sprite() = default;`, `virtual void draw(SDL_Surface *dst) const;` (~34), public members `float x_; float y_; SDL_Rect rect_; int offsetX_; int offsetY_;`, private `SDL_Surface *sheet_; // The sheet containing the sprite's image` (~44). `class AnimatedSprite : public Sprite` (`friend class SpriteFactory;`): enum `Direction` (`DIR_FORWARD`, `DIR_BACKWARD`), structs `Frame`, `Animation` (enum `Mode` `MODE_ONCE`/`MODE_LOOP`/`MODE_PINGPONG`, `FrameList frames`), `AnimationGroup` (struct `Image`, `ImageList images`, `AnimationList animations`, default and `(ImageList const &, AnimationList const &)` constructors); `AnimatedSprite();`, `AnimatedSprite(SDL_Surface *sheet, AnimationGroup const *animations, float x = 0, float y = 0);` (~131), `playAnimation`, `advanceTime`, `setTime`, `setFrame`, inline getters `getAnimation`, `getTime`, `getFrame`, `service`, `void draw(SDL_Surface *dst) const override;` (~168); private `currentAnimation()`, `updateImage()`, members `AnimationGroup const *pAnimations_; // The animation group` (~177), `currentAnimation_`, `currentFrame_`, `time_`, `frameTime_`, `direction_`. `class SpriteFactory` (stub returning raw `Sprite *` / `AnimatedSprite *`; unchanged).
  - `src/Sprite.cpp` (441 lines): includes `"Sprite.h"`, `<algorithm>`, `<cassert>`, `<cmath>`. `Sprite::draw` (~28-38): computes `SDL_Rect position = {int(std::floor(x_ - offsetX_ + 0.5f)), int(std::floor(y_ - offsetY_ + 0.5f)), 0, 0};` and `SDL_Rect const *pRect = (rect_.w > 0 && rect_.h > 0) ? &rect_ : NULL;`, then `ok = SDL_BlitSurface(sheet_, pRect, dst, &position); assert(ok);`. `AnimatedSprite` constructor (~57-64: `assert(animations != 0); updateImage();`, doc `@note The sprite does not assume ownership of the animation group, so it can be shared by many sprites.`). Every animation function uses `pAnimations_` (`playAnimation` asserts and returns on null; `setTime`, `advanceTime`, `setFrame` `assert(pAnimations_ != 0)` then call `currentAnimation()`). `advanceTime` has the comment `// The animation group is shared and not owned, so the frame list may have` / `// been replaced with a shorter one since the current frame was set. ...` (~162-164) before the clamp of `currentFrame_`. `AnimatedSprite::draw` (~360-370): returns without drawing when `rect_.w <= 0 || rect_.h <= 0`, else `Sprite::draw(dst)`. `currentAnimation()` and `updateImage()` read `pAnimations_`. `SpriteFactory` functions return 0.
  - `test/SdlxTest.cpp` (613 lines): includes `<Sdlx/Sdlx.h>`, `<Sdlx/Sprite.h>`, `<gtest/gtest.h>`, `<chrono>`, `<cstdio>`, `<filesystem>`, `<fstream>`, `<memory>`, `<string>`, `<thread>`, `<vector>`. Anonymous-namespace helpers (~19-136): `struct Pixel` with `operator==` and `operator<<`; `constexpr Pixel BLACK, RED, GREEN, BLUE, MAGENTA`; `SDL_Surface *newSurface(int w, int h, Pixel fill)` (RGBA32, filled); `void fill(SDL_Surface *s, SDL_Rect rect, Pixel p)`; `Pixel at(SDL_Surface *s, int x, int y)` (`SDL_ReadSurfacePixel`, `EXPECT_TRUE` on it); `struct SurfacePtr` (owns a raw surface, `get()`); `struct TempFile` (temp path removed at scope end, member `path`); `BLUE_3X3_PNG[]`; `writeFile`; `savePalettedBmp(path, palette)`. Then sections, each under a `/****...*/` banner: `/* Helpers */` (~140-176: a `#if defined(_MSC_VER) #pragma warning(push) #pragma warning(disable : 4996) #elif defined(__GNUC__) #pragma GCC diagnostic push #pragma GCC diagnostic ignored "-Wdeprecated-declarations" #endif` block, `TEST(HelpersTest, MakeRectSetsFields)`, `TEST(HelpersTest, MakeColorSetsFieldsAndIsOpaque)`, the matching `pop` block); `/* Image loading */` (~178-307: `LoadSurfaceTest` `LoadsBmp`, `LoadsPng`, `MissingFileReturnsNull`; `LoadColorKeyedSurfaceTest` `SetsColorKey`, `KeyedPixelsAreNotBlitted`, `PalettedImageIsConvertedToTrueColor`, `PalettedImageWithoutTheKeyColorHasNoTransparentPixels`, `EveryPaletteEntryOfTheKeyColorIsTransparent`, `MissingFileReturnsNull` — each holds the loader result in `SurfacePtr image(Sdlx::load...(...))` and uses `image.get()`; the two `MissingFileReturnsNull` tests are `EXPECT_EQ(Sdlx::load...(...), nullptr);`); `/* Sprite::draw */` (~309-449: fixture `SpriteDrawTest` with members `std::unique_ptr<SurfacePtr> sheet;` (8x8, left half RED, right half GREEN) and `std::unique_ptr<SurfacePtr> dst;` (32x32 BLACK) made in `SetUp`; 7 tests `DrawsSubRegionAtPositionMinusOffset`, `EmptyRectDrawsWholeSheet`, `PositionIsRoundedToNearestPixel`, `NegativePositionIsRoundedToNearestPixel` (these two also make `SurfacePtr other(newSurface(32, 32, BLACK));`), `NewAnimatedSpriteDrawsItsFirstFrameNotTheWholeSheet`, `AnimatedSpriteWithoutAnImageDrawsNothing`, `AnimatedSpriteDrawsCurrentFrame` — they pass `sheet->get()`, `&group`/`&empty` (a local `Sdlx::AnimatedSprite::AnimationGroup`), call `sprite.draw(dst->get())` and check `at(dst->get(), x, y)`); `/* eventLoop */` (~451-613: `EventLoopTest`, `EventLoopWithoutEventsTest`; unchanged).
  - `test/AnimatedSpriteTest.cpp` (496 lines): includes `<Sdlx/Sprite.h>`, `<gtest/gtest.h>`; `using Sdlx::AnimatedSprite; using Animation = AnimatedSprite::Animation; using AnimationGroup = AnimatedSprite::AnimationGroup;`. Fixture `AnimatedSpriteTest` (anonymous namespace) with member `AnimationGroup group;` filled in `SetUp` (3 images `SDL_Rect{i * 10, 0, 10, 10}`, offsets `i, i * 2`; animations 0 loop, 1 once, 2 ping-pong, each 3 frames of 1 s) and constants `LOOP`, `ONCE`, `PINGPONG`. Tests construct `AnimatedSprite sprite(nullptr, &group ...)` and read/modify `group.animations[...]`, `group.images`; `SpriteTest.DefaultConstructorZeroInitializes`, `SpriteTest.ConstructorStoresArguments` (`Sdlx::Sprite sprite(nullptr, SDL_Rect{1, 2, 3, 4}, 5, 6, 7.5f, 8.5f);`); `AnimatedSpriteEmptyGroupTest.SpriteHasNoImageAndAnimationFunctionsDoNothing` (`AnimationGroup empty; AnimatedSprite sprite(nullptr, &empty);`); `AnimatedSpriteTest.AdvanceTimeCopesWithAFrameListThatBecameShorter` (changes `group.animations[LOOP].frames` after the sprite was made); `#if defined(NDEBUG)` `AnimatedSpriteWithoutGroupTest.AnimationFunctionsDoNothing`; `AnimatedSpriteTest.AnimationGroupIsSharedBetweenSprites`; `AnimationGroupTest.MembersHaveDefaultValues`, `AnimationGroupTest.ConstructorCopiesLists` (these two construct no sprite).
- other users: no file under `include/`, `src/` or `test/` other than those listed includes `Sdlx.h` or `Sprite.h` or calls the loaders, `makeColor`, `makeRect`, `Sprite` or `AnimatedSprite` (checked at seeding). `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` mention them (see § Required documentation).
- private include path `include/Sdlx` (library sources and public headers include siblings by bare name: `#include "Surface.h"`); public include path `include` (tests: `#include <Sdlx/Surface.h>`).

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh` runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in earlier milestones.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m11-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m11-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target <Sdlx_SdlxTest | Sdlx_AnimatedSpriteTest>
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '<^(LoadSurfaceTest|LoadColorKeyedSurfaceTest)\. | ^(Sprite|AnimatedSprite|AnimationGroupTest)>' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_<SdlxTest | AnimatedSpriteTest>.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_SdlxTest.exe --gtest_brief=1` and `<tree>/test/Release/Sdlx_AnimatedSpriteTest.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04. `core.autocrlf=true` (working-tree text files are CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhaust memory, and Claude Code kills the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m11-<step id>`; worker build trees: `C:/Users/John/sb/m11-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.
- calling WSL from Git Bash: prefix `MSYS_NO_PATHCONV=1` and run a script file (`wsl.exe -d Ubuntu -- bash <path>`); an inline `bash -lc '...$var...'` loses its variables.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`; the helpers and sprites are the exception already in place (`Sdlx.h`/`Sdlx.cpp`/`SdlxTest.cpp`; `Sprite.h`/`Sprite.cpp` tested by `AnimatedSpriteTest.cpp` and the `Sprite::draw` section of `SdlxTest.cpp`).
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses. `Sdlx.h` adds `#include "Surface.h"` (keeps `"Event.h"`, `<SDL3/SDL.h>`). `Sprite.h` adds `#include "Surface.h"` and `<memory>` (keeps `"Sdlx.h"`, `<SDL3/SDL.h>`, `<vector>`).
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables/functions, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, and an ignored `[[nodiscard]]` result all fail the build — tests keep the result of `loadSurface`, `loadColorKeyedSurface` and `Surface::borrow` in a variable). C++17, no extensions. An internal test helper that ends up unused fails the build (GCC `-Wunused-function`, MSVC C4505): remove a helper only when its last user goes, add one only with its first user.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing files.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`sheet_`, `animations_`), never `m_` and no `p` prefix on smart pointers; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants, macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules. Fields of the plain structs (`Frame`, `Animation`, `AnimationGroup`, `Image`) have no suffix.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), `@return` where the existing style uses it. In `Sdlx.cpp` and `Sprite.cpp` the detailed Doxygen block sits above the definition in the `.cpp` (keep that pattern); the header keeps a one-line `//!` summary. `@warning` only for rules that cannot be enforced.
- errors: no exceptions cross the API. A failed load returns an empty `Surface`; functions return SDL's `bool`; the reason is in `SDL_GetError()`.
- standard owner members and handle rules: raw pointers to wrapped SDL objects appear only in adopting constructors and `get()`/`release()`; constructors take the wrapper (`Surface const &`), never a raw pointer; no wrapper stores a raw pointer to another wrapped object. Kernel rule 8: every member function reaches SDL through a wrapper's `get()` (here: through `Surface` member functions such as `blit`, `setColorKey`, `mapRGB`, `converted`).
- SDL3 only; never SDL 1.2/2 names (`SDL_DisplayFormat`, `SDL_FreeSurface`, `SDL_QUIT`).
- tests: headless, no window, no hardware. Lifetime tests live in fixture suites named `<Class>Lifetime...` whose `TearDown` calls `SDL_Quit()`, so each executable also passes as one process. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types). The ONLY deleted tests are `HelpersTest.MakeRectSetsFields` and `HelpersTest.MakeColorSetsFieldsAndIsOpaque`, whose subjects this milestone removes.
- "No SDL call" is checked with `SDL_SetError("unchanged");` before and `EXPECT_STREQ(SDL_GetError(), "unchanged");` after.
- C++ traps: `Sdlx::Sprite s(Sdlx::Surface());` is a function declaration (most vexing parse); write an empty surface argument as `Sdlx::Surface{}` and prefer named variables. An empty `Surface` must be passed as `Sdlx::Surface{}`, never `nullptr` (the `Surface(SDL_Surface *)` constructor is `explicit`).
- SDL trap (Milestone 9): `SDL_Quit` with a live software renderer in a process where video was never initialized leaves the renderer in SDL's list, and the next video quit spins forever in `SDL_QuitRender`. No test of this milestone creates a renderer or initializes video; if one ever does, initialize the `dummy` video driver (`SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")` then `SDL_InitSubSystem(SDL_INIT_VIDEO)`) before such a quit.

### Wrapper API used (read `include/Sdlx/Surface.h` for exact code; it is NOT changed)
- `Sdlx::Surface` (Milestone 7): an owner shares SDL's `refcount`. `explicit Surface(SDL_Surface *surface = nullptr) noexcept` adopts one reference (empty for `nullptr` with no SDL call, so SDL's error survives; if SDL has no current session it destroys the surface and is empty). `Surface(int width, int height, SDL_PixelFormat format)` creates. Copying an owner adds a reference; moving transfers it; copy/move assignment release the old reference. `[[nodiscard]] static Surface share(SDL_Surface *)` adds a reference; `[[nodiscard]] static Surface borrow(SDL_Surface *)` observes without a reference and reads as empty once SDL frees the surface; a copy of a borrowed handle is borrowed. `SDL_Surface *get() const noexcept` — `nullptr` if empty, after `SDL_Quit` for any `Surface` made before it, or once SDL freed a borrowed surface. `bool owns() const noexcept`; `explicit operator bool`; `SDL_Surface *operator->() const noexcept` (undefined if empty); `reset()`, `release()`, `swap()`. Members used here: `bool setColorKey(bool enabled, Uint32 key)`, `Uint32 mapRGB(Uint8 r, Uint8 g, Uint8 b) const`, `[[nodiscard]] Surface converted(SDL_PixelFormat format) const` (empty on failure), `bool blit(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)` (non-const member of the DESTINATION; `SDL_BlitSurface(src.get(), srcRect, get(), dstRect)`), `bool readPixel(int x, int y, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const`. After `SDL_Quit`, an owner still frees its reference when destroyed, reset or released.
- `include/Sdlx/Window.h`: `Surface getSurface() const` returns a borrowed `Surface` (used only in the README example).

### SDL facts (SDL `release-3.4.20`, SDL3_image `release-3.4.8`; sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/` and `.../sdl3_image-src/`; line numbers read at seeding — re-verify there, do not trust them)
- F1 `SDL_BlitSurface` (`src/video/SDL_surface.c` ~1026-1039) checks its parameters first: an invalid `src` (`nullptr` included) → returns `false` with exactly `Parameter 'src' is invalid`; then an invalid `dst` → exactly `Parameter 'dst' is invalid`; a locked surface → `Surfaces must not be locked during blit`. So a blit from or to an empty `Surface` fails safely with those messages and touches no pixels.
- F2 `IMG_Load` (`sdl3_image-src/src/IMG.c` ~100) returns a new surface with `refcount` 1, or `nullptr` with `SDL_GetError()` set (non-empty) for a missing file.
- F3 `SDL_ConvertSurface` → `SDL_ConvertSurfaceRect` (`SDL_surface.c` ~2328): an invalid surface → `nullptr` with `Parameter 'surface' is invalid`; on success a new surface with `refcount` 1; the source is unchanged.
- F4 On a paletted surface `SDL_MapSurfaceRGB` returns the nearest palette entry (only one entry), so the wrong color could become transparent — why `loadColorKeyedSurface` converts a paletted image to `SDL_PIXELFORMAT_RGBA32` first (existing behavior, kept). With SDL3 an RLE-encoded surface that has an alpha channel ignores its color key when blitted — why `loadColorKeyedSurface` never calls `SDL_SetSurfaceRLE` / `Surface::setRLE` (kept).
- F5 Surfaces are plain heap objects that survive `SDL_Quit`, but their format data points into a cache `SDL_Quit` frees; `Surface::get()` therefore returns `nullptr` after `SDL_Quit` (Milestone 7), and destroying the surface afterwards is safe. `SDL_Quit` works when no subsystem was initialized (it still destroys SDL's global properties, which changes the Sdlx session); surfaces need no `SDL_Init`.

### Design (design reference §3 item 1.3 row Helpers: "`loadSurface` and `loadColorKeyedSurface` return a `Surface`. `Sprite` holds its sheet `Surface`; `AnimatedSprite` holds a `std::shared_ptr<AnimationGroup const>`. Remove the deprecated `makeColor` and `makeRect`."; project plan Techniques: hybrid lifetime model — where SDL counts references, dependents hold a copy)
- the sheet: SDL counts surface references, so a `Sprite` holds a COPY of the `Surface` it is given (SDL share): an owner copy adds a reference and keeps the sheet alive for as long as the sprite (and its copies); a borrowed handle copy stays borrowed and keeps nothing alive (the sprite then draws nothing once SDL frees the sheet). After `SDL_Quit` the sheet reads as empty and `draw` fails (F1, F5).
- the animation group: plain C++ data, so it is shared with `std::shared_ptr<AnimationGroup const>`; sprites and their copies keep it alive. A caller that keeps a `std::shared_ptr<AnimationGroup>` (non-const) can still change the group under its sprites; the existing frame-list clamp in `advanceTime` stays for that reason.
- planner decision: `draw` takes `Surface &dst` (raw pointers remain only in adopting constructors and `get()`/`release()`; `Surface::blit` is a non-const member of the destination) and returns `bool` (the errors convention), replacing the `assert(ok)`: a sprite whose sheet is empty — default-constructed, made from an empty or borrowed-and-freed sheet, or after `SDL_Quit` — is a reachable state, not a programming error.
- planner decision: the loaders are `[[nodiscard]]` (like `Surface::clone`/`converted`).
- planner decision: no new accessors (`getSheet`, `getAnimationGroup`); tests observe lifetimes through `refcount`, `Surface::borrow` and `std::weak_ptr`.

### Required API contract — Helpers (`include/Sdlx/Sdlx.h`, `src/Sdlx.cpp`, namespace `Sdlx`) — phase 1
- H1 `Sdlx.h` includes `"Event.h"`, `"Surface.h"`, `<SDL3/SDL.h>`.
- H2 `[[nodiscard]] Surface loadSurface(char const *filename);` — header comment `//! Loads an image file (using SDL3_image). The result is empty on failure; call SDL_GetError for the reason.` Definition: `return Surface(IMG_Load(filename));`. The `.cpp` Doxygen block keeps its format list and `@param`, and its `@return` becomes `//! @return		the loaded surface, owned by the result, or an empty Surface on failure (call SDL_GetError)`.
- H3 `[[nodiscard]] Surface loadColorKeyedSurface(char const *filename, SDL_Color key);` — header comment `//! Loads an image file and applies a color key. A paletted image is converted to 32-bit RGBA. The result is empty on failure; call SDL_GetError for the reason.` Definition, with the two existing explanatory comments kept in place:
  ```cpp
  Surface image = loadSurface(filename);
  if (!image)
  {
      return image;
  }
  // (paletted-conversion comment)
  if (SDL_ISPIXELFORMAT_INDEXED(image->format))
  {
      image = image.converted(SDL_PIXELFORMAT_RGBA32);
      if (!image)
      {
          return image;
      }
  }
  image.setColorKey(true, image.mapRGB(key.r, key.g, key.b));
  // (no-RLE comment)
  return image;
  ```
  The result owns the only reference (the paletted original is released by the move assignment). Behavior otherwise identical to today: true-color images keep their format; the key is applied with no RLE; a failure leaves SDL's error (F2, F3).
- H4 `makeColor` and `makeRect` are removed: declarations, `[[deprecated]]` attributes, definitions and their Doxygen blocks. No occurrence of `makeColor` or `makeRect` remains in `include/Sdlx/Sdlx.h`, `src/Sdlx.cpp` or `test/SdlxTest.cpp`.
- H5 `eventLoop`, its typedefs and `defaultEventLoopEventHandler` are unchanged. No `SDL_Surface *` remains in `include/Sdlx/Sdlx.h` or `src/Sdlx.cpp` (comments included).

### Required API contract — Sprites (`include/Sdlx/Sprite.h`, `src/Sprite.cpp`, namespace `Sdlx`) — phase 2
- S1 `Sprite.h` includes `"Sdlx.h"`, `"Surface.h"`, `<SDL3/SDL.h>`, `<memory>`, `<vector>`.
- S2 `Sprite();` — empty sheet (`Surface{}`), all other members zero as today.
- S3 `Sprite(Surface const &sheet, SDL_Rect const &rect = SDL_Rect{0, 0, 0, 0}, int offsetX = 0, int offsetY = 0, float x = 0, float y = 0);` — stores a copy of `sheet` in `sheet_` (adds a reference for an owner; stays borrowed for a borrowed handle; empty stays empty). Doc `@param	sheet	The sheet containing the sprite's image. The sprite keeps a copy, so an owned sheet stays alive as long as the sprite.`
- S4 `virtual bool draw(Surface &dst) const;` — stays virtual. Same position math as today (`std::floor(x_ - offsetX_ + 0.5f)`, `std::floor(y_ - offsetY_ + 0.5f)`; `rect_` used only when `rect_.w > 0 && rect_.h > 0`, else the whole sheet, `nullptr` instead of `NULL`), then `return dst.blit(sheet_, pRect, &position);`. No `assert` and no direct `SDL_BlitSurface` call. Returns `false` with SDL's message when the sheet or `dst` is empty (F1). Doc: `@param	dst	The surface to draw on` and `@return	true on success, or false on failure (for example, when the sheet or dst is empty, as every Surface made before an SDL_Quit is afterwards); call SDL_GetError for the reason`.
- S5 private member `Surface sheet_; //!< The sheet containing the sprite's image` replaces `SDL_Surface *sheet_`. Copying a `Sprite` copies the `Surface` (adds a reference); the implicit copy operations are used (no user-declared copy/move members).
- S6 class doc of `Sprite` adds: the sprite keeps a copy of its sheet `Surface`, so an owned sheet lives as long as the sprite and its copies; a sprite made from a borrowed `Surface` keeps only a borrowed handle and draws nothing once SDL frees that sheet; after `SDL_Quit` the sheet reads as empty and `draw` returns false.
- S7 `AnimatedSprite();` — no group (`animations_` null), empty sheet; behavior as today.
- S8 `AnimatedSprite(Surface const &sheet, std::shared_ptr<AnimationGroup const> animations, float x = 0, float y = 0);` — `Sprite(sheet, SDL_Rect{0, 0, 0, 0}, 0, 0, x, y)`, `animations_(std::move(animations))`, keeps `assert(animations_ != nullptr);` then `updateImage();`. Doc: `@param	animations	The sprite's animations. The group is shared: the sprite keeps it alive, and other sprites may use it too.` (replaces the "does not assume ownership" `@note`; the "starts on the first frame" `@note` stays). A `std::shared_ptr<AnimationGroup>` converts implicitly.
- S9 `bool draw(Surface &dst) const override;` — returns `true` WITHOUT any SDL call when `rect_.w <= 0 || rect_.h <= 0` (no image: nothing to draw is success), else `return Sprite::draw(dst);`.
- S10 private member `std::shared_ptr<AnimationGroup const> animations_; //!< The animation group, shared with other sprites` replaces `AnimationGroup const *pAnimations_`; every use of `pAnimations_` becomes `animations_` with the same null checks and asserts (`assert(animations_ != nullptr)` where `assert(pAnimations_ != 0)` was). No `AnimationGroup const *` remains in `Sprite.h` or `Sprite.cpp`; `currentAnimation()` still returns `Animation const *` (a pointer into the group, not to a wrapped object).
- S11 the `advanceTime` comment `// The animation group is shared and not owned, so the frame list may have` / `// been replaced ...` is reworded to say the group is shared and whoever holds it non-const can change it, so the frame list may have been replaced with a shorter one; the clamp code is unchanged.
- S12 behavior to preserve exactly (existing tests cover it): `advanceTime` timing in every mode, including `MODE_ONCE` freezing at the start of the last frame and `MODE_PINGPONG` playing the end frame twice when it reverses, the `fmod` reduction and the zero-duration early return; `setTime`, `setFrame`, `playAnimation`, `service`; an `AnimatedSprite` with no group, no animations or no frames has an empty `rect_` and draws nothing; a plain `Sprite` with an empty `rect_` draws the whole sheet. `SpriteFactory` is unchanged (stays a stub). No `SDL_Surface *` remains in `include/Sdlx/Sprite.h` or `src/Sprite.cpp` (comments included).

### Required tests (minimum; more welcome). Suite names are fixed. Every test leaves SDL fully quit or never initialized; no test depends on another's order; each executable passes as one process (`--gtest_brief=1`).

[P1] `test/SdlxTest.cpp`, helpers and image loading:
- delete the whole `/* Helpers */` section: its banner, both `#pragma`/`#if` blocks and the two `HelpersTest` tests (their subjects are removed by H4). No other test is deleted.
- rewrite (same assertions, new types) every loader result: `SurfacePtr image(Sdlx::loadSurface(...))` → `Sdlx::Surface image = Sdlx::loadSurface(...);`, likewise `plain` and the `loadColorKeyedSurface` results; `image.get()`, `image.get()->w` and `at(image.get(), ...)` keep working. `SurfacePtr` stays for the raw helper surfaces (`source`, `dst`, `savePalettedBmp`).
- rewrite `LoadSurfaceTest.MissingFileReturnsNull` and `LoadColorKeyedSurfaceTest.MissingFileReturnsNull`: `SDL_ClearError();` then `Sdlx::Surface image = Sdlx::load...("this/file/does/not/exist.png"...);` → `EXPECT_FALSE(image); EXPECT_EQ(image.get(), nullptr); EXPECT_STRNE(SDL_GetError(), "");`.
- add `TEST(LoadSurfaceTest, ReturnsAnOwner)`: save a BMP (as `LoadsBmp` does) and load it → `ASSERT_TRUE(image) << SDL_GetError(); EXPECT_TRUE(image.owns()); EXPECT_EQ(image->refcount, 1);`.
- add `TEST(LoadColorKeyedSurfaceTest, ReturnsAnOwner)`: for a true-color BMP (`newSurface(2, 1, MAGENTA)` saved) and for a paletted BMP (`savePalettedBmp`) → each result `owns()` with `refcount == 1` (the converted copy is the only reference) and `hasColorKey()`.
- add at file scope (after the anonymous namespace) `static_assert(std::is_same_v<decltype(Sdlx::loadSurface("")), Sdlx::Surface>);` and the same for `Sdlx::loadColorKeyedSurface("", SDL_Color{0, 0, 0, 255})`; add `#include <type_traits>` and `#include <Sdlx/Surface.h>`.
- leave the `Sprite::draw` and `eventLoop` sections untouched in phase 1.

[P2] `test/AnimatedSpriteTest.cpp` (rewrites, same intent):
- includes add `<Sdlx/Surface.h>`, `<memory>`, `<type_traits>`, `<utility>`.
- fixture member `AnimationGroup group;` → `std::shared_ptr<AnimationGroup> group = std::make_shared<AnimationGroup>();`; every `group.x` → `group->x`; `AnimatedSprite sprite(nullptr, &group ...)` → `AnimatedSprite sprite(Sdlx::Surface{}, group ...)`. `AdvanceTimeCopesWithAFrameListThatBecameShorter` keeps changing `group->animations[LOOP].frames` after the sprite was made (the test's non-const pointer).
- `SpriteTest.ConstructorStoresArguments`: `Sdlx::Sprite sprite(Sdlx::Surface{}, SDL_Rect{1, 2, 3, 4}, 5, 6, 7.5f, 8.5f);`. `AnimatedSpriteEmptyGroupTest...`: `auto empty = std::make_shared<AnimationGroup>(); AnimatedSprite sprite(Sdlx::Surface{}, empty);`.
- add at file scope: `static_assert(!std::is_constructible_v<Sdlx::Sprite, SDL_Surface *>);`, `static_assert(std::is_constructible_v<Sdlx::Sprite, Sdlx::Surface const &, SDL_Rect const &>);`, `static_assert(!std::is_constructible_v<AnimatedSprite, Sdlx::Surface const &, AnimationGroup const *>);`, `static_assert(std::is_constructible_v<AnimatedSprite, Sdlx::Surface const &, std::shared_ptr<AnimationGroup>>);`, `static_assert(std::is_copy_constructible_v<AnimatedSprite>);`, `static_assert(std::is_same_v<decltype(std::declval<Sdlx::Sprite const &>().draw(std::declval<Sdlx::Surface &>())), bool>);`.

[P2] `test/SdlxTest.cpp`, `Sprite::draw` section (rewrites, same intent):
- fixture `SpriteDrawTest` members become `Sdlx::Surface sheet;` and `Sdlx::Surface dst;`; `SetUp`: `sheet = Sdlx::Surface(newSurface(8, 8, RED)); ASSERT_TRUE(sheet); fill(sheet.get(), SDL_Rect{4, 0, 4, 8}, GREEN); dst = Sdlx::Surface(newSurface(32, 32, BLACK)); ASSERT_TRUE(dst);`. Constructors take `sheet`; `sprite.draw(dst->get())` → `EXPECT_TRUE(sprite.draw(dst));` (also through `base`); `at(dst->get(), ...)` → `at(dst.get(), ...)`; `SurfacePtr other(newSurface(32, 32, BLACK));` → `Sdlx::Surface other(newSurface(32, 32, BLACK));` with `EXPECT_TRUE(up.draw(other))` / `down.draw(other)` and `at(other.get(), ...)`; local groups become `auto group = std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>();` (`group->images...`), passed as `group`. Every pixel assertion stays.

[P2] `test/SdlxTest.cpp`, new section `/* Sprite lifetimes */` between the `Sprite::draw` and `eventLoop` sections: fixture `class SpriteLifetime : public ::testing::Test` (anonymous namespace; `TearDown() override { SDL_Quit(); }`; no `SetUp`; no video), at least 10 `TEST_F(SpriteLifetime, ...)` tests, using the file's helpers (`newSurface`, `fill`, `at`, `TempFile`, `SurfacePtr`, colors) and, for the group, an 8x8 sheet with a RED left half and GREEN right half, images `{SDL_Rect{0, 0, 4, 8}, 0, 0}` (red) and `{SDL_Rect{4, 0, 4, 8}, 0, 0}` (green), one `MODE_LOOP` animation with frames `{{0, 1.0f}, {1, 1.0f}}`:
- `SpriteKeepsItsSheetAlive`: owner `sheet` (8x8 RED); `SDL_Surface *raw = sheet.get();` `Sdlx::Surface watch = Sdlx::Surface::borrow(raw);` in a scope: `Sdlx::Sprite sprite(sheet);` → `raw->refcount == 2`; `sheet.reset();` → `raw->refcount == 1`, `watch` true; a 16x16 BLACK `dst` → `EXPECT_TRUE(sprite.draw(dst))`, `at(dst.get(), 0, 0) == RED`. After the scope → `EXPECT_FALSE(watch)` (SDL freed the sheet with the sprite's reference).
- `CopiesOfASpriteShareTheSheet`: `Sdlx::Sprite a(sheet);` → refcount 2; `Sdlx::Sprite b = a;` → 3; `Sdlx::Sprite c; c = a;` → 4; `b` and `c` going (inner scope) → 2.
- `SpriteFromABorrowedSheetDoesNotKeepItAlive`: owner `sheet`; `Sdlx::Sprite sprite(Sdlx::Surface::borrow(sheet.get()));` (hold the borrow in a named variable first) → `sheet->refcount == 1`; draw on `dst1` → true, RED at (0, 0); `sheet.reset();` then on a fresh 16x16 BLACK `dst2`: `SDL_ClearError(); EXPECT_FALSE(sprite.draw(dst2)); EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");` and `at(dst2.get(), 0, 0) == BLACK`.
- `SpriteDrawsNothingAfterQuit`: owner `sheet`; `Sdlx::Sprite sprite(sheet, SDL_Rect{0, 0, 4, 8});` `sheet.reset();` `SDL_Quit();` then a NEW 16x16 BLACK `dst` (made after the quit, so it is in the new session; `ASSERT_TRUE(dst)`) → `EXPECT_FALSE(sprite.draw(dst))`, message `Parameter 'src' is invalid`, BLACK at (0, 0). The sprite's destructor then frees its reference (must not crash).
- `EmptySurfacesFailToDraw`: `Sdlx::Sprite empty;` → `EXPECT_FALSE(empty.draw(dst))` with `Parameter 'src' is invalid`; `Sdlx::Sprite sprite(sheet);` and `Sdlx::Surface none;` → `EXPECT_FALSE(sprite.draw(none))` with `Parameter 'dst' is invalid`.
- `AnimatedSpriteKeepsItsGroupAlive`: `auto group = std::make_shared<AnimationGroup>(...)`; `std::weak_ptr<Sdlx::AnimatedSprite::AnimationGroup const> watch = group;` in a scope: `Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);` `group.reset();` → `EXPECT_FALSE(watch.expired())`; `sprite.advanceTime(1.0f)` → `getFrame() == 1`; draw on a 32x32 BLACK `dst` → true, GREEN at (4, 4). After the scope → `EXPECT_TRUE(watch.expired())`.
- `CopiesOfAnAnimatedSpriteShareTheGroup`: `watch.use_count()` is 2 with `group` and `a`, 3 after `Sdlx::AnimatedSprite b = a;`; `a.advanceTime(1.0f)` → `a.getFrame() == 1`, `b.getFrame() == 0` (copies animate independently); `sheet->refcount` counts both sprites (3 with `sheet`).
- `AnimatedSpriteKeepsItsSheetAlive`: `Sdlx::AnimatedSprite sprite(sheet, group, 4.0f, 4.0f);` → refcount 2; `sheet.reset();` → draw true, RED at (4, 4).
- `AnimatedSpriteDrawsNothingAfterQuit`: sprite as above; `sheet.reset(); SDL_Quit();` a new 32x32 BLACK `dst` → `EXPECT_FALSE(sprite.draw(dst))` with `Parameter 'src' is invalid`, BLACK at (4, 4); `sprite.advanceTime(1.0f)` → `getFrame() == 1` (the group is plain C++ data and still works).
- `AnimatedSpriteWithoutAnImageMakesNoSdlCall`: `Sdlx::AnimatedSprite sprite(Sdlx::Surface{}, std::make_shared<Sdlx::AnimatedSprite::AnimationGroup>());` (named group variable allowed) and a 16x16 `dst`: `SDL_SetError("unchanged"); EXPECT_TRUE(sprite.draw(dst)); EXPECT_STREQ(SDL_GetError(), "unchanged");`.
- `LoadedSheetLivesWithItsSprite`: save a 2x1 BMP (`SurfacePtr source(newSurface(2, 1, MAGENTA)); fill(source.get(), SDL_Rect{1, 0, 1, 1}, RED);` to `TempFile file("sdlx_test_sprite_sheet.bmp")`); `Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});` (`ASSERT_TRUE(image)`); `Sdlx::Sprite sprite(image);` `image.reset();` a 2x1 BLUE `dst` → draw true, `at(dst.get(), 0, 0) == BLUE` (key transparent), `at(dst.get(), 1, 0) == RED`.
- includes as needed: `<Sdlx/Surface.h>` (already added in phase 1), `<memory>` (present).

### Required documentation [P2] (verbatim; apply exactly, change nothing else in these files)
Each block is fenced with four backticks; fence lines are not part of the text; single backticks inside are literal Markdown code-span backticks; every space inside a block is significant. Locate edits by their quoted anchor text, not by line number. Never run a formatter on these files. The files have CRLF line endings in the working tree (git normalizes them); keep each file's existing line endings. Expected results (LF-normalized, computed on a replica at seeding): `tr -d '\r' < README.md | wc -l` 138 (from 139), `CLAUDE.md` 60 (from 61), `DEVELOPMENT.md` 534 (from 533); `tr -d '\r' < <file> | md5sum` → README.md `57e33766d58e4ea8f6b76e3dd580ad56`, CLAUDE.md `7f455c589703ea1e9b9430ae7846697c`, DEVELOPMENT.md `83a273998f18db9b25c64686e933133e` (valid only if nothing else changed these files since the starting commit).

DOC-R1 — `README.md` § Status: replace the ONE line `- Image loading, with optional color keying (`loadSurface`, `loadColorKeyedSurface`), via SDL3_image.` with block R1 (one line).
````text
- Image loading into a `Surface`, with optional color keying (`loadSurface`, `loadColorKeyedSurface`), via SDL3_image.
````

DOC-R2 — `README.md` § Status: replace the ONE line `- 2D sprites and time-based sprite animation (`Sprite`, `AnimatedSprite`) that blit from a sheet surface.` with block R2 (two lines).
````text
- 2D sprites and time-based sprite animation (`Sprite`, `AnimatedSprite`) that blit from a sheet `Surface`. A sprite
  keeps its sheet alive, and an `AnimatedSprite` shares its animation group through a `std::shared_ptr`.
````

DOC-R3 — `README.md`: delete the three lines that start at the line `The load functions still return a plain `SDL_Surface *`. Wrap it in a `Surface` to have it freed for you:` — that line, the next line `` `Sdlx::Surface image(Sdlx::loadSurface("image.png"));`. `` and the blank line after it. The blank line BEFORE the deleted paragraph stays, so the Status list is followed by exactly one blank line and then the line starting `Keep a `Library` or a `Subsystem` alive`.

DOC-R4 — `README.md` § Example (inside the ```` ```cpp ```` fence): replace the four lines from `SDL_Surface *sheet = Sdlx::loadColorKeyedSurface("sprites.png", SDL_Color{255, 0, 255, 255});` through `sprite.draw(screenSurface);` with block R4 (five lines). The `#include` lines and the fences stay.
````text
Sdlx::Surface sheet = Sdlx::loadColorKeyedSurface("sprites.png", SDL_Color{255, 0, 255, 255});
Sdlx::Sprite sprite(sheet, SDL_Rect{0, 0, 32, 32}, 16, 16, 100.0f, 100.0f);
// ...
Sdlx::Surface screen = window.getSurface(); // window is an Sdlx::Window
sprite.draw(screen);
````

DOC-C1 — `CLAUDE.md` § Things that aren't obvious: replace the ONE line starting `- **Ownership:** `Sprite` does not own its sheet surface` with block C1 (one line). Every `CLAUDE.md` bullet is one unwrapped line.
````text
- **Helpers return and hold wrappers:** `loadSurface` and `loadColorKeyedSurface` return a `Surface` that owns the only reference to the image (empty on failure; call `SDL_GetError`). `Sprite` keeps a copy of its sheet `Surface`, which adds a reference, so the sheet lives as long as the sprite; a sprite made from a borrowed `Surface` keeps only a borrowed handle. `draw` takes the destination as a `Surface &` and returns `false` without blitting when either surface is empty, as a sheet is after `SDL_Quit`. `AnimatedSprite` shares its `AnimationGroup` as a `std::shared_ptr<AnimationGroup const>`, so the group lives as long as its last sprite; whoever keeps a non-const pointer can still change it, which is why `advanceTime` copes with a frame list that became shorter. There are no `makeColor` or `makeRect` helpers: use `SDL_Color{r, g, b, 255}` and `SDL_Rect{x, y, w, h}`.
````

DOC-C2 — `CLAUDE.md` § Things that aren't obvious: delete the ONE line starting `- **`makeColor` and `makeRect` are deprecated.**`. Nothing replaces it (DOC-C1 carries the guidance).

DOC-D1 — `DEVELOPMENT.md` § Architecture: replace the two lines `- **Helpers** (`Sdlx.h`): image loading through SDL3_image, and a simple event loop.` and `- **Sprites** (`Sprite.h`): sprites drawn from a sheet surface, and time-based sprite animation.` with block D1 (three lines).
````text
- **Helpers** (`Sdlx.h`): image loading through SDL3_image, which returns a `Surface`, and a simple event loop.
- **Sprites** (`Sprite.h`): sprites drawn from a sheet `Surface`, which a sprite keeps alive, and time-based sprite
  animation over an animation group that sprites share through a `std::shared_ptr`.
````

## Constraints
- files this milestone may change (outside `implementation-artifacts/`): phase 1 — `include/Sdlx/Sdlx.h`, `src/Sdlx.cpp`, `test/SdlxTest.cpp` (helpers and image-loading sections, includes, file-scope `static_assert`s only); phase 2 — `include/Sdlx/Sprite.h`, `src/Sprite.cpp`, `test/AnimatedSpriteTest.cpp`, `test/SdlxTest.cpp` (the `Sprite::draw` section, the new `Sprite lifetimes` section, includes), `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` (only the DOC blocks), and `include/Sdlx/Sdlx.h`/`src/Sdlx.cpp` only for a fix a phase-2 gate exposes (recorded as a deviation). Nothing else: not `CMakeLists.txt`, `test/CMakeLists.txt`, `include/Sdlx/Surface.h` or any other header/source/test, `docs/`, `tools/`, `CMakePresets.json`, `.github/`, `Doxyfile.in`, `cmake/`.
- API names, signatures and behavior exactly as in § Required API contract; private helpers are allowed. A contract item found wrong or unsatisfiable (SDL behaves differently from a fact above, a required test cannot pass for a reason unrelated to the change) is a brief defect: report it (`status: fail` with the evidence), never work around it. An SDL behavior that contradicts the design reference or a fact above is a finding: stop and report it.
- every existing test keeps working (no test weakened or deleted except the two `HelpersTest` tests; tests of changed APIs rewritten to the new types with the same intent), in every test executable.
- the Windows gate passes at the end of every phase; both gates pass at the end of the milestone. Warnings are errors on MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`; every public header compiles on its own.
- committed tests never initialize video with a real driver and create no window or renderer.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns (exactly one pre-existing longer line remains; `README.md` likewise keeps its one). `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-10 are merged on this branch: the tools work as documented; `Surface.h` (share/borrow/owns, session check) is as described; the baseline is green (897 tests pass on Windows and in WSL at the starting commit), so a gate failure is a regression from this milestone's changes.
- The pinned SDL is built with default parameter checks on (`CHECK_PARAM(invalid)` is `if (invalid)`), so the error messages quoted in F1 and F3 are exact.
- SDL3_image's BMP loader and the `Surface` adopting constructor work without `SDL_Init` (the existing loader tests already run without it).
- planner decisions (see § Design): `draw(Surface &)` returning `bool` without the `assert`; `[[nodiscard]]` loaders; no new accessors; the `SpriteLifetime` suite lives in `test/SdlxTest.cpp` (no new test file); the two `HelpersTest` tests are deleted with their subjects.

## Out of scope
- `SpriteFactory` (stays a stub, still returns raw `Sprite *`/`AnimatedSprite *` — Sdlx objects, not SDL objects) and `eventLoop` (Milestone 17).
- making `Sprite`/`AnimatedSprite` movable, adding accessors or setters for the sheet or group, drawing sprites with a `Renderer`/`Texture`, new loader overloads (`IOStream`, Milestone 15), SDL_image beyond `IMG_Load`.
- changing `Surface`, the kernel, the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; coverage gates; `docs/sdl-exclusions.txt`; releases; pushing.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Loaders return the wrapper
cmd: grep -Eq 'Surface +loadSurface\(' include/Sdlx/Sdlx.h && grep -Eq 'Surface +loadColorKeyedSurface\(' include/Sdlx/Sdlx.h
expect: exit 0
# Deprecated helpers are gone
cmd: ! grep -Eq 'makeColor|makeRect' include/Sdlx/Sdlx.h src/Sdlx.cpp test/SdlxTest.cpp
expect: exit 0
# Sprite lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^SpriteLifetime' --no-tests=error
expect: exit 0
# At least ten Sprite lifetime tests
cmd: ctest --test-dir build -C Release -N -R '^SpriteLifetime\.' | tail -n 1 | awk '{print ($3 >= 10) ? "ok" : "too few: " $3}'
expect: ok
# The new loader tests exist
cmd: ctest --test-dir build -C Release -N -R '^(LoadSurfaceTest|LoadColorKeyedSurfaceTest)\.ReturnsAnOwner$' | tail -n 1
expect: Total Tests: 2
# The deleted helper tests are gone
cmd: ctest --test-dir build -C Release -N -R '^HelpersTest\.' | tail -n 1
expect: Total Tests: 0
# Sprite holds its sheet and group as wrappers
cmd: grep -Eq 'Surface +sheet_;' include/Sdlx/Sprite.h && grep -q 'std::shared_ptr<AnimationGroup const> animations_;' include/Sdlx/Sprite.h && grep -Eq 'std::shared_ptr<AnimationGroup const> +animations,' include/Sdlx/Sprite.h
expect: exit 0
# draw takes the wrapper, returns bool and stays virtual
cmd: grep -q 'virtual bool draw(Surface &dst) const;' include/Sdlx/Sprite.h && grep -q 'bool draw(Surface &dst) const override;' include/Sdlx/Sprite.h
expect: exit 0
# No raw surface or group pointers remain in the helper layer
cmd: ! grep -q 'SDL_Surface \*' include/Sdlx/Sdlx.h src/Sdlx.cpp include/Sdlx/Sprite.h src/Sprite.cpp && ! grep -q 'AnimationGroup const \*' include/Sdlx/Sprite.h src/Sprite.cpp && ! grep -q 'pAnimations_' include/Sdlx/Sprite.h src/Sprite.cpp
expect: exit 0
# Sprites reach SDL through the Surface wrapper
cmd: ! grep -q 'SDL_BlitSurface' src/Sprite.cpp
expect: exit 0
# Both test executables pass as one process
cmd: build/test/Release/Sdlx_SdlxTest.exe --gtest_brief=1 > /dev/null && build/test/Release/Sdlx_AnimatedSpriteTest.exe --gtest_brief=1 > /dev/null
expect: exit 0
# The test count did not drop
cmd: ctest --test-dir build -C Release -N | tail -n 1 | awk '{print ($3 >= 907) ? "ok" : "too few: " $3}'
expect: ok
# The reversed rule is gone from CLAUDE.md
cmd: ! grep -q 'does not own its sheet surface' CLAUDE.md
expect: exit 0
# Documentation updated
cmd: grep -q 'Helpers return and hold wrappers' CLAUDE.md && ! grep -q 'are deprecated.\*\*' CLAUDE.md && ! grep -q 'still return a plain' README.md && grep -q 'Sdlx::Surface sheet = Sdlx::loadColorKeyedSurface' README.md && grep -q 'which returns a `Surface`' DEVELOPMENT.md
expect: exit 0
# Documentation line counts
cmd: echo $(for f in README.md CLAUDE.md DEVELOPMENT.md; do tr -d '\r' < $f | wc -l; done)
expect: 138 60 534
# Documentation is byte-exact
cmd: echo $(for f in README.md CLAUDE.md DEVELOPMENT.md; do tr -d '\r' < $f | md5sum | cut -c1-32; done)
expect: 57e33766d58e4ea8f6b76e3dd580ad56 7f455c589703ea1e9b9430ae7846697c 83a273998f18db9b25c64686e933133e
# Documentation lines stay within 120 columns
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# No existing test was removed except the two helper tests
cmd: for f in test/SdlxTest.cpp test/AnimatedSpriteTest.cpp; do comm -23 <(git show 0bc4345f2ada74e69a0590e43fc4ea00601290fd:$f | grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' | sort) <(grep -oE '^TEST(_F)?\([A-Za-z0-9_]+, *[A-Za-z0-9_]+\)' $f | sort); done | grep -vxE 'TEST\(HelpersTest, (MakeRectSetsFields|MakeColorSetsFieldsAndIsOpaque)\)' | wc -l
expect: 0
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only 0bc4345f2ada74e69a0590e43fc4ea00601290fd HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/Sdlx\.h|src/Sdlx\.cpp|include/Sdlx/Sprite\.h|src/Sprite\.cpp|test/SdlxTest\.cpp|test/AnimatedSpriteTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
