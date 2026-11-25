# implementation-m7 — Brief

## Goal
Milestone 7 (Retrofit Surface and Palette, design reference item 1.3 part 1 of 5) of the Sdlx implementation project: bring `Surface`, `Surface::Lock` and `Palette` into line with the handle forms and the lifetime model. `Surface` gains `share(raw)`, `borrow(raw)` and `owns()`; a borrowed `Surface` observes its surface and never touches its reference count; an owning `Surface` records the SDL session, so after `SDL_Quit` `get()` returns `nullptr` while the destructor still frees the surface; `Surface::Lock` holds a copy (share) of its `Surface`; `addAlternateImage` takes a `Surface const &`; a new constructor copies caller pixels into a surface SDL owns; no `Surface` function takes or returns a raw `SDL_Palette *` or raw image `SDL_Surface *` any more. `Palette` is checked against the same rules and changed only where it falls short. Why: no lifetime between a `Surface` and SDL is enforced today — a `Surface` used after `SDL_Quit` reads freed memory, a window's surface cannot be wrapped safely, and a `Lock` dangles if its `Surface` is reset.

## Context

### Repository
- product: Sdlx, a C++17 static library wrapping SDL3 (namespace `Sdlx`). Primary checkout: `C:/Users/John/Projects/Sdlx` (Git Bash `/c/Users/John/Projects/Sdlx`; WSL `/mnt/c/Users/John/Projects/Sdlx`).
- working branch: `milestone/7-retrofit-surface`, starting commit `7e3817ca7cf2e246f870297ca1fb0504e4a759c7`. Integration branch `develop`; remote default `master`. Nothing is pushed.
- layout: `include/Sdlx/*.h` public headers (29, incl. `Lifetime.h`, `Memory.h`, `Properties.h`, `Library.h`, `Subsystem.h`); `src/*.cpp` (one per header); `test/*.cpp` (each file becomes its own executable `Sdlx_<filename>`; `test/CMakeLists.txt` globs `*.cpp` WITHOUT `CONFIGURE_DEPENDS` and is NOT edited); `tools/` (`build-and-test.sh`, `check-linux.sh`, `SdlCoverage.cmake`); `docs/` (design reference, `sdl-exclusions.txt`); `implementation-artifacts/` (pipeline artifacts); `CMakeLists.txt`; `CMakePresets.json`; `CLAUDE.md`; `DEVELOPMENT.md`; `README.md`.
- this milestone adds NO file. All tests go into the existing `test/SurfaceTest.cpp`, `test/PaletteTest.cpp` and `test/LifetimeTest.cpp` (a new `test/*.cpp` would not be seen by an already-configured tree, because nothing in this milestone edits `CMakeLists.txt`). `CMakeLists.txt` is NOT changed.
- at the start: `ctest --test-dir build -C Release -N` reports `Total Tests: 733`; none match `^SurfaceLifetime`, `^PaletteLifetime` or `^LifetimeSdlBehaviorSurface`. The primary `build/` is configured with preset `ci` (Visual Studio 17 2022, `Sdlx_WARNINGS_AS_ERRORS=ON`, header verification on).
- files and their state at the starting commit (line numbers read at `7e3817c`; every edit shifts them — locate by the quoted text, not the number):
  - `include/Sdlx/Surface.h` (664 lines): includes `"Palette.h"`, `"Properties.h"`, `<SDL3/SDL.h>`, `<vector>`. One private member `SDL_Surface *surface_ = nullptr;`. Inline wrappers call SDL with `surface_` directly. `Surface::Lock` is defined INSIDE `class Surface` (line ~629) and holds `SDL_Surface *surface_; bool locked_;`. Functions this milestone changes: `bool setPalette(SDL_Palette *palette)` (~255, removed), `bool addAlternateImage(SDL_Surface *image)` (~276), `std::vector<SDL_Surface *> getImages() const;` (~298), `[[nodiscard]] Surface converted(SDL_PixelFormat format, SDL_Palette *palette, SDL_Colorspace colorspace, Properties const &props) const` (~561).
  - `src/Surface.cpp` (101 lines): copy/move assignment, `release`, `reset`, `swap`, `operator->`, `getImages`, `Lock::Lock`, `Lock::~Lock`.
  - `include/Sdlx/Palette.h` (168 lines), `src/Palette.cpp` (125 lines): `Palette` reads `palette_` directly in `size()`, `colors()`, `getColor`, `setColors`, `clone`, `operator->`.
  - `test/SurfaceTest.cpp` (1249 lines): only plain `TEST(SurfaceTest, ...)`; never calls `SDL_Init` or `SDL_Quit`. Helpers in an anonymous namespace: `newSurface()` (4x4 RGBA32), `newTrackedSurface()` (adds `++s->refcount` so the test can watch the wrapper's reference), `newSurfaceThatMustBeLocked()` (line ~411: `SDL_SetSurfaceRLE(s, true)` then one `SDL_BlitSurface` to encode it), `isLocked(Surface const &)`, `pixelAt`, `isColor`, `isGreen`, `paint`, `newOpaqueCopySurface`, class `TempFile`.
  - `test/PaletteTest.cpp` (450 lines): plain `TEST(PaletteTest, ...)`; uses `Surface`, `Texture` with a software renderer.
  - `test/LifetimeTest.cpp`: kernel tests; fixtures `LifetimeSession`, `LifetimeObjectState`, `LifetimeSubsystemHold`, `LifetimeShare`, `LifetimeSdlBehavior*` (e.g. `LifetimeSdlBehaviorRender`); uses `namespace kernel = Sdlx::detail;` style (read the file).
- other users of `Surface` (unchanged by this milestone, must keep compiling): `Cursor.h` (`Cursor(Surface const &, int, int)`), `Window.h` (`setIcon`, `setShape`; `getSurface()` still returns `SDL_Surface *` — Milestone 8), `Renderer.h` (`Renderer(Surface const &)`, `createTexture(Surface const &)`, `readPixels` returns `Surface(SDL_RenderReadPixels(...))`), `Texture.h` (`Texture(SDL_Renderer *, Surface const &)`). All use only `surface.get()` and the adopting constructor. No `src/` or `include/` file calls `getImages`, `addAlternateImage`, `setPalette(SDL_Palette *)` or `converted(..., SDL_Palette *, ...)` (checked at seeding with `grep -rn`); only `test/SurfaceTest.cpp` does.
- private include path `include/Sdlx` (library sources: `#include "Surface.h"`); public include path `include` (tests: `#include <Sdlx/Surface.h>`). Public headers include sibling headers by bare name (`#include "Lifetime.h"`).

### Commands (Git Bash, from a checkout or worktree root)
- Windows gate: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh [<build-dir>]` — configures the tree with preset `ci` only if its cache lacks the CI settings, builds Release (warnings as errors), builds `Sdlx_verify_interface_header_sets` (every public header compiles on its own), runs every test with `ctest --output-on-failure --no-tests=error`. Exit 0 only if all pass. Default build dir: the checkout's `build/`.
- Linux gate: `bash tools/check-linux.sh` — builds and tests the checkout containing the script inside WSL distro `Ubuntu` (preset `ci-linux`, headless, g++ 11.4 with `-Wall -Wextra -Wpedantic` as errors; build tree `~/sdlx-wsl/build/<checkout name>-<hash>`, dependency cache `~/sdlx-wsl/deps`, offline once cached). Exit 0 only if build, header verification and tests pass.
- GATE RULE (supervisor and workers): every run of `tools/build-and-test.sh` or `tools/check-linux.sh` runs in the FOREGROUND — never `run_in_background` — and no two builds ever run at the same time (finish one, then start the next; the Windows and Linux gates one after the other). Claude Code kills idle background shells under host memory pressure, which has killed gate runs in milestones 1 and 3.
- worker build tree (a worktree has no build tree). Full form: `MSBUILDDISABLENODEREUSE=1 bash tools/build-and-test.sh C:/Users/John/sb/m7-<step id>` (reuses the primary checkout's `build/_deps` sources, no network; compiles SDL3 from source — minutes — then all tests). Targeted form, cheaper, run from the worktree root:
  ```sh
  B=C:/Users/John/sb/m7-<step id>
  D=C:/Users/John/Projects/Sdlx/build/_deps
  cmake --preset ci -B "$B" -DFETCHCONTENT_SOURCE_DIR_SDL3=$D/sdl3-src -DFETCHCONTENT_SOURCE_DIR_SDL3_IMAGE=$D/sdl3_image-src -DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=$D/googletest-src
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target <Sdlx_SurfaceTest | Sdlx_PaletteTest | Sdlx_LifetimeTest>
  MSBUILDDISABLENODEREUSE=1 cmake --build "$B" --config Release --parallel 8 --target Sdlx_verify_interface_header_sets
  ctest --test-dir "$B" -C Release -R '<^Surface | ^Palette | ^Lifetime>' --output-on-failure --no-tests=error
  "$B/test/Release/Sdlx_<Name>Test.exe" --gtest_brief=1
  ```
  `cmake --preset` must run with the worktree root as current directory. An existing tree is reused by re-running only the build/test lines. Finish with the full form (all tests) before reporting `pass`: `Surface.h` is included by `Texture.h`, `Renderer.h`, `Window.h` and `Cursor.h`, so every test executable recompiles against it.
- one test: `ctest --test-dir <tree> -C Release -R '^Suite\.Name$'`, or `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_filter=Suite.Name`.
- whole executable as ONE process (its tests share one process; this must also pass): `<tree>/test/Release/Sdlx_<Name>Test.exe --gtest_brief=1`.
- clang-format (Microsoft style, 120 columns, `.clang-format`) is not on PATH; optional, C++ files only: `"/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/x64/bin/clang-format.exe" -i <file>`. Never run it (or any formatter) on Markdown or CMake files.
- Doxygen 1.18.0 is on PATH; not a gate, but every new or changed declaration in a public header must be documented (zero warnings is a project rule CI checks at project end).

### Host environment
- Windows 11, Git Bash; 16 cores, 15.7 GB RAM (often ~5 GB free); WSL2 `Ubuntu` 22.04 with ~7 GB. `core.autocrlf=true` (working-tree text files may be CRLF; git normalizes on commit); `.gitattributes` forces LF only for `*.sh`.
- memory hazard: two compile-heavy processes at once (two builds, a build and a gate, the Windows and WSL gates overlapping) exhausted memory in milestones 1 and 3, and Claude Code killed the run including background shells. At most one compile-heavy process on the machine at a time; `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- worker worktrees: `C:/Users/John/Projects/worktrees/implementation-m7-<step id>`; worker build trees: `C:/Users/John/sb/m7-<step id>` (short path outside the worktree; a long path breaks the SDL3_image clone). Never write under the primary checkout's `build/` from a worker.

### Conventions (from CLAUDE.md and the project plan, restated: workers do not see them)
- file convention: class `X` lives in `include/Sdlx/X.h`, `src/X.cpp`, `test/XTest.cpp`.
- every public header compiles on its own (`Sdlx_verify_interface_header_sets`): it includes everything it uses. `Surface.h` adds `#include "Lifetime.h"`, `<cstdint>` and `<memory>` (it keeps `"Palette.h"`, `"Properties.h"`, `<SDL3/SDL.h>`, `<vector>`). `Surface.h` must not contain the text `SDL_PropertiesID` (a Milestone 6 check; `Lifetime.h` may).
- warnings: MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with warnings as errors on both gates (unused parameters/variables, sign compares, shadowing, missing field initializers, a stray `;` at namespace scope, and an ignored `[[nodiscard]]` result all fail the build — tests that call `Surface::share`, `Surface::borrow`, `clone`, `lock` etc. keep the result in a variable). C++17, no extensions.
- layout: `#pragma once`; Microsoft brace style (braces on their own lines), 4-space indent, access specifiers indented 2 (`  public:`), 120 columns. Keep the look of the existing `Surface.h`/`Surface.cpp`.
- naming: types PascalCase; functions and member functions camelCase; member variables camelCase with `_` suffix (`surface_`, `session_`, `state_`), never `m_`; file-scope variables `g_` prefix; function- and class-scope statics `s_` prefix; `constexpr` constants (incl. a `static constexpr` member such as `COPY_PIXELS`), macros and enum values UPPER_SNAKE_CASE; a runtime `const` follows the variable rules.
- Doxygen: every declaration in a public header gets a `//!` comment; every parameter `@param` (style `//! @param<TAB>name<TAB>description`), return values `@return` where the existing style uses them; private members documented with `//!<` or `//`-style as the file already does. `@warning` only for rules that cannot be enforced: raw pointers from `get()`/`release()`/the adopting constructor/`share`/`borrow`, pixel pointers kept after a lock ends, memory SDL keeps by pointer (the borrowing pixel constructor), use from several threads, sharing a window's surface.
- errors: no exceptions cross the API. A failed constructor or factory leaves an empty object; functions return SDL's `bool` or a sentinel/default; the reason is in `SDL_GetError()`. Allocation failure (`std::bad_alloc` caught inside) → `SDL_OutOfMemory()` + sentinel.
- returned memory: short lists as `std::vector`; never a raw pointer the caller frees.
- standard owner members: `explicit` adopting constructor from the raw handle, `get()`, `release()`, `reset()`, `swap()` (+ friend `swap`), `explicit operator bool`, no implicit conversion to the raw handle; `static X borrow(raw)` with `owns()`; `static X share(raw)` on classes that share SDL's count. A getter that would return a raw handle to a wrapped object returns a wrapper. No wrapper stores a raw pointer to another wrapped object. Raw pointers to wrapped objects appear in the public API only as the adopting constructor, `share`, `borrow`, `get()`, `release()`, `reset(raw)`.
- kernel rule 8: every member function reaches SDL through `get()`. The ONE deliberate exception in this milestone: releasing an owning `Surface`'s reference (`SDL_DestroySurface` in the destructor, `reset`, `release`, assignments) uses the stored pointer even after `SDL_Quit` (fact S2) — say so in a code comment.
- SDL3 only; never SDL 1.2/2 names.
- tests: headless, no shown window, no hardware; `GTEST_SKIP` when a capability is missing. Lifetime tests live in fixture suites named `<Class>Lifetime...` whose `TearDown` calls `SDL_Quit()`, so each executable also passes as one process. `TEST` and `TEST_F` cannot share a suite name. No existing test is weakened or deleted; a test whose subject's API changed is rewritten to the new API (same assertions, new types).
- test safety after `SDL_Quit` (fact S2): on a surface created before `SDL_Quit`, a test may afterwards read plain fields (`raw->refcount`, `raw->w`, `raw->flags`) and call `SDL_DestroySurface(raw)`, but NO other SDL function (`SDL_MapSurfaceRGB`, `SDL_ReadSurfacePixel`, blits, fills, `SDL_LockSurface` — they read the freed format cache). Through the wrappers this is automatic: a stale `Surface`'s `get()` is `nullptr`.
- tracked-surface idiom (already used by `test/SurfaceTest.cpp`): take a raw surface with an extra reference (`newTrackedSurface()`, or `++raw->refcount`), hand one reference to the wrapper, and check `raw->refcount` to see what the wrapper did; finally `SDL_DestroySurface(raw)` the test's own reference.
- C++ trap: `Surface s(Surface());` is a function declaration (most vexing parse); use braces or a named variable.

### Kernel API used (`include/Sdlx/Lifetime.h`, namespace `Sdlx::detail`; read the file for exact code; it is NOT changed)
- `std::uint64_t currentSession() noexcept` — the current SDL session number, installing the session marker on SDL's global properties if needed (works with no subsystem initialized); 0 on failure (`SDL_GetError` set). The number changes exactly when `SDL_Quit` destroys the global properties.
- `bool isCurrentSession(std::uint64_t session) noexcept` — true if `session` is nonzero and current; no SDL call; one atomic load.
- `std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept` — the one state block of an SDL object, created on first use under the pointer property `Sdlx.lifetime.state` of the object's properties; `nullptr` on failure (a 0 or stale ID fails). `ObjectState::alive()` is false once those properties are destroyed (by any path, including `SDL_Quit`'s final sweep) or once the session changed.
- `Memory.h`: `template <typename T, typename Count, typename Convert> auto takeArray(T *items, Count const &count, Convert convert) noexcept` — converts each element of an SDL-allocated array with `convert(items[i])` into a `std::vector`, frees the array with `SDL_free`; empty on `nullptr`, non-positive count, or `std::bad_alloc` (calls `SDL_OutOfMemory`). `Convert` must not throw anything but `std::bad_alloc`. Use it in `Surface.cpp` only (`#include "Memory.h"`).

