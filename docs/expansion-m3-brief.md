# expansion-m3 — Brief

## Goal
Replace Sdlx's Surface-blitting sprites (`Sprite`, `AnimatedSprite`, `AnimationGroup`, `SpriteFactory`) with new, from-scratch classes drawn through a `Renderer`: a `loadTexture` helper, a `TextureAtlas` (one `Texture` + named regions defined in code), a `Sprite` (draws one region or a whole texture) and an `AnimatedSprite` driven by immutable, shared `SpriteAnimation` definitions. SDL3 programs draw with a `Renderer`, not by blitting Surfaces.

## Context

### Repository
- Sdlx: C++17 static library, namespace `Sdlx`, wrapping the SDL3 C API in RAII classes. Repo root `C:\Users\John\Projects\Sdlx` (WSL: `/mnt/c/Users/John/Projects/Sdlx`). Version 0.0.1, never tagged: the public API may break.
- Working branch: `milestone/3-texture-sprites` (local, never pushed). Shell: Git Bash on Windows 11.
- SDL pinned at `release-3.4.20` (sources: `build/_deps/sdl3-src/`), SDL3_image `release-3.4.8`, GoogleTest `v1.18.0`.
- Layout:
  - `include/Sdlx/` public headers (installed). Consumers include `<Sdlx/X.h>`; library sources include `"X.h"` by bare name (private include path `include/Sdlx`).
  - `src/` one `X.cpp` per header, plus internal headers `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` (not installed).
  - `test/` GoogleTest. Every `test/*.cpp` is globbed (`file(GLOB SOURCES "*.cpp")` in `test/CMakeLists.txt`, no `CONFIGURE_DEPENDS`) into its own executable `Sdlx_<filename>`; tests are registered with `gtest_discover_tests`, so a ctest name is `<Suite>.<Test>`. Tests have `src/` on their include path and include public headers as `<Sdlx/X.h>`.
  - `CMakeLists.txt`: `set(PUBLIC_HEADERS ...)` (alphabetical list of `include/Sdlx/*.h`; the installed header file set, verified by `Sdlx_verify_interface_header_sets`), `set(SOURCES ...)` (alphabetical list of `src/*.cpp`), `set(PRIVATE_HEADERS ...)`. A new public header must be added to `PUBLIC_HEADERS` and a new source to `SOURCES`. Do not change `project(... VERSION ...)`.
  - `README.md` (usage, `## Status` list, `### Example`), `AGENTS.md` (conventions; class list in its first paragraph; "Things that aren't obvious from one file" bullets; `**Style:**` bullet), `DEVELOPMENT.md` (developer orientation; `## Architecture` has one bullet per component, e.g. `- **Helpers** (\`Sdlx.h\`): ...`).

### Build and test commands (run from the repository root unless a path is given)
- Gate (Windows): `bash tools/build-and-test.sh [<build-dir>]` — configures with CI settings (warnings as errors, tests on, public-header verification) only if the tree is not already so configured, builds Release, builds `Sdlx_verify_interface_header_sets` (every public header must compile on its own with only `include/` on the path), runs all tests with `ctest --output-on-failure --no-tests=error`. Exit 0 = pass. Default build dir is `build/` of the checkout.
- Gate (Linux): `bash tools/check-linux.sh` — the same inside WSL Ubuntu (g++ 11.4, `-Wall -Wextra -Wpedantic`, warnings as errors), headless. Exit 0 = pass.
- Worker build trees: a git worktree has no build tree. Build one with `bash tools/build-and-test.sh <short absolute build dir outside the worktree>`, e.g. `bash tools/build-and-test.sh ~/sb/m3-<step-id>` (a fresh directory per step; never reuse another step's or worktree's build dir: the CMake cache pins its source dir). The script reuses the primary checkout's fetched dependency sources, so nothing is downloaded. Keep the path short (long paths break the SDL3_image clone on Windows).
- Test glob: because `test/CMakeLists.txt` globs without `CONFIGURE_DEPENDS`, a build tree configured before a `test/*.cpp` file was added or deleted does not see the change until CMake re-runs. Editing the top-level `CMakeLists.txt` makes the next build re-run CMake; otherwise run `cmake <build-dir>` before building.
- Single test: `ctest --test-dir <build-dir> -C Release -R '^Suite\.Test$' --output-on-failure`, or `<build-dir>/test/Release/Sdlx_<file>.exe --gtest_filter=Suite.Test`.
- MEMORY: the host runs out of memory when two builds overlap. Only one build (build-and-test.sh, check-linux.sh, cmake --build) may run at a time on this machine.

### Code conventions (restate in every step that writes code)
- C++17, no extensions. MSVC `/W4` and GCC `-Wall -Wextra -Wpedantic` with zero warnings (CI builds treat warnings as errors). An unused function with internal linkage (anonymous namespace / `static`) is a warning on both compilers: delete helpers that become unused.
- Every public header compiles on its own: it includes everything it uses (`<SDL3/SDL.h>`, `<cstddef>`, `<map>`, `<memory>`, `<optional>`, `<string>`, `<string_view>`, `<vector>`, other Sdlx headers by bare name `"Texture.h"`).
- Public/private separation: no file in `include/Sdlx/` includes `Lifetime.h`, `Callbacks.h`, `Take.h`, `GPUCommandBufferState.h`, `GPURenderStateRegistry.h` or any other `src/` header; an internal type appears in a public header only as a forward declaration in a `namespace detail { ... }` block, stored behind `std::shared_ptr`. (This milestone's new classes need no internal type.)
- SDL3_image (`<SDL3_image/SDL_image.h>`, `IMG_*`) is a private dependency: included only in `src/Sdlx.cpp`, never in a public header.
- Naming: types PascalCase; functions camelCase; class member variables camelCase with `_` suffix (`time_`), never `m_`; file-scope variables `g_` prefix; class/function-scope statics `s_` prefix; compile-time constants, macros and enum values UPPER_SNAKE_CASE with no prefix; a runtime `const` local follows variable rules (`pivot`); fields of plain structs have no suffix.
- Doxygen: `//!` comments on every public class and member, `@param` for every parameter (aligned with tabs, as existing headers do), `@return` where useful; zero Doxygen warnings. Format: clang-format Microsoft style, 120 columns (not a gate; match surrounding code).
- Errors: no exceptions. Failure = return `false` / an empty object / a sentinel, with the reason in `SDL_GetError` (set with `SDL_SetError(...)` or `SDL_InvalidParamError("name")`, which produces `Parameter 'name' is invalid`). Never overwrite `SDL_GetError` in a cleanup path.
- No wrapper stores a raw pointer to another wrapped object: hold a copy (share) of its wrapper. Plain SDL structs (`SDL_FRect`, `SDL_FPoint`, `SDL_FColor`, `SDL_Color`) are used as they are.
- SDL calls that check a parameter only with `CHECK_PARAM` (compiled out under `SDL_DISABLE_INVALID_PARAMS`) get an Sdlx check first, with SDL's message.

### Existing classes used (read the live headers for exact signatures)
- `Texture` (`include/Sdlx/Texture.h`): shares SDL's `refcount` — copying a `Texture` adds a reference (a "share"), destroying a copy drops one. It observes its renderer: once SDL destroys the renderer (or `SDL_Quit` runs), every `Texture` of it reads as empty (`get()` == `nullptr`, `operator bool` false) and makes no SDL call. Members used: `Texture(Renderer const &renderer, Surface const &surface)` (wraps `SDL_CreateTextureFromSurface`), `get()`, `explicit operator bool`, `bool getSize(float &w, float &h) const`, `bool setColorModFloat(float r, float g, float b)` (non-const), `bool getColorModFloat(float &r, float &g, float &b) const`, `bool setAlphaModFloat(float a)` (non-const), `bool getAlphaModFloat(float &a) const`, `bool setScaleMode(SDL_ScaleMode)`, `bool setBlendMode(SDL_BlendMode)`. `Texture.h` only forward-declares `class Renderer;`.
- `Renderer` (`include/Sdlx/Renderer.h`): move-only, observed; `get()` returns `nullptr` once SDL destroyed it. `explicit Renderer(Surface const &surface)` makes a software renderer drawing into an in-memory surface (keeps a share of it; needs no `SDL_Init`). `bool drawTextureRotated(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect, double angle, SDL_FPoint const *center, SDL_FlipMode flip)` (non-const; `center` is relative to `dstRect`, `angle` clockwise degrees), `bool flush()`, `bool clear()`, `bool setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a)`, `Surface readPixels(SDL_Rect const *rect = nullptr) const`. `Renderer.h` includes `Texture.h`. Milestone 2's nested guards (`Renderer::DrawColorGuard`, ...) exist but save renderer state, not texture state; they are not needed here.
- `Surface` (`include/Sdlx/Surface.h`): shares SDL's count. `Surface(int width, int height, SDL_PixelFormat format)`, `bool fillRect(SDL_Rect const *rect, Uint32 color)`, `Uint32 mapRGB(...)`/`mapRGBA(...)`, `bool readPixel(int x, int y, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const`, `bool saveBMP(char const *file) const`, `bool setColorKey(...)`, `get()`.
- `include/Sdlx/Sdlx.h` / `src/Sdlx.cpp` (helpers): `Surface loadSurface(char const *filename)` = `Surface(IMG_Load(filename))`; `Surface loadColorKeyedSurface(char const *filename, SDL_Color key)` (loads, converts a paletted image to `SDL_PIXELFORMAT_RGBA32`, sets the color key, deliberately no RLE); `eventLoop(...)`. `Sdlx.h` currently includes `"Event.h"` and `"Surface.h"`. Both functions STAY unchanged.

### SDL 3.4.20 facts this milestone relies on (line numbers read at commit bbef6c3 in `build/_deps/sdl3-src/src/render/SDL_render.c`; edits upstream shift them — re-verify against live source)
- `SDL_RenderTextureRotated` (~line 4233): checks the renderer (`Parameter 'renderer' is invalid`), the texture (`Parameter 'texture' is invalid`) and `renderer != texture->renderer` (`Texture was not created with this renderer`) ONLY with `CHECK_PARAM`. With `flip == SDL_FLIP_NONE` and an angle that is a multiple of 360 it takes the `SDL_RenderTexture` fast path (center ignored). Flip mirrors the image inside `dstRect`; rotation is then applied about `center`. `SDL_FlipMode` values: `SDL_FLIP_NONE`, `SDL_FLIP_HORIZONTAL`, `SDL_FLIP_VERTICAL`, `SDL_FLIP_HORIZONTAL_AND_VERTICAL` (= the OR of the two).
- A queued texture draw captures the texture's color and alpha modulation into the render command at queue time (`QueueCmdCopy`, ~line 572: `color = &texture->color`, copied into `cmd->data.draw.color`). So setting a texture's color/alpha mod, issuing the draw, and restoring the old mod right after the call is correct even though the software renderer executes commands later at flush.
- Textures default to `SDL_SCALEMODE_LINEAR` (~line 1207/1546): scaled draws blend neighboring texels. Tests that scale or check edge pixels set `SDL_SCALEMODE_NEAREST` on the test texture.
- `SDL_CreateTextureFromSurface` (~line 1769): a surface with an alpha channel, or with a color key, yields a texture with `SDL_BLENDMODE_BLEND` (~line 1840); a color-keyed surface is converted (`SDL_ConvertSurfaceAndColorspace`, ~line 1699–1723) so keyed pixels become alpha 0 in the texture.
- The software renderer (`src/render/software/SDL_render_sw.c`) implements `QueueCopyEx`, so rotation and flip work on it; rotations by multiples of 90 degrees are exact, so tests use 0/90/180/270.
- `SDL_Quit` sweeps all properties, which kills every renderer's observed state: afterwards a software `Renderer` and its `Texture`s read as empty.
- If a test shows any of these facts to be false, STOP: do not work around it; report it (step status `fail`, describing the evidence) so it can go to a human.

### Old code to delete (Deliverable 1)
- `include/Sdlx/Sprite.h` and `src/Sprite.cpp` contain the old `Sprite`, `AnimatedSprite` (with nested `Frame`, `Animation`, `AnimationGroup`), forward-declared `SpriteAnimationGroup`, and `SpriteFactory`. Their entire contents are replaced by the new design below (same file names, still listed in `PUBLIC_HEADERS` / `SOURCES`).
- `test/AnimatedSpriteTest.cpp` (suites `AnimatedSpriteTest`, `AnimatedSpriteEmptyGroupTest`, `AnimatedSpriteWithoutGroupTest`, `AnimationGroupTest`, `SpriteTest`): all old tests deleted (the file name may be reused for new tests).
- `test/SdlxTest.cpp`: line 1 comment says it tests "the helpers in Sdlx.h and Sprite::draw"; line 6 `#include <Sdlx/Sprite.h>`; sections `/* Sprite::draw */` (suite `SpriteDrawTest`, ~lines 323–466) and `/* Sprite lifetimes */` (suite `SpriteLifetime`, ~lines 467–687) are deleted. Line numbers read at bbef6c3. The `LoadSurfaceTest`, `LoadColorKeyedSurfaceTest`, `EventLoopTest`, `EventLoopWithoutEventsTest` suites stay untouched. Anonymous-namespace helpers at the top (`Pixel`, `fill`, `SurfacePtr`, `TempFile`, `writeFile`, `savePalettedBmp`, ...) that end up unused after the deletion must be deleted too (unused-function warnings fail the build).
- After this milestone, `grep -rqE 'SpriteFactory|AnimationGroup|draw\(Surface' include/Sdlx src test` must find nothing — including in comments of new code.

### Design (decided; implement exactly; names are binding because docs and tests reference them)

#### `loadTexture` (in `include/Sdlx/Sdlx.h`, defined in `src/Sdlx.cpp`)
- `Sdlx.h` adds `#include "Renderer.h"` (which brings `Texture.h`).
- `[[nodiscard]] Texture loadTexture(Renderer const &renderer, char const *filename);`
- `[[nodiscard]] Texture loadColorKeyedTexture(Renderer const &renderer, char const *filename, SDL_Color key);`
- Behavior: if `!renderer.get()` → `SDL_InvalidParamError("renderer")`, return `Texture{}` without loading the file. Else load with `loadSurface(filename)` (resp. `loadColorKeyedSurface(filename, key)`); empty surface → return `Texture{}` (SDL_GetError already set by SDL_image). Else return `Texture(renderer, image)`; the temporary `Surface` is freed when it goes out of scope (the texture has its own copy of the pixels). The color-keyed variant yields a texture whose keyed pixels have alpha 0 and whose blend mode is `SDL_BLENDMODE_BLEND`.
- Doxygen on both: result is empty on failure (call `SDL_GetError`); the texture belongs to `renderer` and reads as empty once the renderer is destroyed.

#### `TextureAtlas` (new `include/Sdlx/TextureAtlas.h`, `src/TextureAtlas.cpp`)
A copyable value class: one `Texture` (a share, so the atlas keeps the texture alive) plus an ordered list of regions; copies share the texture and copy the regions.
```cpp
class TextureAtlas
{
  public:
    //! A named rectangle of the texture, with a pivot
    struct Region
    {
        std::string name;   //!< Unique among the atlas's non-empty names; may be empty (then not findable by name)
        SDL_FRect rect;     //!< Texture pixels
        SDL_FPoint origin;  //!< Pivot, in pixels relative to rect's top-left corner (may lie outside rect)
    };
    //! A uniform grid of cells, for addGrid
    struct Grid
    {
        int columns = 0;
        int rows = 0;
        float cellWidth = 0.0f;
        float cellHeight = 0.0f;
        float offsetX = 0.0f;   //!< Left edge of the first cell
        float offsetY = 0.0f;   //!< Top edge of the first cell
        float spacingX = 0.0f;  //!< Gap between columns (>= 0)
        float spacingY = 0.0f;  //!< Gap between rows (>= 0)
        SDL_FPoint origin{0.0f, 0.0f}; //!< Pivot given to every cell
    };
    static constexpr std::size_t NPOS = static_cast<std::size_t>(-1); //!< "No region"

    TextureAtlas() = default;                       // no texture, no regions
    explicit TextureAtlas(Texture const &texture);  // keeps a share of texture

    Texture const &getTexture() const noexcept;
    explicit operator bool() const noexcept;        // true while the texture is non-empty (alive)

    std::size_t addRegion(std::string name, SDL_FRect const &rect, SDL_FPoint origin = SDL_FPoint{0.0f, 0.0f});
    std::size_t addGrid(std::string const &prefix, Grid const &grid);

    std::size_t getRegionCount() const noexcept;
    Region const *getRegion(std::size_t index) const noexcept;   // nullptr if index >= count
    Region const *getRegion(std::string_view name) const;         // nullptr if not found (or name empty)
    std::size_t indexOf(std::string_view name) const;             // NPOS if not found (or name empty)

  private:
    Texture texture_;
    std::vector<Region> regions_;
    std::map<std::string, std::size_t, std::less<>> indices_;     // heterogeneous lookup by string_view
};
```
- `addRegion`: returns the new region's index. Fails (returns `NPOS`, adds nothing, sets SDL error) when `rect.w <= 0` or `rect.h <= 0` or either is not finite (`SDL_SetError("Invalid region size")`), or when `name` is non-empty and already used (`SDL_SetError("Duplicate region name '%s'", name.c_str())`). Regions are not checked against the texture's size (the atlas may have no texture yet).
- `addGrid`: adds `rows * columns` regions in row-major order (left to right, then top to bottom). Cell (`col`, `row`) at grid index `i = row * columns + col` gets `rect = {offsetX + col * (cellWidth + spacingX), offsetY + row * (cellHeight + spacingY), cellWidth, cellHeight}`, `origin = grid.origin`, `name = prefix + std::to_string(i)` (so prefix `"walk"` gives `walk0`, `walk1`, ...; empty prefix gives `0`, `1`, ...). Returns the index of the first added region. All-or-nothing: returns `NPOS` and adds nothing if `columns <= 0`, `rows <= 0`, `cellWidth`/`cellHeight` `<= 0` or non-finite, a spacing `< 0` (`SDL_SetError("Invalid grid")`), or any generated name collides with an existing name (`Duplicate region name '<name>'`).
- No region removal, no file format, no parser.

#### `Sprite` (`include/Sdlx/Sprite.h`, `src/Sprite.cpp`; header includes `"Renderer.h"`, `"Texture.h"`, `"TextureAtlas.h"`)
A copyable value class that draws one atlas region, or a whole texture, with a `Renderer &` passed at each call (never stored: `Renderer` is move-only). Keeps what it draws from alive by holding a `Texture` share (copied from the atlas or given), plus a copy of the region's rect and origin, so a sprite outlives its atlas.
```cpp
class Sprite
{
  public:
    Sprite() = default;                                         // empty: draw fails
    explicit Sprite(Texture const &texture);                    // whole texture, origin {0,0}
    Sprite(TextureAtlas const &atlas, std::size_t region);      // empty (and SDL error set) if index invalid
    Sprite(TextureAtlas const &atlas, std::string_view name);   // empty (and SDL error set) if name not found

    void setTexture(Texture const &texture);                    // whole texture, origin reset to {0,0}
    bool setRegion(TextureAtlas const &atlas, std::size_t region);    // false + SDL error, unchanged, if invalid
    bool setRegion(TextureAtlas const &atlas, std::string_view name); // false + SDL error, unchanged, if not found
    void setSource(Texture const &texture, SDL_FRect const &rect, SDL_FPoint origin);

    Texture const &getTexture() const noexcept;
    std::optional<SDL_FRect> getSourceRect() const noexcept;   // std::nullopt = whole texture

    void setPosition(float x, float y) noexcept;  SDL_FPoint getPosition() const noexcept;  // where the pivot is drawn
    void setOrigin(float x, float y) noexcept;    SDL_FPoint getOrigin() const noexcept;    // pivot in source pixels
    bool setScale(float x, float y) noexcept;     SDL_FPoint getScale() const noexcept;     // default {1,1}
    void setRotation(double degrees) noexcept;    double getRotation() const noexcept;      // clockwise, about the pivot
    void setFlip(SDL_FlipMode flip) noexcept;     SDL_FlipMode getFlip() const noexcept;    // default SDL_FLIP_NONE
    void setColorMod(float r, float g, float b) noexcept;   // default 1,1,1
    void setAlphaMod(float alpha) noexcept;                 // default 1
    SDL_FColor getColorMod() const noexcept;                // {r, g, b, alpha}

    bool draw(Renderer &renderer) const;

  private:
    Texture texture_;
    std::optional<SDL_FRect> source_;
    SDL_FPoint origin_{0.0f, 0.0f};
    SDL_FPoint position_{0.0f, 0.0f};
    SDL_FPoint scale_{1.0f, 1.0f};
    double rotation_ = 0.0;
    SDL_FlipMode flip_ = SDL_FLIP_NONE;
    SDL_FColor color_{1.0f, 1.0f, 1.0f, 1.0f};
};
```
- Setting a region (constructor, `setRegion`, `setSource`) replaces texture, source rect AND origin (the region's origin). `setOrigin` overrides the origin until the next region change. Invalid-index error: `SDL_SetError("Invalid atlas region")`; unknown-name error: `SDL_SetError("Unknown atlas region '%.*s'", ...)`.
- `setScale`: returns `false` and leaves the scale unchanged unless both values are finite and `> 0` (mirror with `setFlip`, not negative scale). Color/alpha values are stored as given (SDL clamps when rendering).
- `draw(Renderer &renderer)`, in this order:
  1. `!renderer.get()` → `SDL_InvalidParamError("renderer")`, return `false`.
  2. `!texture_.get()` (no texture, or its renderer died) → `SDL_InvalidParamError("texture")`, return `false`.
  3. `SDL_GetRendererFromTexture(texture_.get()) != renderer.get()` → `SDL_SetError("Texture was not created with this renderer")`, return `false`.
  4. `src = source_ ? *source_ : SDL_FRect{0, 0, w, h}` with `w, h` from `texture_.getSize` (failure → return `false`).
  5. Pivot honoring flip (flip mirrors the image about the pivot, so the pivot pixel stays at `position_`): `ox = (flip_ & SDL_FLIP_HORIZONTAL) ? src.w - origin_.x : origin_.x`; `oy = (flip_ & SDL_FLIP_VERTICAL) ? src.h - origin_.y : origin_.y`; `SDL_FPoint const pivot{ox * scale_.x, oy * scale_.y};` (keep this local named `pivot`: AGENTS.md cites it as the runtime-constant style example).
  6. `SDL_FRect const dst{position_.x - pivot.x, position_.y - pivot.y, src.w * scale_.x, src.h * scale_.y};`
  7. Save the texture's current color mod (`getColorModFloat`) and alpha mod (`getAlphaModFloat`); set the sprite's (`setColorModFloat`, `setAlphaModFloat` — on a local `Texture` copy of `texture_`, or make `texture_` `mutable`, since `draw` is `const`); call `renderer.drawTextureRotated(texture, &src, &dst, rotation_, &pivot, flip_)`; restore the saved color and alpha mod whatever the draw returned; return the draw's result. Reason (document in the class comment): the color/alpha mod belongs to the texture, which other sprites, the atlas and the application share; restoring leaves it as the application set it, and SDL captures the mod at queue time, so the restore cannot affect the queued draw. The texture's blend mode and scale mode are used as they are (not managed by the sprite).
- `draw` never draws when it returns `false` at steps 1–4.

#### `SpriteAnimation` (in `Sprite.h` / `Sprite.cpp`)
An immutable animation definition shared between sprites as `std::shared_ptr<SpriteAnimation const>`: it has no setters, so sharing cannot let one owner change it under another.
```cpp
class SpriteAnimation
{
  public:
    enum class Mode { LOOP, ONCE, PING_PONG };
    //! One frame: an atlas region index and how long it shows
    struct Frame
    {
        std::size_t region;  //!< Index of a region of the atlas given to create
        double duration;     //!< Seconds, finite and >= 0
    };

    //! nullptr (SDL error set) if frames is empty, a region index is >= atlas.getRegionCount(), or a duration is
    //! negative or not finite
    [[nodiscard]] static std::shared_ptr<SpriteAnimation const> create(TextureAtlas const &atlas,
                                                                     std::vector<Frame> const &frames,
                                                                     Mode mode = Mode::LOOP);
    Mode getMode() const noexcept;
    std::vector<Frame> const &getFrames() const noexcept;
    std::size_t getFrameCount() const noexcept;
    TextureAtlas::Region const &getFrameRegion(std::size_t index) const;  // precondition index < count (assert)
    Texture const &getTexture() const noexcept;   // share of the atlas texture, taken at create
    double getDuration() const noexcept;          // D = sum of durations (one forward pass)
    double getCycleDuration() const noexcept;     // see below
    std::size_t frameAt(double time) const noexcept; // frame index shown at time t in [0, cycle], rules below

  private:
    SpriteAnimation(...);   // only create constructs (std::shared_ptr<SpriteAnimation const>(new SpriteAnimation(...)))
    Mode mode_;
    std::vector<Frame> frames_;
    std::vector<TextureAtlas::Region> regions_;   // copied from the atlas at create, parallel to frames_
    std::vector<double> starts_;                  // starts_[i] = sum of durations of frames 0..i-1
    double duration_;
    double cycle_;
    Texture texture_;
};
```
- Errors in `create`: `SDL_SetError("Animation has no frames")`, `SDL_SetError("Invalid atlas region")`, `SDL_SetError("Invalid frame duration")`. The animation copies the regions and shares the texture, so it outlives the atlas.
- Let `n` = frame count, `d[i]` durations, `D` = total. Cycle: `LOOP` and `ONCE`: `D`. `PING_PONG`: play order `0, 1, ..., n-1, n-2, ..., 1`, then repeat — every frame plays once per pass and the end frames are NOT doubled; cycle = `2*D - d[0] - d[n-1]` for `n >= 2`, `D` for `n == 1`.
- `frameAt(t)` (O(log n) with `std::upper_bound`/`std::lower_bound` over `starts_`; never iterates per elapsed cycle):
  - If `D == 0`: `0` for `LOOP`/`PING_PONG`, `n-1` for `ONCE`.
  - `ONCE` with `t >= D`: `n-1`.
  - Forward (`t < D`, any mode): the frame whose half-open interval `[starts_[i], starts_[i] + d[i])` contains `t` = `(upper_bound(starts_, t) - starts_.begin()) - 1`. Zero-duration frames are never shown by time.
  - `PING_PONG` backward (`D <= t < cycle`): `u = t - D`, `s = starts_[n-1] - u`; frame `j = (lower_bound(starts_, s) - starts_.begin()) - 1` (frame `j`, `1 <= j <= n-2`, shows for `u` in `[starts_[n-1] - starts_[j+1], starts_[n-1] - starts_[j])`).

#### `AnimatedSprite` (in `Sprite.h` / `Sprite.cpp`)
`class AnimatedSprite : public Sprite` (non-virtual; copyable; copies share the animation). It keeps the base `Sprite`'s texture, source rect and origin equal to the current frame's region: they are replaced (via `setSource(animation->getTexture(), region.rect, region.origin)`) whenever the current frame index changes and whenever an animation is set, so `Sprite::draw` (also through a `Sprite &`) draws the current frame and no virtual function is needed. The inherited `setTexture`/`setRegion`/`setSource`/`setOrigin` are overwritten at the next frame change (document this).
```cpp
class AnimatedSprite : public Sprite
{
  public:
    AnimatedSprite() = default;   // no animation: draws nothing (draw returns false, "Parameter 'texture' is invalid")
    explicit AnimatedSprite(std::shared_ptr<SpriteAnimation const> animation);

    void setAnimation(std::shared_ptr<SpriteAnimation const> animation); // time 0, playing; nullptr clears the sprite
    std::shared_ptr<SpriteAnimation const> const &getAnimation() const noexcept;

    void play() noexcept;          // resume advancing (does not rewind a finished ONCE animation)
    void pause() noexcept;         // advance() then does nothing
    bool isPlaying() const noexcept;
    void restart();                // time 0 and playing
    void advance(double seconds);  // no-op if paused, no animation, or seconds negative or not finite
    bool seekTime(double seconds); // false (unchanged) if no animation or seconds negative or not finite
    bool seekFrame(std::size_t index); // false (unchanged) if no animation or index >= frame count; time = start of frame
    double getTime() const noexcept;   // position within the cycle, seconds
    std::size_t getFrameIndex() const noexcept;  // index into getFrames(); 0 with no animation
    bool isFinished() const noexcept;  // ONCE and time >= D; false otherwise and with no animation

  private:
    std::shared_ptr<SpriteAnimation const> animation_;
    double time_ = 0.0;
    std::size_t frame_ = 0;
    bool playing_ = true;
};
```
- A constructed or newly set animation starts at time 0, playing.
- Time update (constant time for any step): with `C` = cycle: `LOOP`/`PING_PONG`: `time_ = C > 0 ? std::fmod(time_ + seconds, C) : 0`; `ONCE`: `time_ = std::min(time_ + seconds, D)`. `seekTime(s)` applies the same reduction/clamp to `s` itself (`LOOP`/`PING_PONG`: `fmod(s, C)` or 0; `ONCE`: `min(s, D)`). After every change, `frame_ = animation_->frameAt(time_)`, and the base sprite's region is updated if `frame_` changed.
- Zero-length animation (`D == 0`): `advance` returns at once (no loop), frame stays 0 (`LOOP`/`PING_PONG`) or is `n-1` and `isFinished()` is true (`ONCE`).

### Tests (Deliverable 7)
- Headless: no window, no `SDL_Init` needed for software rendering. Pattern (see `TextureWithRendererTest` in `test/TextureTest.cpp`): an in-memory target `Sdlx::Surface target(32, 32, SDL_PIXELFORMAT_RGBA32)` (size per test), `Sdlx::Renderer renderer(target)`, clear to opaque black, draw, `renderer.flush()`, then read with `target.readPixel(x, y, r, g, b, a)`.
- Atlas texture: generate a small `SDL_PIXELFORMAT_RGBA32` surface in code (cells of distinct solid colors, and at least one cell whose halves/quadrants differ so flip and rotation are observable), `Sdlx::Texture(renderer, surface)`, `setScaleMode(SDL_SCALEMODE_NEAREST)`. No image files, except `loadTexture` tests, which write a BMP with `Surface::saveBMP` into a temp directory (`std::filesystem::temp_directory_path()`, unique file name, removed afterwards; see `TempFile` in `test/SdlxTest.cpp`) and load it back.
- Check interior pixels (at least 1 px from region edges); for alpha/color modulation allow a tolerance of ±2 per channel.
- Time tests use values in the middle of frames, not exactly on boundaries, except tests that deliberately check boundary rules (`[start, start + d)`).
- Suite names (ctest regex `^(LoadTexture|TextureAtlas|Sprite|AnimatedSprite)` must match them): `LoadTextureTest` and `LoadTextureColorKeyedTest` (in `test/SdlxTest.cpp`, next to the `LoadSurfaceTest` suites); `TextureAtlasTest` (file `test/TextureAtlasTest.cpp`); `SpriteTest` and `SpriteLifetime` (file `test/SpriteTest.cpp`); `SpriteAnimationTest` and `AnimatedSpriteTest` (file `test/AnimatedSpriteTest.cpp`, entirely new content). Lifetime suites start with `SpriteLifetime` (e.g. `SpriteLifetime`, `SpriteLifetimeAnimated`, `SpriteLifetimeSdlBehavior`). Every new suite name must start with `LoadTexture`, `TextureAtlas`, `Sprite` or `AnimatedSprite`.
- Required coverage:
  - `loadTexture`: loads a BMP, drawn pixels match; missing file → empty texture and non-empty `SDL_GetError`; empty renderer → empty texture with `Parameter 'renderer' is invalid`; the returned texture belongs to the renderer (`SDL_GetRendererFromTexture`) with refcount 1; color-keyed: keyed pixels draw nothing (target keeps its clear color), others draw.
  - `TextureAtlas`: add/lookup by name and index, `NPOS`/nullptr for misses, duplicate name rejected, invalid size rejected, empty names allowed and not findable, grid rects/names/origin/order/offset/spacing, grid all-or-nothing on collision and invalid input, copy shares the texture (`texture->refcount` rises), atlas keeps its texture alive after the caller's `Texture` is reset.
  - `Sprite`: draws a region at position minus pivot; whole texture; origin/pivot; scale (nearest); rotation 90/180 about the pivot; horizontal, vertical and both flips (pivot pixel stays at position); color mod and alpha mod change drawn pixels; the texture's own color/alpha mod are unchanged after `draw` (and the drawn pixel still shows the sprite's mod after flush — `SpriteLifetimeSdlBehavior`); invalid region/name → empty sprite; `setScale` rejects non-positive; draw with another renderer → `false`, nothing drawn, `Texture was not created with this renderer`; default sprite → `false`.
  - `SpriteAnimation`/`AnimatedSprite`: `create` failures; frame mapping for LOOP, ONCE (finished, holds last frame), PING_PONG (order 0,1,2,1,0,... for 3 frames, end frames not doubled; 1- and 2-frame cases); zero-duration frames skipped; zero-length animation (all durations 0) does not hang and follows the rules; huge `advance` (e.g. 1e6 s + mid-frame offset) lands on the `fmod`-predicted frame; negative/NaN/infinite steps ignored; play/pause/restart; `seekTime` and `seekFrame` (including invalid); `isFinished`; draws the current frame's region (pixel check); per-frame region origin applied; copies share the animation (`use_count`).
  - `SpriteLifetime...`: sprite keeps its texture alive after the atlas and the caller's texture are gone; animation keeps the texture and regions after the atlas is gone; `AnimatedSprite` keeps its animation alive (`std::weak_ptr` watch); after the renderer is destroyed (`Renderer::reset()`) or after `SDL_Quit()`, `draw` returns `false` and destroying the sprite/atlas/animation afterwards is safe.

### Documentation (Deliverable 8 and the doc constraints)
- `README.md`:
  - `## Status`: replace the bullet starting `- 2D sprites and time-based sprite animation (\`Sprite\`, \`AnimatedSprite\`) that blit from a sheet \`Surface\`` with one describing `loadTexture`/`loadColorKeyedTexture`, `TextureAtlas` (named regions in code, grids, keeps its texture alive), `Sprite` (draws a region or a texture with a `Renderer`: position, pivot, scale, rotation, flip, color/alpha mod) and `AnimatedSprite` (shared immutable `SpriteAnimation`: loop, once, ping-pong).
  - `### Example`: replace the code block (which uses `loadColorKeyedSurface("sprites.png", ...)`, `Sdlx::Sprite sprite(sheet, SDL_Rect{...})`, `sprite.draw(screen)`) with the new API, e.g.:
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
- `AGENTS.md`:
  - First paragraph: after the RAII-wrapper list sentence, state that `TextureAtlas`, `Sprite`, `SpriteAnimation` and `AnimatedSprite` are value classes that draw through a `Renderer` (they are not RAII wrappers).
  - Bullet `- **Helpers return and hold wrappers:**` keeps only its `loadSurface`/`loadColorKeyedSurface` content and the sentence about `makeColor`/`makeRect` (use `SDL_Color{r, g, b, 255}` and `SDL_Rect{x, y, w, h}`); delete everything about `Sprite`, sheets, `draw` taking a `Surface &`, `AnimatedSprite`, `AnimationGroup`, `advanceTime`.
  - Delete the bullets `- **\`advanceTime\`:**` and `- **An \`AnimatedSprite\` may have no image:**`; replace them with one bullet `- **Texture sprites (\`Sdlx.h\` \`loadTexture\`, \`TextureAtlas.h\`, \`Sprite.h\`):**` covering: `loadTexture`/`loadColorKeyedTexture` (renderer checked first, SDL_image private, empty on failure); `TextureAtlas` keeps a texture share, regions in code only (no file format), unique non-empty names, grid order/naming, all-or-nothing; `Sprite` holds a `Texture` share plus copied rect/origin (outlives its atlas), takes `Renderer &` at each `draw` (move-only renderer), the four checks and their SDL messages (`CHECK_PARAM`-only in SDL), pivot/flip/rotation formula, sets and restores the texture's color/alpha mod because the texture is shared and SDL captures the mod at queue time; `SpriteAnimation` immutable, made only by `create`, shared as `std::shared_ptr<SpriteAnimation const>`, copies regions; cycle and ping-pong order without doubled ends; `AnimatedSprite` time model (`fmod` / clamp, constant time, zero-length safe), frame change rewrites the base sprite's source and origin, no virtual `draw`.
  - `**Style:**` bullet: replace examples that no longer exist: `(\`frameTime_\`, \`rect_\`)` → `(\`time_\`, \`position_\`)`; `(\`MODE_LOOP\`, \`BLACK\`)` → `(\`PING_PONG\`, \`BLACK\`)`; `(\`imageIndex\`)` → `(\`pivot\`)`; plain structs `(\`Frame\`, \`Animation\`, \`AnimationGroup\`)` → `(\`TextureAtlas::Region\`, \`TextureAtlas::Grid\`, \`SpriteAnimation::Frame\`)`. `AnimatedSprite` stays as the PascalCase example.
- `DEVELOPMENT.md` `## Architecture`: `- **Helpers** (\`Sdlx.h\`)` line gains `loadTexture`/`loadColorKeyedTexture` (returns a `Texture`); replace the 2-line `- **Sprites** (\`Sprite.h\`): ...` bullet with one line for `Sprite`/`SpriteAnimation`/`AnimatedSprite` and add one line `- **TextureAtlas** (\`TextureAtlas.h\`): ...`. Nothing about progress.
- `docs/sdl-exclusions.txt`: no change (no SDL header is taken over).

## Constraints
- Design from scratch: do not keep, adapt or imitate the old sprites' API, behavior or quirks (doubled ping-pong end frame, `MODE_ONCE` freezing at the start of the last frame, `SpriteFactory`, virtual `draw`, `Surface` sheets).
- Atlas regions are defined in code only: no file format, no parser, no new dependency.
- SDL3_image stays private: no `<SDL3_image/...>` include in any file under `include/Sdlx/`.
- Public headers never include internal `src/` headers; every public header compiles on its own.
- No raw pointer to a wrapper stored anywhere; `Renderer` is passed by reference to `draw`, never stored.
- Tests: headless; no existing test outside the old sprite suites is weakened or deleted; `LoadSurfaceTest`, `LoadColorKeyedSurfaceTest` and the event loop suites in `test/SdlxTest.cpp` stay unchanged. Existing tests are not converted to new helpers.
- No change to `project(... VERSION ...)`, `CMakePresets.json`, CI workflows, anything under `build/` or `out/`. Nothing is pushed. No `sudo`.
- One build at a time on the host (memory).
- An SDL behavior that contradicts this brief is a finding: stop and report it, never work around it silently.

## Assumptions
- Milestones 1 (Hints, Log, ErrorSaver) and 2 (Renderer/Surface state guards) are merged into the working branch's base (`bbef6c3`).
- The SDL 3.4.20 facts listed in Context hold (they were read from the pinned source); tests assert the ones the design depends on.
- `build/_deps/{sdl3-src,sdl3_image-src,googletest-src}` exist in the primary checkout, so worktree builds need no network; WSL has its own dependency cache from earlier milestones.

## Out of scope
- An atlas file format; loading sprite or animation data from files; texture packing.
- Any change to `loadSurface`, `loadColorKeyedSurface`, `eventLoop`, `Texture`, `Renderer`, or other existing classes.
- SDL_image beyond its current private use (`IMG_Load`); SDL_ttf; SDL_mixer.
- Texture-level guards (saving/restoring texture state as a public class); sprite batching; tilemaps; `BitmapFont`.
- Version bumps, releases, CI changes, clang-format/clang-tidy/Doxygen as gates.

## Definition of Done (project)
```dod
# Windows build and all tests
cmd: bash tools/build-and-test.sh
expect: exit 0
# Linux build and all tests in WSL
cmd: bash tools/check-linux.sh
expect: exit 0
# The Surface-based sprites are gone
cmd: ! grep -rqE 'SpriteFactory|AnimationGroup|draw\(Surface' include/Sdlx src test
expect: exit 0
# Sprites draw with a Renderer
cmd: grep -q 'Renderer' include/Sdlx/Sprite.h
expect: exit 0
# New tests exist and pass
cmd: ctest --test-dir build -C Release -R '^(LoadTexture|TextureAtlas|Sprite|AnimatedSprite)' --no-tests=error
expect: exit 0
# Atlas header is listed and everything is documented
cmd: grep -q 'TextureAtlas\.h' CMakeLists.txt && grep -q 'TextureAtlas' README.md && grep -q 'TextureAtlas' AGENTS.md && grep -q 'TextureAtlas' DEVELOPMENT.md
expect: exit 0
# Old AGENTS.md sprite rules are gone
cmd: ! grep -q 'plays the end frame twice' AGENTS.md
expect: exit 0
```