### SDL facts (SDL `release-3.4.20`, sources under `C:/Users/John/Projects/Sdlx/build/_deps/sdl3-src/`; line numbers are of that pinned source, read at seeding — re-verify there, do not trust them)
- S1 Format cache: `SDL_InitializeSurface` sets the internal `surface->fmt = SDL_GetPixelFormatDetails(format)` (`src/video/SDL_surface.c` 153), a pointer into SDL's format-details cache. `SDL_Quit` (`src/SDL.c` 705-746) calls `SDL_QuitPixelFormatDetails()` (730; `src/video/SDL_pixels.c` 815-822), which destroys that cache, then `SDL_QuitProperties()` (741). Surfaces themselves are plain heap objects that `SDL_Quit` does not free. So after `SDL_Quit` every surface made before it has a dangling `fmt`: any SDL call that maps, reads, writes, fills, blits, converts or saves it is a use-after-free. After a new `SDL_Init` the cache is rebuilt, but the old pointer still dangles. This holds even if `SDL_Init` was never called (the cache is created lazily and freed by `SDL_Quit`).
- S2 Destroy after `SDL_Quit` is safe, RLE included (confirmed at seeding — the design reference §6 risk 3 open point): `SDL_DestroySurface` (`src/video/SDL_surface.c` 3069-3112) does, in order: `SDL_SurfaceValid` (magic check, 46-49); return if the internal flag `SDL_INTERNAL_SURFACE_DONTFREE` is set (3074-3076); `--refcount`, return if > 0 (3077); `SDL_RemoveSurfaceAlternateImages` (592-606: `SDL_DestroySurface` on each image, same path); `SDL_DestroyProperties(surface->props)` (a stale ID: `src/SDL_properties.c` 812-824 looks it up; with SDL quit the table is NULL and `SDL_FindInHashTable` (`src/SDL_hashtable.c` 339-346) returns false after setting the error "Parameter 'table' is invalid" — harmless, but it overwrites `SDL_GetError`); `SDL_InvalidateMap(&surface->map)` (`src/video/SDL_pixels.c` 1603-1617: NULLs pointers, frees the map's own `table` and `palette_map` hash table, `src/SDL_hashtable.c` 453-463); unlocks while `locked > 0` (`SDL_UnlockSurface` 1756-1769 only changes flags); for an RLE surface `SDL_UnRLESurface` (`src/video/SDL_RLEaccel.c` 1374-1393: restores `pixels` from `saved_pixels`, frees `map.data`, `SDL_InvalidateMap`, `SDL_UpdateSurfaceLockFlag` — no format access); `SDL_SetSurfacePalette(surface, NULL)` (424-453: `SDL_DestroyPalette` of the old palette, plain heap); frees the pixels unless `SDL_SURFACE_PREALLOCATED`; frees the surface. None of these reads `surface->fmt` or SDL's format cache. The only hazard is `SDL_GetError` being overwritten, which tests must not assert against after a destroy-after-quit.
- S3 Surface properties: `SDL_GetSurfaceProperties(surface)` (295-306) creates the surface's properties on first use and returns the same ID afterwards; NULL/invalid surface → 0 + error. They are destroyed when the reference count reaches zero (S2) and, for a surface still alive, by `SDL_Quit`'s final sweep (`SDL_QuitProperties`); after the sweep `surface->props` keeps the stale ID (IDs are never reused), so `SDL_GetSurfaceProperties` returns it and `getObjectState` on it fails. A property cleanup fires only when the properties are destroyed, i.e. only when the last reference goes — never on an earlier `SDL_DestroySurface` that only decrements.
- S4 Window surface: `SDL_GetWindowSurface` (`src/video/SDL_video.c` 3711-3728) creates the window's framebuffer surface and sets `SDL_INTERNAL_SURFACE_DONTFREE` on it; when the surface is invalid (after a resize) the next call clears the flag, destroys the old one and makes a new one. `SDL_DestroyWindowSurface` (3778-3786; also run by `SDL_DestroyWindow`) clears the flag and calls `SDL_DestroySurface` once. Because `SDL_DestroySurface` returns BEFORE decrementing while the flag is set (S2), a reference added to a window surface (a share, `SDL_AddSurfaceAlternateImage`, a copy-adding wrapper) is never dropped: when the window frees the surface the count stays above zero, the `SDL_Surface` leaks and its pixels (driver-owned, `SDL_SURFACE_PREALLOCATED`) dangle. The flag is internal (`src/video/SDL_surface_c.h` 33): Sdlx cannot test for it. A window surface's properties are destroyed when the window frees it (count 1 → 0), which is what a borrowed `Surface` observes. The `dummy` video driver implements window framebuffers (`src/video/dummy/SDL_nullvideo.c` 111-113), so this works headless.
- S5 `SDL_AddSurfaceAlternateImage(surface, image)` (464-483): validates both, appends, `++image->refcount` (no flag check). `SDL_GetSurfaceImages(surface, &count)` (494-520): an `SDL_malloc`ed array `[surface, image1, ...]` (count = 1 + images), caller frees it; NULL/invalid surface → NULL, count 0. `SDL_RemoveSurfaceAlternateImages` destroys each image reference.
- S6 Locking: `SDL_MUSTLOCK(s)` tests `SDL_SURFACE_LOCK_NEEDED` in `s->flags` (a plain field). An RLE surface is encoded at its first blit (`SDL_SetSurfaceRLE(s, true)` alone does not encode) and then must be locked. `SDL_LockSurface` (1729-1751) decodes an RLE surface (`SDL_UnRLESurface`) on the first lock and increments `locked`; `SDL_UnlockSurface` (1756-1769) decrements and does not re-encode. SDL sets `SDL_SURFACE_LOCK_NEEDED` while a surface is locked, which is why `Lock` records its own decision in `locked_`.
- S7 `SDL_CreateSurfaceFrom(width, height, format, pixels, pitch)` (253-293) validates `width >= 0`, `height >= 0`, `format != SDL_PIXELFORMAT_UNKNOWN`, and, unless `pixels == NULL && pitch == 0`, `pitch >= minimal pitch` (else invalid-parameter "pitch"); the surface is `SDL_SURFACE_PREALLOCATED` (SDL never frees the pixels). `SDL_DuplicateSurface(surface)` (2221-2229) = `SDL_ConvertSurfaceAndColorspace` to the same format, palette, colorspace: a new surface with its own SDL-allocated pixels holding an exact copy; it only reads the source.
- S8 Palettes: `SDL_CreatePalette` (`src/video/SDL_pixels.c` 1160-1186) `SDL_malloc`s the palette and its colors; `SDL_Palette` is `{ncolors, colors, version, refcount}` (`include/SDL3/SDL_pixels.h` 1141-1147) — no properties, no pointer into SDL state. `SDL_SetPaletteColors` (1188-1211) is a `memcpy` plus a version bump; `SDL_DestroyPalette` (1213-1223) decrements and frees at zero; `SDL_DestroyPalette(NULL)` is a no-op. `SDL_Quit` neither frees nor invalidates palettes, so a palette and every `Palette` function stay valid after it. Every palette SDL holds (a surface's, a texture's) is held by reference (`SDL_SetSurfacePalette` does `++palette->refcount`), so `Palette::share` already covers palettes something else holds.
- S9 RLE is compiled in (`SDL_HAVE_RLE 1`, `src/SDL_internal.h` 183).

### Design (design reference §3 item 1.3 row `Surface`, §4 rows "Window → window surface" and "Surface::Lock → subject", §6 risk 3; project plan Architecture and Techniques)
- handle forms: `Surface` is an "Owner sharing SDL's count" (adopting constructor, creating constructors, factories, `share`, copies of an owner) and a "Borrowed handle" (`borrow`, copies of a borrowed one: `owns()` false, never touches the count, never destroys). `Surface::Lock` is a "Guard holding an SDL share" (made only from an lvalue; holds a copy of its `Surface`). `Palette` is an "Owner sharing SDL's count" only.
- lifetime mechanisms: owner → SDL share + session check (with the S2 exception: a stale owner still drops its reference with `SDL_DestroySurface`). Borrowed → observe (state block on the surface's properties; `alive()` also covers the session). No subsystem hold (surfaces need no subsystem). `Palette` → SDL share only: no session check (S8), no observation (no properties), no `borrow` (a borrowed `Palette` could not be observed and would dangle undetectably; every palette SDL holds is counted, so `share` is the hatch). This `Palette` decision answers deliverable 6; record it in `CLAUDE.md` (DOC-C1).
- why `borrow` exists: a window's surface must never be shared (S4). `Window::getSurface` adopts `Surface::borrow` in Milestone 8, not here.
- `addAlternateImage` refuses a borrowed image, because SDL would add a reference to it (S5) and a borrowed `Surface` may be a window surface (S4). To use a borrowed surface as an alternate image, `clone()` it.

### Required API contract (`include/Sdlx/Surface.h`, `src/Surface.cpp`, namespace `Sdlx`). Names, signatures and behavior fixed; private helpers and extra members allowed; parameter names fixed (DoD greps match them). Items marked [P1] belong to phase 1, [P2] to phase 2.
```cpp
class Surface
{
  public:
    class Lock;                                                        // [P2] declared here, defined after Surface

    //! Selects the constructor that copies caller pixels.             // [P2]
    struct CopyPixels
    {
        explicit CopyPixels() = default;
    };
    static constexpr CopyPixels COPY_PIXELS{};                         // [P2] the tag value

    Surface(int width, int height, SDL_PixelFormat format);            // unchanged API; adopts SDL_CreateSurface's result (B4)
    Surface(int width, int height, SDL_PixelFormat format, void *pixels, int pitch); // unchanged API: wraps caller memory (SDL_CreateSurfaceFrom), adopts (B4); keeps its @warning, which now names COPY_PIXELS as the owning alternative [P2]
    Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept; // [P2] B22 (declaration on ONE line)
    explicit Surface(SDL_Surface *surface = nullptr) noexcept;         // [P1] B4
    [[nodiscard]] static Surface share(SDL_Surface *surface) noexcept;  // [P1] B6
    [[nodiscard]] static Surface borrow(SDL_Surface *surface) noexcept; // [P1] B7
    ~Surface();                                                        // [P1] B8
    Surface(Surface const &other) noexcept;                            // [P1] B9
    Surface &operator=(Surface const &other) noexcept;                 // [P1] B10
    Surface(Surface &&other) noexcept;                                 // [P1] B11
    Surface &operator=(Surface &&other) noexcept;                      // [P1] B12
    SDL_Surface *get() const noexcept;                                 // [P1] B1
    bool owns() const noexcept;                                        // [P1] B2
    SDL_Surface *release() noexcept;                                   // [P1] B13
    void reset(SDL_Surface *surface = nullptr) noexcept;               // [P1] B14
    void swap(Surface &other) noexcept;                                // [P1] B15
    friend void swap(Surface &a, Surface &b) noexcept { a.swap(b); }
    explicit operator bool() const noexcept { return get() != nullptr; } // [P1] B3
    SDL_Surface *operator->() const noexcept;                          // [P1] asserts get() != nullptr, returns get()

    // ... every other existing member keeps its name and signature, with its SDL call made through get() [P1] (B16),
    // except these [P2] changes:
    bool setPalette(Palette const &palette);                           // [P2] the setPalette(SDL_Palette *) overload is REMOVED
    bool addAlternateImage(Surface const &image);                      // [P2] B19 (was SDL_Surface *image)
    std::vector<Surface> getImages() const noexcept;                   // [P2] B20 (was std::vector<SDL_Surface *>)
    [[nodiscard]] Surface converted(SDL_PixelFormat format, Palette const &palette, SDL_Colorspace colorspace,
                                    Properties const &props) const;    // [P2] palette was SDL_Palette *; passes palette.get()

    [[nodiscard]] Lock lock() &;                                       // [P2] defined after Surface::Lock
    Lock lock() && = delete;                                           // keeps existing doc comment

  private:
    Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept; // [P1] makes a borrowed handle

    SDL_Surface *surface_ = nullptr;              //!< The surface; nullptr if empty.
    std::uint64_t session_ = 0;                   //!< Owner only: the session its reference was taken in.
    std::shared_ptr<detail::ObjectState> state_;  //!< Borrowed only: the surface's state block; nullptr for an owner.
};

class Surface::Lock                                                    // [P2] B18; defined after class Surface
{
  public:
    explicit Lock(Surface &surface) noexcept;
    ~Lock();
    Lock(Lock const &) = delete;
    Lock &operator=(Lock const &) = delete;
    explicit operator bool() const noexcept;      // static_cast<bool>(surface_)
  private:
    Surface surface_;                             //!< A copy of the locked Surface (a share, or a borrowed copy). ONE line: `    Surface surface_; ...`
    bool locked_ = false;                         //!< True if the constructor called SDL_LockSurface.
};

inline Surface::Lock Surface::lock() & { return Lock(*this); }        // [P2] after Surface::Lock (or in Surface.cpp)
```
- `[P1]` keeps the existing in-class `Lock` unchanged in behavior; only its `SDL_Surface *` source becomes `surface.get()` (it already is). `[P2]` moves `Lock` out of the class (a nested class cannot hold its enclosing class by value inside the enclosing class's body). `Lock lock() && = delete;` with an incomplete return type is valid C++17 (a deleted definition).
- `COPY_PIXELS` fallback: if a compiler rejects the in-class `static constexpr CopyPixels COPY_PIXELS{};`, declare `static const CopyPixels COPY_PIXELS;` in the class and define `inline constexpr Surface::CopyPixels Surface::COPY_PIXELS{};` after it. Either form satisfies the contract; nothing else may change.
- definitions: `get()`, `owns()`, `operator bool` and the existing SDL wrappers stay inline in the header; the adopting constructor, `share`, `borrow`, the private borrowed constructor, destructor, copy/move constructors and assignments, `release`, `reset`, `swap`, `operator->`, `getImages`, the copying constructor and the `Lock` members are defined in `src/Surface.cpp` (the DoD greps `src/Surface.cpp` for `currentSession` and `getObjectState`).

Behavior. Kinds: empty (`surface_ == nullptr`), owner (`surface_ != nullptr && state_ == nullptr`), borrowed (`surface_ != nullptr && state_ != nullptr`). "Drop" = if owner, `SDL_DestroySurface(surface_)` (even after `SDL_Quit`, fact S2), then clear all three members.
- B1 `get()`: owner → `detail::isCurrentSession(session_) ? surface_ : nullptr`; borrowed → `state_->alive() ? surface_ : nullptr`; empty → `nullptr`.
- B2 `owns()`: `get() != nullptr && state_ == nullptr` (false for empty, borrowed, and an owner after `SDL_Quit`).
- B3 `operator bool`: `get() != nullptr`.
- B4 adopting constructor: `surface == nullptr` → empty, no SDL call (so a failed `SDL_Create...`'s error stays in `SDL_GetError`). Else `std::uint64_t session = detail::currentSession();` 0 → `SDL_DestroySurface(surface)` and empty (error kept); else owner `{surface, session}`. The creating constructors delegate to it (`: Surface(SDL_CreateSurface(width, height, format))`); every factory that returns `Surface(SDL_...(...))` (`clone`, `converted`, `scaled`, `rotated`, `load`, `loadBMP`, `loadPNG`) goes through it unchanged.
- B6 `share(surface)`: `nullptr` → empty, no SDL call. `session = detail::currentSession()`; 0 → empty (count unchanged, error kept); else `++surface->refcount` and return an owner `{surface, session}`.
- B7 `borrow(surface)`: `nullptr` → empty. `SDL_PropertiesID props = SDL_GetSurfaceProperties(surface)`; 0 → empty. `auto state = detail::getObjectState(props)`; `nullptr` → empty (error kept). Else the private constructor makes a borrowed `{surface, state}` (`session_` 0). Never touches `refcount`. (A surface whose properties were swept by `SDL_Quit` fails here, S3, and gives an empty handle.)
- B8 destructor: drop.
- B9 copy constructor: borrowed source → copy `surface_` and `state_` as they are (no count change, even if dead); owner source with `other.get() != nullptr` → `++other.get()->refcount`, copy `surface_` and `session_`; owner source after `SDL_Quit`, or empty source → empty (count unchanged).
- B10 copy assignment: copy-and-swap (`Surface copy(other); swap(copy); return *this;`): self-assignment and assignment between sharers leave the count unchanged.
- B11 move constructor: takes all three members; source left empty; no SDL call.
- B12 move assignment: `if (this != &other) { Surface moved(std::move(other)); swap(moved); }` — the old surface is dropped by `moved`'s destructor; self-move changes nothing; moving between two sharers drops one reference.
- B13 `release()`: owner with `get() != nullptr` → returns `surface_` (the caller now holds that reference); owner after `SDL_Quit` → drops (`SDL_DestroySurface`, as the destructor would) and returns `nullptr`; borrowed → returns `get()` (no reference is transferred; `nullptr` if dead); empty → `nullptr`. Afterwards the `Surface` is empty in every case. Document: for a borrowed handle the returned pointer carries no reference.
- B14 `reset(surface)`: if this is an owner with `get() != nullptr` and `surface == surface_` → nothing changes (existing test `SurfaceTest.ResetToTheSameSurfaceKeepsIt`). Otherwise drop, then adopt `surface` as B4 (it becomes an owner, whatever this was before).
- B15 `swap`: swaps all three members.
- B16 rule 8: every inline SDL wrapper passes `get()` where it passed `surface_` (sources keep `src.get()`); `createPalette`, `getPalette`, `getProperties` likewise. After `SDL_Quit` or for a dead borrowed handle every function therefore fails as for an empty `Surface` (SDL's invalid-parameter path), never touching the freed format cache.
- B17 class documentation (header comment of `class Surface`) states: the three kinds; `share` adds a reference; `borrow` never touches the count and reads as empty once SDL frees the surface (any path, including `SDL_Quit`); after `SDL_Quit` every `Surface` made before it is empty (`get()` is `nullptr`) because SDL frees the format data the surface points into, but an owner still frees its reference when it is destroyed, reset or released. `@warning` on `share` and on the adopting constructor: never pass a window's surface (`SDL_GetWindowSurface`) — SDL never drops a reference added to it, so it leaks and its pixels dangle; use `borrow`. `@warning` that `raw` must not be a surface created before an `SDL_Quit`. Keep the existing non-atomic-refcount thread `@warning`.
- B18 `Surface::Lock` [P2]: constructor: `surface_` is a copy of `surface` (B9: an owner gives a share, adding one reference for the Lock's lifetime; a borrowed one a borrowed copy; a stale or empty one an empty copy); then if `surface_.get() != nullptr && SDL_MUSTLOCK(surface_.get())`: `locked_ = SDL_LockSurface(surface_.get())`, and if that fails `surface_.reset()` (the Lock is invalid). Destructor: `if (locked_ && surface_.get() != nullptr) SDL_UnlockSurface(surface_.get());` then the member destructor drops the share (so a subject reset or moved while locked is unlocked, then freed, by the Lock). `operator bool`: `static_cast<bool>(surface_)` — false after `SDL_Quit` and once a borrowed subject's surface is freed. Keep the existing comment on why the decision is kept in `locked_` (S6) and the existing class documentation, replacing "@warning The Surface must keep its SDL_Surface for as long as the Lock exists" by a statement that the Lock keeps its own copy of the Surface; keep the warning about blitting a locked surface and the pixel-pointer residual rule. Not copyable, not movable, made only from an lvalue (`lock() &&` deleted; a temporary cannot bind to `Surface &`).
- B19 `addAlternateImage(Surface const &image)` [P2]: `image.get() == nullptr` → `return SDL_InvalidParamError("image");`; `!image.owns()` (borrowed) → `return SDL_SetError("A borrowed Surface can't be an alternate image");`; else `return SDL_AddSurfaceAlternateImage(get(), image.get());` (SDL adds its own reference to the image, S5). Doc: the surface adds a reference to the image; a borrowed image is refused (it may be a window's surface, which must never gain a reference); `clone()` it instead.
- B20 `getImages()` [P2]: `int count = 0;` then `detail::takeArray(SDL_GetSurfaceImages(get(), &count), count, convert)` where `convert(SDL_Surface *image)` returns `*this` (a copy: a share for an owner, a borrowed copy for a borrowed handle) when `image == get()`, else `Surface::share(image)`. Empty vector when this is empty/stale/dead or on failure. Doc: element 0 is this surface, then its alternate images; each element shares its surface (element 0 is borrowed if this `Surface` is).
- B21 [P2]: remove `bool setPalette(SDL_Palette *palette)`; `setPalette(Palette const &palette)` stays (`SDL_SetSurfacePalette(get(), palette.get())`; an empty `Palette` removes the palette). `converted(format, Palette const &palette, colorspace, props)` passes `palette.get()`. After this, `include/Sdlx/Surface.h` contains neither `SDL_Palette *` nor `std::vector<SDL_Surface *>` (DoD).
- B22 copying constructor [P2]: `pixels == nullptr` → `SDL_InvalidParamError("pixels")`, empty. `SDL_Surface *view = SDL_CreateSurfaceFrom(width, height, format, const_cast<void *>(pixels), pitch);` (validates the arguments, S7; SDL only reads the pixels here — say so in a comment) — `nullptr` → empty (error kept). `SDL_Surface *copy = SDL_DuplicateSurface(view); SDL_DestroySurface(view);` then adopt `copy` as B4 (`nullptr` → empty, error kept). The result owns SDL-allocated pixels (no `SDL_SURFACE_PREALLOCATED`), has `width`, `height`, `format`, and an exact copy of the pixels; the caller's memory is not referenced after the constructor returns. Doc: the owning alternative to `Surface(width, height, format, pixels, pitch)`; usage `Surface s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);`; `pitch` is the caller's row distance in bytes (at least the row size).

### Required Palette changes (`include/Sdlx/Palette.h`, `src/Palette.cpp`) [P1] — everything else in `Palette` stays exactly as it is (no `borrow`, no `owns`, no session check, no observation; see § Design)
- rule 8: `size()`, `colors()`, `getColor`, `setColors`, `clone` and `operator->` read the palette through `get()` instead of `palette_` (behavior unchanged). The copy/move constructors, assignments, destructor, `release`, `reset`, `swap` and `share` keep managing `palette_` directly.
- class documentation gains one paragraph: insert these two lines, preceded by one `//!` line, directly after the line ending `palette they are given, so the Palette may be destroyed while they still use it.` and before the `//!` line that precedes `//! @warning    SDL's reference count is not atomic.` (the phase DoD greps `There is no borrow`, so keep the line breaks exactly as given):
  ```cpp
  //! A Palette stays valid after SDL_Quit, because SDL neither frees nor invalidates palettes. There is no borrow: SDL
  //! holds every palette it uses by reference, so use share for a palette that something else holds.
  ```

### Required tests (minimum; more welcome). Suite names are fixed (the DoD selects by prefix and checks each exists). Every lifetime fixture's `TearDown` calls `SDL_Quit()`; every test leaves SDL fully quit or never initialized; no test depends on another's order; each executable passes as one process (`--gtest_brief=1`).

[P1] `test/SurfaceTest.cpp`, fixture suites `SurfaceLifetime` (no video; `TearDown`: `SDL_Quit()`) and `SurfaceLifetimeWindow` (`SetUp`: `SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy")`, `SDL_InitSubSystem(SDL_INIT_VIDEO)` or `GTEST_SKIP` with `SDL_GetError()`; `TearDown`: `SDL_Quit()`):
- `SurfaceLifetime`, owner after quit: `get()` is `nullptr`, `operator bool` false, `owns()` false, member functions fail (`setColorKey` false, `getImages`/`getPalette` empty, `clone()` empty) after `SDL_Quit()`; with a tracked raw surface: after `SDL_Quit()`, letting the `Surface` go drops its reference (`raw->refcount` 2 → 1) — likewise `reset()`; `release()` after quit returns `nullptr` and drops the reference (2 → 1); a copy of a stale owner is empty and the count is unchanged; a `Surface` created after `SDL_Quit` works normally (`writePixel`/`readPixel` round trip).
- `SurfaceLifetime`, RLE after quit: a `Surface` holding an RLE-encoded surface (`setRLE(true)` + one blit; `GTEST_SKIP` if `SDL_MUSTLOCK(get())` is false) is destroyed after `SDL_Quit()` without crashing (fact S2).
- `SurfaceLifetime`, stale surface releases its palette: `Surface s(4, 4, SDL_PIXELFORMAT_INDEX8); Palette p = s.createPalette();` (`p->refcount` 2); `SDL_Quit(); s.reset();` → `p->refcount == 1`, `p.size() > 0`, `p.setColor(0, ...)` true.
- `SurfaceLifetime`, `share`: `Surface::share(raw)` adds a reference (1 → 2), `get() == raw`, `owns()`; the share going drops it (→ 1); `share(nullptr)` is empty; a copy of a share adds another reference.
- `SurfaceLifetime`, `borrow`: `Surface::borrow(raw)` → `get() == raw`, `true`, `!owns()`, `raw->refcount` unchanged; copies (construct and assign) are borrowed and leave the count unchanged; moving a borrowed handle keeps it borrowed; swapping an owner and a borrowed handle swaps `owns()`; `reset()` and destruction of a borrowed handle never change the count; `release()` of a borrowed handle returns `raw` with the count unchanged and leaves it empty; `borrow(nullptr)` is empty.
- `SurfaceLifetime`, observation: a borrowed handle (and its copies) of a raw surface reads as empty (`get() == nullptr`, `false`, `!owns()`) after `SDL_DestroySurface(raw)` drops the last reference, and its destructor is harmless; it stays alive while another reference remains (`++raw->refcount; SDL_DestroySurface(raw);` → still alive); a borrowed handle of an owner's surface empties when the last owner is reset; a borrowed handle empties after `SDL_Quit()` (then `SDL_DestroySurface(raw)`); `Surface::borrow` of a surface whose properties were swept by `SDL_Quit` is empty (then `SDL_DestroySurface(raw)`).
- `SurfaceLifetimeWindow`: `SDL_Window *w = SDL_CreateWindow("", 8, 8, 0)` (assert non-null), `SDL_Surface *raw = SDL_GetWindowSurface(w)` (`GTEST_SKIP` if `nullptr`); `int before = raw->refcount;` `Surface b = Surface::borrow(raw);` → `b.get() == raw`, `!b.owns()`, `raw->refcount == before`; a copy of `b` leaves `raw->refcount == before`; `SDL_DestroyWindow(w)` → `b` and its copy read as empty; nothing leaks (the test never adds a reference to the window surface).
- existing `SurfaceTest` tests keep passing unchanged in phase 1 (the API they use does not change in phase 1), and so do the existing `static_assert`s at the top of the file. Add `static_assert(noexcept(Surface::share(nullptr)));` and `static_assert(noexcept(Surface::borrow(nullptr)));`.

[P1] `test/PaletteTest.cpp`, fixture suite `PaletteLifetime` (`TearDown`: `SDL_Quit()`):
- usable after quit: `Palette p(colors, 2)` (two `SDL_Color`s); `SDL_Quit();` → `p` true, `p.size() == 2`, `getColor` returns the colors, `setColor` works, `clone()` is a valid independent copy; `p` goes afterwards without crashing.
- destroyed after quit: tracked raw palette (`SDL_CreatePalette(4)` + `++raw->refcount`), adopted by a `Palette`; `SDL_Quit()`; the `Palette` going drops its reference (`raw->refcount` 2 → 1); then `SDL_DestroyPalette(raw)`.
- a share survives quit: `Palette::share(raw)` made before `SDL_Quit` keeps its reference and its colors after it.

[P1] `test/LifetimeTest.cpp`, SDL behavior tripwires (raw SDL calls only; the facts this milestone relies on), fixture suites `LifetimeSdlBehaviorSurface` (no video; `TearDown`: `SDL_Quit()`) and `LifetimeSdlBehaviorSurfaceWindow` (dummy video as `SurfaceLifetimeWindow`):
- `LifetimeSdlBehaviorSurface`: a surface's state block (`getObjectState(SDL_GetSurfaceProperties(s))`) stays alive after an `SDL_DestroySurface` that only decrements (`++s->refcount` first) and is dead after the last one (S3); `SDL_Quit()` kills the state block of a live surface while the surface stays allocated (`s->refcount == 1`, `s->w == 4` after quit), and `SDL_DestroySurface(s)` after quit returns normally (S2); after `SDL_Quit()`, `SDL_GetSurfaceProperties(s)` returns the same (stale) ID as before and `getObjectState` on it returns `nullptr` (S3); an RLE-encoded surface (`SDL_SetSurfaceRLE(s, true)`, one `SDL_BlitSurface` to another surface, `SDL_MUSTLOCK(s)` true — else `GTEST_SKIP`) is destroyed with `SDL_DestroySurface` after `SDL_Quit()` and returns normally (S2); `SDL_AddSurfaceAlternateImage` adds a reference to the image (S5).
- `LifetimeSdlBehaviorSurfaceWindow`: for a window surface (`SDL_GetWindowSurface`, `GTEST_SKIP` if `nullptr`): `SDL_DestroySurface(raw)` leaves `raw->refcount` unchanged (S4: returns before decrementing); after `++raw->refcount`, `SDL_DestroySurface(raw)` still leaves it at `before + 1` (an added reference is never dropped) — restore with `--raw->refcount` before destroying the window so the test leaks nothing; the window surface's state block dies when `SDL_DestroyWindow` frees it.

[P2] `test/SurfaceTest.cpp`:
- `SurfaceLifetime`, Lock: a `Lock` on an owner adds one reference while it exists (tracked raw: 2 → 3 → 2 after the Lock ends); resetting the subject while a `Lock` exists leaves the Lock valid (`true`) and the surface alive (`raw->refcount` 2 with the tracked reference), and the Lock's end drops the last wrapper reference (→ 1); on a must-lock (RLE-encoded) surface the subject reset while locked is unlocked when the Lock ends (`(raw->flags & SDL_SURFACE_LOCKED) == 0`); a `Lock` on a borrowed `Surface` leaves the count unchanged; a `Lock` made from a stale owner (after `SDL_Quit`) is `false`; a `Lock` alive across `SDL_Quit` reads `false` afterwards and its destructor and the subject's destructor are harmless (tracked count returns to 1).
- `SurfaceLifetime`, alternate images: `addAlternateImage(Surface const &)` with an owning image adds a reference to it (count +1) and `getImages()` returns `[this, image]` as `Surface`s (`[0].get() == s.get()`, `[1].get() == image.get()`, both `owns()`, each holding a reference while the vector exists); a borrowed image is refused (`false`, `SDL_GetError()` non-empty, image count unchanged, `hasAlternateImages()` false); an empty image is refused; for a borrowed `s`, `getImages()[0]` is borrowed (`!owns()`) and the count of `s` is unchanged.
- `SurfaceLifetime`, copied pixels outlive the caller's buffer: a `Surface(Surface::COPY_PIXELS, ...)` from a `std::vector<Uint32>` stays readable with the right pixels after the vector is destroyed.
- `SurfaceTest` (copying constructor): copies the pixels (`get()->pixels != data.data()`, `(flags & SDL_SURFACE_PREALLOCATED) == 0`, `w`, `h`, `format` as given, each pixel equal — compare with `readPixel` or the raw bytes row by row using each pitch); later changes to the caller's data do not show in the surface; accepts `void const *` (a `std::vector<Uint32> const`); a caller pitch larger than the row size (padding) is honored; `nullptr` pixels → empty with `SDL_GetError()` containing `pixels`; a too-small pitch → empty; a negative width → empty. `static_assert(!std::is_constructible_v<Surface, int, int, SDL_PixelFormat, void const *, int>)` (const memory can never reach the wrapping constructor).
- rewrite the existing tests whose API changed, keeping each assertion's intent: `SurfaceTest.Palette` (the raw `SDL_Palette *` goes through a `Sdlx::Palette`; still asserts the surface releases the replaced palette's reference and keeps its own reference to the new one after the caller's goes); `SurfaceTest.AlternateImages` (`addAlternateImage(big)`; `std::vector<Surface> images`; `images[i].get()` comparisons); `SurfaceTest.ConvertedWithAPaletteMapsToIt` (a `Sdlx::Palette` with the two colors; the converted surface keeps its own reference after the `Palette` goes); `SurfaceTest.NewSurfacesAreEmptyWithoutASurface` (`Sdlx::Palette()` instead of `nullptr`). The existing `Surface::Lock` `static_assert`s and `CanLock` checks stay and must pass.

### Required documentation [P2] (verbatim; apply exactly, change nothing else in these files)
Each block is fenced with four backticks; fence lines are not part of the text; single backticks inside are literal Markdown code-span backticks; every space and blank line inside a block is significant. Locate edits by their quoted anchor text, not by line number. Never run a formatter on these files. The files have CRLF line endings in the working tree (git normalizes them); keep each file's existing line endings.

DOC-R1 — `README.md` § Status: insert block R1 directly after the line `  wrappers take to create objects from properties and return, borrowed, from `getProperties()`.` and before the line starting `- Image loading, with optional color keying`.
````text
- Surfaces (`Surface`) that share SDL's reference count, with `Surface::share` for a surface that something else
  holds a reference to, `Surface::borrow` for one that SDL owns (a borrowed `Surface` reads as empty once SDL frees
  the surface), and a constructor that copies caller pixels. Every `Surface` reads as empty after `SDL_Quit`.
````

DOC-C1 — `CLAUDE.md` § Things that aren't obvious: insert block C1 as ONE new line directly BEFORE the line starting `- **`Texture` follows `Surface`, with differences:**` (and after the line starting `- **`Window` guards some SDL calls itself:**`). Every `CLAUDE.md` bullet is one unwrapped line; the file goes from 59 to 60 lines (`tr -d '\r' < CLAUDE.md | wc -l`).
````text
- **`Surface` owns, shares or borrows:** an owning `Surface` (the adopting and creating constructors, `Surface::share`, copies of an owner) holds one reference; a borrowed one (`Surface::borrow`, copies of a borrowed one) never touches the count and observes its surface through the lifetime kernel's state block on the surface's properties, so it reads as empty once SDL frees the surface (the last reference goes, its window frees it, or `SDL_Quit` sweeps the properties). Never share a window's surface: `SDL_DestroySurface` returns without decrementing while SDL flags the surface do-not-free, so an added reference leaks and its pixels dangle; that is why `borrow` exists, and why `addAlternateImage`, to which SDL adds a reference, refuses a borrowed image. An owner records `currentSession()`, and after `SDL_Quit` its `get()` returns `nullptr`, because `SDL_Quit` frees the pixel format data that every surface points into; its destructor, `reset` and `release` still call `SDL_DestroySurface`, which reads no format data (RLE surfaces included), so the surface is freed rather than leaked. `Surface::Lock` holds a copy of its `Surface`, so it outlives a reset or moved subject. `Surface(Surface::COPY_PIXELS, ...)` copies caller pixels into a surface SDL owns; the constructor without the tag wraps the caller's memory. `Palette` has no session check and no `borrow`: palettes have no properties to observe, `SDL_Quit` leaves them valid, and SDL holds every palette it uses by reference, so `Palette::share` covers them.
````

DOC-D1 — `DEVELOPMENT.md` § Architecture: replace the two lines of the `**Surface**` bullet (`- **Surface** (`Surface.h`): a reference-counted owner of an `SDL_Surface`, with member functions that wrap SDL's` and `  surface functions. Copies share the surface. `Surface::Lock` is an RAII lock on its pixels.`) with block D1.
````text
- **Surface** (`Surface.h`): a reference-counted owner of an `SDL_Surface`, with member functions that wrap SDL's
  surface functions. Copies share the surface. `Surface::borrow` makes a handle that never touches the count and
  reads as empty once SDL frees the surface; use it for a surface SDL keeps, such as a window's. `Surface::Lock` is
  an RAII lock on its pixels that holds a copy of its `Surface`.
````

DOC-D2 — `DEVELOPMENT.md` § Wrapper design → Lifetime mechanisms: replace the three lines of the `**Session check**` bullet (starting `- **Session check** (`SDL_Quit` destroys or invalidates the object): the wrapper records `currentSession()` when it` and ending `  call.`) with block D2.
````text
- **Session check** (`SDL_Quit` destroys or invalidates the object): the wrapper records `currentSession()` when it
  takes the object. Once `isCurrentSession` returns false for that number, the wrapper is empty and makes no destroy
  call, unless SDL left the object allocated and its destroy function is safe after `SDL_Quit`: a `Surface` still
  frees its surface.
````

## Constraints
- files this milestone may change (outside `implementation-artifacts/`): phase 1 — `include/Sdlx/Surface.h`, `src/Surface.cpp`, `test/SurfaceTest.cpp`, `include/Sdlx/Palette.h`, `src/Palette.cpp`, `test/PaletteTest.cpp`, `test/LifetimeTest.cpp` (only new fixtures/tests appended; existing tests untouched); phase 2 — `include/Sdlx/Surface.h`, `src/Surface.cpp`, `test/SurfaceTest.cpp`, `README.md`, `CLAUDE.md`, `DEVELOPMENT.md` (only the DOC blocks). Nothing else: not `CMakeLists.txt`, `test/CMakeLists.txt`, `include/Sdlx/Lifetime.h`, `src/Lifetime.cpp`, `include/Sdlx/Memory.h`, `src/Memory.cpp`, `Window.h`, `Renderer.h`, `Texture.h`, `Cursor.h`, `Sdlx.h`, `Sprite.h` or their sources/tests, `docs/`, `tools/`, `CMakePresets.json`, `.github/`, `Doxyfile.in`, `cmake/`.
- API names, signatures and behavior exactly as in § Required API contract and § Required Palette changes; private helpers and extra private members are allowed. A contract item found wrong or unsatisfiable (SDL behaves differently from a fact above, a required test cannot pass for a reason unrelated to the change) is a brief defect: report it (`status: fail` with the evidence), never work around it. An SDL behavior that contradicts the design reference or a fact above is a finding: stop and report it.
- every existing test keeps working (no test weakened or deleted; tests of changed APIs rewritten to the new types with the same intent).
- the Windows gate passes at the end of every phase; both gates pass at the end of the milestone. Warnings are errors on MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic`; every public header compiles on its own.
- GATE RULE: `bash tools/build-and-test.sh` and `bash tools/check-linux.sh` always run in the FOREGROUND (never `run_in_background`), never concurrently with each other or with any other build. Steps that compile must not run concurrently with each other (chain them with `depends_on`); only steps that build nothing (documentation) may run beside a compiling step.
- `MSBUILDDISABLENODEREUSE=1` for every Windows build.
- `project(Sdlx VERSION 0.1.0 ...)` and `cmake_minimum_required(VERSION 3.24...4.5)` unchanged.
- `DEVELOPMENT.md` never records progress, milestones, plans, or what is implemented or missing; its lines stay within 120 columns (exactly one pre-existing longer line remains; `README.md` likewise keeps its one). `CLAUDE.md` bullets stay single lines.
- never run a formatter or auto-fixer on Markdown or CMake files; clang-format on the C++ files only, optional.
- git: commits only on the working branch through the pipeline; no push; no `sudo`; never edit anything under `build/` or fetched dependency sources.

## Assumptions
- Milestones 1-6 are merged on this branch: the tools work as documented; `Lifetime.h`, `Memory.h` and `Properties.h` are as described; the baseline is green (733 tests pass on Windows and in WSL at the starting commit), so a gate failure is a regression from this milestone's changes.
- The pinned SDL is built with default parameter checks (neither `SDL_DISABLE_INVALID_PARAMS` nor `SDL_ASSERT_INVALID_PARAMS`), so SDL surface functions given `nullptr` return an invalid-parameter error rather than crash or assert.
- The `dummy` video driver is available on both hosts (the existing `WindowTest` fixtures use it in both gates) and implements window framebuffers (S4). If `SDL_GetWindowSurface` still returns `nullptr` headless, those tests skip.
- The environment variable `SDL_VIDEO_DRIVER` is unset on both hosts.
- gtest runs each test body on the process's main thread.
- No sanitizer is available: the destroy-after-quit tests prove only that the calls return; the source reading in S2 is the evidence that no freed memory is read.

## Out of scope
- `Window::getSurface` returning a borrowed `Surface` (Milestone 8); `Renderer` holding a `Surface` share, `Texture` constructors, `Texture::setPalette(SDL_Palette *)`, `Texture::Lock::surface()` (Milestone 9); `Cursor` (Milestone 10); `loadSurface`/`loadColorKeyedSurface` returning `Surface`, `Sprite` (Milestone 11); `IOStream` overloads of load/save (Milestone 15); `Surface::convertPixels`, `convertPixelsAndColorspace`, static `premultiplyAlpha`, `PixelFormat` (Milestone 16).
- new SDL functions or coverage changes (`SDL_surface.h`/`SDL_pixels.h` coverage is not a gate here); `docs/sdl-exclusions.txt`.
- measuring the per-object cost of the session check (design reference §6 risk 7).
- detecting a window surface passed to `share` or the adopting constructor (the do-not-free flag is internal to SDL; documented with `@warning`).
- changing the kernel (`Lifetime.h`), the tools, `CMakePresets.json`, CI workflows, `Doxyfile.in`, the version; releases; pushing.
- clang-format, clang-tidy and Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# Surface lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^SurfaceLifetime' --no-tests=error
expect: exit 0
# Palette lifetime tests exist and pass
cmd: ctest --test-dir build -C Release -R '^PaletteLifetime' --no-tests=error
expect: exit 0
# Surface SDL behavior tripwires exist and pass
cmd: ctest --test-dir build -C Release -R '^LifetimeSdlBehaviorSurface' --no-tests=error
expect: exit 0
# Every required suite exists
cmd: for s in SurfaceLifetime SurfaceLifetimeWindow PaletteLifetime LifetimeSdlBehaviorSurface LifetimeSdlBehaviorSurfaceWindow; do ctest --test-dir build -C Release -N -R "^$s\." | grep -q 'Total Tests: [1-9]' || { echo "missing $s"; exit 1; }; done
expect: exit 0
# Surface has share and borrow
cmd: grep -Eq 'static +Surface +share\(' include/Sdlx/Surface.h && grep -Eq 'static +Surface +borrow\(' include/Sdlx/Surface.h
expect: exit 0
# Surface has owns, records the session and observes borrowed surfaces
cmd: grep -Eq 'bool +owns\(\) +const' include/Sdlx/Surface.h && grep -q 'currentSession' src/Surface.cpp && grep -q 'getObjectState' src/Surface.cpp && grep -q '#include "Lifetime.h"' include/Sdlx/Surface.h
expect: exit 0
# Palette reaches the palette through get() and documents why it has no borrow
cmd: grep -q 'There is no borrow' include/Sdlx/Palette.h && ! grep -Eq 'palette_->(ncolors|colors)' include/Sdlx/Palette.h src/Palette.cpp
expect: exit 0
# Alternate images take the wrapper
cmd: grep -Eq 'addAlternateImage\(Surface const &' include/Sdlx/Surface.h
expect: exit 0
# getImages returns wrappers and no raw palette or image pointer remains in Surface.h
cmd: grep -Eq 'std::vector<Surface> +getImages\(\) +const' include/Sdlx/Surface.h && ! grep -q 'SDL_Palette \*' include/Sdlx/Surface.h && ! grep -q 'std::vector<SDL_Surface \*>' include/Sdlx/Surface.h && ! grep -qw 'SDL_PropertiesID' include/Sdlx/Surface.h
expect: exit 0
# The copying constructor exists
cmd: grep -Eq 'Surface\(CopyPixels, int width, int height, SDL_PixelFormat format, void const \*pixels, int pitch\)' include/Sdlx/Surface.h && grep -q 'COPY_PIXELS' include/Sdlx/Surface.h
expect: exit 0
# Lock is defined after Surface and holds a Surface
cmd: grep -Eq '^ *class +Surface::Lock' include/Sdlx/Surface.h && grep -Eq '^ *Surface +surface_;' include/Sdlx/Surface.h
expect: exit 0
# Documentation updated
cmd: grep -q 'Surface::borrow' README.md && grep -q 'Surface::borrow' CLAUDE.md && grep -q 'Surface::borrow' DEVELOPMENT.md && grep -q 'a `Surface` still' DEVELOPMENT.md
expect: exit 0
# CLAUDE.md gained exactly one line
cmd: tr -d '\r' < CLAUDE.md | wc -l
expect: 60
# Documentation lines stay within 120 columns
cmd: for f in DEVELOPMENT.md README.md; do tr -d '\r' < $f | awk 'length > 120'; done | wc -l
expect: 2
# Only the milestone's files changed outside the artifacts
cmd: git diff --name-only 7e3817ca7cf2e246f870297ca1fb0504e4a759c7 HEAD -- . ':(exclude)implementation-artifacts' | grep -vxE 'include/Sdlx/Surface\.h|src/Surface\.cpp|test/SurfaceTest\.cpp|include/Sdlx/Palette\.h|src/Palette\.cpp|test/PaletteTest\.cpp|test/LifetimeTest\.cpp|README\.md|CLAUDE\.md|DEVELOPMENT\.md' | wc -l
expect: 0
# The version is unchanged
cmd: grep -c 'VERSION 0.1.0' CMakeLists.txt
expect: 1
```
