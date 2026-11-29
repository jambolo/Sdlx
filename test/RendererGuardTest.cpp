// Tests for the nested Renderer state guards: TargetGuard, DrawColorGuard, DrawBlendModeGuard, ViewportGuard,
// ClipRectGuard, ScaleGuard and ColorScaleGuard. Each saves a renderer setting, sets a new one, and restores the saved
// one when it ends, only while its renderer is alive.
//
// Most tests run on a software renderer that draws to an in-memory surface. The lifetime tests that need video use
// SDL's dummy driver. A test that ends a guard after its renderer died sets SDL's error to "unchanged" first and checks
// it afterwards: a guard that made an SDL call (or failed to preserve the error) would change it.
//
// The behavior shared by all seven guards is written once, as function templates over a "kind" that knows how to make
// the guard, set the same value directly, and read the state the guard changes.

#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::Renderer;
using Sdlx::Surface;
using Sdlx::Texture;
using Sdlx::Window;

namespace
{

template <class G, class... Args>
constexpr bool followsGuardRules()
{
    return !std::is_copy_constructible_v<G> && !std::is_copy_assignable_v<G> &&
           std::is_nothrow_move_constructible_v<G> && std::is_nothrow_move_assignable_v<G> &&
           std::is_nothrow_default_constructible_v<G> && !std::is_constructible_v<G, Renderer &&, Args...> &&
           !std::is_constructible_v<G, Renderer const &, Args...> && !std::is_convertible_v<G, bool> &&
           std::is_constructible_v<G, Renderer &, Args...>;
}

static_assert(followsGuardRules<Renderer::TargetGuard, Texture const &>(), "TargetGuard rules");
static_assert(followsGuardRules<Renderer::DrawColorGuard, Uint8, Uint8, Uint8, Uint8>(), "DrawColorGuard rules");
static_assert(followsGuardRules<Renderer::DrawColorGuard, SDL_FColor const &>(), "DrawColorGuard (float) rules");
static_assert(followsGuardRules<Renderer::DrawBlendModeGuard, SDL_BlendMode>(), "DrawBlendModeGuard rules");
static_assert(followsGuardRules<Renderer::ViewportGuard, SDL_Rect const *>(), "ViewportGuard rules");
static_assert(followsGuardRules<Renderer::ClipRectGuard, SDL_Rect const *>(), "ClipRectGuard rules");
static_assert(followsGuardRules<Renderer::ScaleGuard, float, float>(), "ScaleGuard rules");
static_assert(followsGuardRules<Renderer::ColorScaleGuard, float>(), "ColorScaleGuard rules");

constexpr int SIZE = 8;
constexpr int TEX_SIZE = 4;

// A renderer (on an in-memory surface, or on a hidden window) and two render target textures
struct World
{
    explicit World(bool useWindow = false) : surface(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32)
    {
        if (useWindow)
        {
            window = std::make_unique<Window>("w", 16, 16, SDL_WINDOW_HIDDEN);
            renderer = Renderer(*window, SDL_SOFTWARE_RENDERER);
        }
        else
        {
            renderer = Renderer(surface);
        }
        tex1 = renderer.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, TEX_SIZE, TEX_SIZE);
        tex2 = renderer.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, TEX_SIZE, TEX_SIZE);
    }

    bool ready() const { return surface && renderer && tex1 && tex2 && (window == nullptr || *window); }

    // Returns the color of a pixel of the surface (the output) after drawing finishes
    SDL_Color px(int x, int y)
    {
        renderer.flush();
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(surface.readPixel(x, y, color.r, color.g, color.b, color.a));
        return color;
    }

    // Clears the current target to black
    void blank()
    {
        EXPECT_TRUE(renderer.setDrawColor(0, 0, 0, 255));
        EXPECT_TRUE(renderer.clear());
    }

    // Fills the current target's viewport, clipped by the clip rect, with a color
    void fillAll(Uint8 r, Uint8 g, Uint8 b)
    {
        EXPECT_TRUE(renderer.setDrawColor(r, g, b, 255));
        EXPECT_TRUE(renderer.fillRect(nullptr));
    }

    Surface surface;
    std::unique_ptr<Window> window;
    Renderer renderer;
    Texture tex1;
    Texture tex2;
};

void expectColor(SDL_Color actual, Uint8 r, Uint8 g, Uint8 b)
{
    EXPECT_EQ(actual.r, r);
    EXPECT_EQ(actual.g, g);
    EXPECT_EQ(actual.b, b);
}

void expectRect(SDL_Rect const &actual, SDL_Rect const &expected)
{
    EXPECT_EQ(actual.x, expected.x);
    EXPECT_EQ(actual.y, expected.y);
    EXPECT_EQ(actual.w, expected.w);
    EXPECT_EQ(actual.h, expected.h);
}

SDL_Rect viewportOf(Renderer const &r)
{
    SDL_Rect rect{0, 0, 0, 0};
    EXPECT_TRUE(r.getViewport(rect));
    return rect;
}

SDL_Rect clipRectOf(Renderer const &r)
{
    SDL_Rect rect{0, 0, 0, 0};
    EXPECT_TRUE(r.getClipRect(rect));
    return rect;
}

std::array<float, 4> drawColorOf(Renderer const &r)
{
    std::array<float, 4> c{0.0f, 0.0f, 0.0f, 0.0f};
    EXPECT_TRUE(r.getDrawColorFloat(c[0], c[1], c[2], c[3]));
    return c;
}

using State = std::vector<double>;

// The kinds. For each, variant 1 and 2 are two different values that differ from the renderer's initial state.
// make(...) makes the guard for a variant, set(...) sets the same value directly, state(...) reads the setting.

struct TargetKind
{
    using Guard = Renderer::TargetGuard;
    static constexpr char const *NAME = "TargetGuard";

    static Guard make(Renderer &r, World &w, int variant) { return Guard(r, variant == 1 ? w.tex1 : w.tex2); }

    static void set(Renderer &r, World &w, int variant) { r.setTarget(variant == 1 ? w.tex1 : w.tex2); }

    static State state(Renderer &r)
    {
        return {static_cast<double>(reinterpret_cast<std::uintptr_t>(r.getTarget().get()))};
    }
};

struct DrawColorKind
{
    using Guard = Renderer::DrawColorGuard;
    static constexpr char const *NAME = "DrawColorGuard";

    static Guard make(Renderer &r, World &, int variant)
    {
        if (variant == 1)
        {
            return Guard(r, SDL_FColor{0.25f, 0.5f, 0.75f, 1.0f});
        }
        return Guard(r, 10, 20, 30, 255);
    }

    static void set(Renderer &r, World &, int variant)
    {
        if (variant == 1)
        {
            r.setDrawColorFloat(0.25f, 0.5f, 0.75f, 1.0f);
        }
        else
        {
            r.setDrawColor(10, 20, 30, 255);
        }
    }

    static State state(Renderer &r)
    {
        std::array<float, 4> const c = drawColorOf(r);
        return {c[0], c[1], c[2], c[3]};
    }
};

struct BlendModeKind
{
    using Guard = Renderer::DrawBlendModeGuard;
    static constexpr char const *NAME = "DrawBlendModeGuard";

    static Guard make(Renderer &r, World &, int variant)
    {
        return Guard(r, variant == 1 ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_MOD);
    }

    static void set(Renderer &r, World &, int variant)
    {
        r.setDrawBlendMode(variant == 1 ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_MOD);
    }

    static State state(Renderer &r)
    {
        SDL_BlendMode mode = SDL_BLENDMODE_INVALID;
        EXPECT_TRUE(r.getDrawBlendMode(mode));
        return {static_cast<double>(mode)};
    }
};

SDL_Rect const RECT1{1, 1, 4, 4};
SDL_Rect const RECT2{2, 2, 3, 3};

struct ViewportKind
{
    using Guard = Renderer::ViewportGuard;
    static constexpr char const *NAME = "ViewportGuard";

    static Guard make(Renderer &r, World &, int variant) { return Guard(r, variant == 1 ? &RECT1 : &RECT2); }

    static void set(Renderer &r, World &, int variant) { r.setViewport(variant == 1 ? &RECT1 : &RECT2); }

    static State state(Renderer &r)
    {
        SDL_Rect const v = viewportOf(r);
        return {r.isViewportSet() ? 1.0 : 0.0, double(v.x), double(v.y), double(v.w), double(v.h)};
    }
};

struct ClipRectKind
{
    using Guard = Renderer::ClipRectGuard;
    static constexpr char const *NAME = "ClipRectGuard";

    static Guard make(Renderer &r, World &, int variant) { return Guard(r, variant == 1 ? &RECT1 : &RECT2); }

    static void set(Renderer &r, World &, int variant) { r.setClipRect(variant == 1 ? &RECT1 : &RECT2); }

    static State state(Renderer &r)
    {
        SDL_Rect const c = clipRectOf(r);
        return {r.isClipEnabled() ? 1.0 : 0.0, double(c.x), double(c.y), double(c.w), double(c.h)};
    }
};

struct ScaleKind
{
    using Guard = Renderer::ScaleGuard;
    static constexpr char const *NAME = "ScaleGuard";

    static Guard make(Renderer &r, World &, int variant)
    {
        return variant == 1 ? Guard(r, 2.0f, 3.0f) : Guard(r, 4.0f, 5.0f);
    }

    static void set(Renderer &r, World &, int variant)
    {
        if (variant == 1)
        {
            r.setScale(2.0f, 3.0f);
        }
        else
        {
            r.setScale(4.0f, 5.0f);
        }
    }

    static State state(Renderer &r)
    {
        float x = 0.0f;
        float y = 0.0f;
        EXPECT_TRUE(r.getScale(x, y));
        return {x, y};
    }
};

struct ColorScaleKind
{
    using Guard = Renderer::ColorScaleGuard;
    static constexpr char const *NAME = "ColorScaleGuard";

    static Guard make(Renderer &r, World &, int variant) { return Guard(r, variant == 1 ? 0.5f : 0.25f); }

    static void set(Renderer &r, World &, int variant) { r.setColorScale(variant == 1 ? 0.5f : 0.25f); }

    static State state(Renderer &r)
    {
        float s = 0.0f;
        EXPECT_TRUE(r.getColorScale(s));
        return {s};
    }
};

// Calls a function template once for each kind
#define FOR_EACH_KIND(FUNC, ...)                                                                                       \
    FUNC<TargetKind>(__VA_ARGS__);                                                                                     \
    FUNC<DrawColorKind>(__VA_ARGS__);                                                                                  \
    FUNC<BlendModeKind>(__VA_ARGS__);                                                                                  \
    FUNC<ViewportKind>(__VA_ARGS__);                                                                                   \
    FUNC<ClipRectKind>(__VA_ARGS__);                                                                                   \
    FUNC<ScaleKind>(__VA_ARGS__);                                                                                      \
    FUNC<ColorScaleKind>(__VA_ARGS__)

template <class K>
void checkRestores()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    {
        typename K::Guard g = K::make(w.renderer, w, 1);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_NE(K::state(w.renderer), s0);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_EQ(K::state(w.renderer), s0);
}

template <class K>
void checkNests()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    State s1;
    {
        typename K::Guard outer = K::make(w.renderer, w, 1);
        ASSERT_TRUE(outer) << SDL_GetError();
        s1 = K::state(w.renderer);
        {
            typename K::Guard inner = K::make(w.renderer, w, 2);
            ASSERT_TRUE(inner) << SDL_GetError();
            EXPECT_NE(K::state(w.renderer), s1);
        }
        EXPECT_EQ(K::state(w.renderer), s1);
    }
    EXPECT_EQ(K::state(w.renderer), s0);
}

template <class K>
void checkDefault()
{
    SCOPED_TRACE(K::NAME);
    typename K::Guard g;
    EXPECT_FALSE(g);
    SDL_SetError("unchanged");
    g.reset();
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

template <class K>
void checkMoveConstruction()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    typename K::Guard a = K::make(w.renderer, w, 1);
    ASSERT_TRUE(a) << SDL_GetError();
    State const s1 = K::state(w.renderer);
    {
        typename K::Guard b(std::move(a));
        EXPECT_FALSE(a);
        EXPECT_TRUE(b);
        EXPECT_EQ(K::state(w.renderer), s1);
    }
    EXPECT_EQ(K::state(w.renderer), s0);
    // The moved-from guard restores nothing: the setting changed meanwhile stays
    K::set(w.renderer, w, 2);
    State const changed = K::state(w.renderer);
    EXPECT_NE(changed, s0);
    SDL_SetError("unchanged");
    a.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_EQ(K::state(w.renderer), changed);
}

template <class K>
void checkMoveAssignment()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    typename K::Guard a = K::make(w.renderer, w, 1);
    ASSERT_TRUE(a) << SDL_GetError();
    State const s1 = K::state(w.renderer);
    typename K::Guard b = K::make(w.renderer, w, 2);
    ASSERT_TRUE(b) << SDL_GetError();
    EXPECT_NE(K::state(w.renderer), s1);

    // The assigned-to guard restores its saved value first; then it holds the other guard's
    a = std::move(b);
    EXPECT_EQ(K::state(w.renderer), s0);
    EXPECT_FALSE(b);
    EXPECT_TRUE(a);
    a.reset();
    EXPECT_FALSE(a);
    EXPECT_EQ(K::state(w.renderer), s1);
}

template <class K>
void checkReset()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    typename K::Guard g = K::make(w.renderer, w, 1);
    ASSERT_TRUE(g) << SDL_GetError();
    SDL_SetError("unchanged");
    g.reset();
    EXPECT_FALSE(g);
    EXPECT_EQ(K::state(w.renderer), s0);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    // A second reset changes nothing
    K::set(w.renderer, w, 2);
    State const changed = K::state(w.renderer);
    g.reset();
    EXPECT_EQ(K::state(w.renderer), changed);
}

template <class K>
void checkEmptyRenderer()
{
    SCOPED_TRACE(K::NAME);
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    Renderer empty;
    SDL_SetError("unchanged");
    {
        typename K::Guard g = K::make(empty, w, 1);
        EXPECT_FALSE(g);
        EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
    EXPECT_EQ(K::state(w.renderer), s0);
}

} // namespace

TEST(RendererGuardTest, EveryGuardRestoresTheSavedValue)
{
    FOR_EACH_KIND(checkRestores);
}

TEST(RendererGuardTest, GuardsOfOneKindNest)
{
    FOR_EACH_KIND(checkNests);
}

TEST(RendererGuardTest, DefaultGuardIsEmpty)
{
    FOR_EACH_KIND(checkDefault);
}

TEST(RendererGuardTest, MoveConstruction)
{
    FOR_EACH_KIND(checkMoveConstruction);
}

TEST(RendererGuardTest, MoveAssignment)
{
    FOR_EACH_KIND(checkMoveAssignment);
}

TEST(RendererGuardTest, ResetRestoresNow)
{
    FOR_EACH_KIND(checkReset);
}

TEST(RendererGuardTest, EmptyRendererFails)
{
    FOR_EACH_KIND(checkEmptyRenderer);
}

TEST(RendererGuardTest, DrawColorGuardRestoresNonByteFloats)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setDrawColorFloat(0.25f, 0.125f, 0.5f, 0.75f));
    {
        Renderer::DrawColorGuard g(r, SDL_FColor{0.5f, 0.625f, 0.0625f, 1.0f});
        ASSERT_TRUE(g) << SDL_GetError();
        std::array<float, 4> const c = drawColorOf(r);
        EXPECT_EQ(c[0], 0.5f);
        EXPECT_EQ(c[1], 0.625f);
        EXPECT_EQ(c[2], 0.0625f);
        EXPECT_EQ(c[3], 1.0f);
    }
    std::array<float, 4> const c = drawColorOf(r);
    EXPECT_EQ(c[0], 0.25f);
    EXPECT_EQ(c[1], 0.125f);
    EXPECT_EQ(c[2], 0.5f);
    EXPECT_EQ(c[3], 0.75f);
}

TEST(RendererGuardTest, DrawColorGuardByteConstructor)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setDrawColorFloat(0.25f, 0.125f, 0.5f, 0.75f));
    {
        Renderer::DrawColorGuard g(r, 255, 51, 0, 102);
        ASSERT_TRUE(g) << SDL_GetError();
        std::array<float, 4> const c = drawColorOf(r);
        EXPECT_FLOAT_EQ(c[0], 1.0f);
        EXPECT_FLOAT_EQ(c[1], 51.0f / 255.0f);
        EXPECT_FLOAT_EQ(c[2], 0.0f);
        EXPECT_FLOAT_EQ(c[3], 102.0f / 255.0f);
    }
    std::array<float, 4> const c = drawColorOf(r);
    EXPECT_EQ(c[0], 0.25f);
    EXPECT_EQ(c[1], 0.125f);
    EXPECT_EQ(c[2], 0.5f);
    EXPECT_EQ(c[3], 0.75f);
}

TEST(RendererGuardTest, DrawColorGuardPixels)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    w.blank();
    ASSERT_TRUE(r.setDrawColor(255, 0, 0, 255));
    {
        Renderer::DrawColorGuard g(r, 0, 255, 0, 255);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.fillRect(nullptr));
        expectColor(w.px(0, 0), 0, 255, 0);
    }
    EXPECT_TRUE(r.fillRect(nullptr));
    expectColor(w.px(0, 0), 255, 0, 0);
    expectColor(w.px(SIZE - 1, SIZE - 1), 255, 0, 0);
}

TEST(RendererGuardTest, BlendModeGuardValues)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setDrawBlendMode(SDL_BLENDMODE_BLEND));
    SDL_BlendMode mode = SDL_BLENDMODE_INVALID;
    {
        Renderer::DrawBlendModeGuard g(r, SDL_BLENDMODE_ADD);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.getDrawBlendMode(mode));
        EXPECT_EQ(mode, SDL_BLENDMODE_ADD);
    }
    EXPECT_TRUE(r.getDrawBlendMode(mode));
    EXPECT_EQ(mode, SDL_BLENDMODE_BLEND);
}

TEST(RendererGuardTest, ViewportGuardValues)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;

    // Unset restores unset
    EXPECT_FALSE(r.isViewportSet());
    {
        Renderer::ViewportGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.isViewportSet());
        expectRect(viewportOf(r), RECT2);
    }
    EXPECT_FALSE(r.isViewportSet());

    // Set restores the same rectangle
    ASSERT_TRUE(r.setViewport(&RECT1));
    {
        Renderer::ViewportGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        expectRect(viewportOf(r), RECT2);
    }
    EXPECT_TRUE(r.isViewportSet());
    expectRect(viewportOf(r), RECT1);

    // nullptr means the whole target
    {
        Renderer::ViewportGuard g(r, nullptr);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_FALSE(r.isViewportSet());
        expectRect(viewportOf(r), SDL_Rect{0, 0, SIZE, SIZE});
    }
    EXPECT_TRUE(r.isViewportSet());
    expectRect(viewportOf(r), RECT1);
}

TEST(RendererGuardTest, ViewportGuardPixels)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;

    // Original viewport unset: the whole target again afterwards
    w.blank();
    {
        Renderer::ViewportGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        w.fillAll(255, 0, 0);
        expectColor(w.px(2, 2), 255, 0, 0);
        expectColor(w.px(4, 4), 255, 0, 0);
        expectColor(w.px(1, 1), 0, 0, 0);
        expectColor(w.px(5, 5), 0, 0, 0);
    }
    w.fillAll(0, 0, 255);
    expectColor(w.px(0, 0), 0, 0, 255);
    expectColor(w.px(SIZE - 1, SIZE - 1), 0, 0, 255);

    // Original viewport set: the same area afterwards
    ASSERT_TRUE(r.setViewport(&RECT1));
    w.blank();
    {
        // clear ignores the viewport, so this blanked everything
        Renderer::ViewportGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
    }
    w.fillAll(255, 0, 0);
    expectColor(w.px(1, 1), 255, 0, 0);
    expectColor(w.px(4, 4), 255, 0, 0);
    expectColor(w.px(0, 0), 0, 0, 0);
    expectColor(w.px(5, 5), 0, 0, 0);
}

TEST(RendererGuardTest, ClipRectGuardValues)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;

    // Clipping off restores off
    EXPECT_FALSE(r.isClipEnabled());
    {
        Renderer::ClipRectGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.isClipEnabled());
        expectRect(clipRectOf(r), RECT2);
    }
    EXPECT_FALSE(r.isClipEnabled());

    // Clipping on restores the same rectangle
    ASSERT_TRUE(r.setClipRect(&RECT1));
    {
        Renderer::ClipRectGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        expectRect(clipRectOf(r), RECT2);
    }
    EXPECT_TRUE(r.isClipEnabled());
    expectRect(clipRectOf(r), RECT1);

    // nullptr turns clipping off
    {
        Renderer::ClipRectGuard g(r, nullptr);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_FALSE(r.isClipEnabled());
    }
    EXPECT_TRUE(r.isClipEnabled());
    expectRect(clipRectOf(r), RECT1);
}

TEST(RendererGuardTest, ClipRectGuardPixels)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;

    // Clipping off originally: no clipping afterwards
    w.blank();
    {
        Renderer::ClipRectGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
        w.fillAll(255, 0, 0);
        expectColor(w.px(2, 2), 255, 0, 0);
        expectColor(w.px(1, 1), 0, 0, 0);
        expectColor(w.px(5, 5), 0, 0, 0);
    }
    w.fillAll(0, 0, 255);
    expectColor(w.px(0, 0), 0, 0, 255);
    expectColor(w.px(SIZE - 1, SIZE - 1), 0, 0, 255);

    // Clipping on originally: the same area afterwards
    ASSERT_TRUE(r.setClipRect(&RECT1));
    w.blank();
    {
        Renderer::ClipRectGuard g(r, &RECT2);
        ASSERT_TRUE(g) << SDL_GetError();
    }
    w.fillAll(255, 0, 0);
    expectColor(w.px(1, 1), 255, 0, 0);
    expectColor(w.px(4, 4), 255, 0, 0);
    expectColor(w.px(0, 0), 0, 0, 0);
    expectColor(w.px(5, 5), 0, 0, 0);
}

TEST(RendererGuardTest, ScaleGuardValues)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setScale(1.5f, 0.5f));
    float x = 0.0f;
    float y = 0.0f;
    {
        Renderer::ScaleGuard g(r, 2.0f, 4.0f);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.getScale(x, y));
        EXPECT_EQ(x, 2.0f);
        EXPECT_EQ(y, 4.0f);
    }
    EXPECT_TRUE(r.getScale(x, y));
    EXPECT_EQ(x, 1.5f);
    EXPECT_EQ(y, 0.5f);
}

TEST(RendererGuardTest, ColorScaleGuardValues)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setColorScale(0.75f));
    float s = 0.0f;
    {
        Renderer::ColorScaleGuard g(r, 0.5f);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_TRUE(r.getColorScale(s));
        EXPECT_EQ(s, 0.5f);
    }
    EXPECT_TRUE(r.getColorScale(s));
    EXPECT_EQ(s, 0.75f);
}

TEST(RendererGuardTest, TargetGuardNoneToTextureToNone)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    EXPECT_FALSE(r.getTarget());
    {
        Renderer::TargetGuard g(r, w.tex1);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_EQ(r.getTarget().get(), w.tex1.get());
    }
    EXPECT_FALSE(r.getTarget());
}

TEST(RendererGuardTest, TargetGuardTextureToTextureToTexture)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setTarget(w.tex1));
    {
        Renderer::TargetGuard g(r, w.tex2);
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_EQ(r.getTarget().get(), w.tex2.get());
    }
    EXPECT_EQ(r.getTarget().get(), w.tex1.get());
}

TEST(RendererGuardTest, TargetGuardWithAnEmptyTextureDrawsToTheOutput)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setTarget(w.tex1));
    {
        Renderer::TargetGuard g(r, Texture());
        ASSERT_TRUE(g) << SDL_GetError();
        EXPECT_FALSE(r.getTarget());
    }
    EXPECT_EQ(r.getTarget().get(), w.tex1.get());
}

TEST(RendererGuardTest, TargetGuardKeepsThePreviousTargetAlive)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setTarget(w.tex1));
    SDL_Texture *raw = w.tex1.get();
    ASSERT_NE(raw, nullptr);
    {
        Renderer::TargetGuard g(r, w.tex2);
        ASSERT_TRUE(g) << SDL_GetError();
        w.tex1.reset();
        EXPECT_FALSE(w.tex1);
        EXPECT_TRUE(g);
        // The guard's share keeps the previous target alive
        EXPECT_EQ(SDL_GetRendererFromTexture(raw), r.get());
    }
    // The guard held the last reference. SDL destroys a texture that loses its last reference, and a destroyed target
    // is reset to the output, so the texture the guard restored is gone again
    EXPECT_FALSE(r.getTarget());
}

TEST(RendererGuardTest, TargetGuardRestoresThePreviousTargetThatStaysAlive)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setTarget(w.tex1));
    SDL_Texture *raw = w.tex1.get();
    Texture keeper = w.tex1;
    {
        Renderer::TargetGuard g(r, w.tex2);
        ASSERT_TRUE(g) << SDL_GetError();
        w.tex1.reset();
        EXPECT_TRUE(g);
    }
    EXPECT_EQ(r.getTarget().get(), raw);
    EXPECT_EQ(keeper.get(), raw);
}

TEST(RendererGuardTest, TargetGuardPixels)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    w.blank();
    {
        Renderer::TargetGuard g(r, w.tex1);
        ASSERT_TRUE(g) << SDL_GetError();
        ASSERT_TRUE(r.setDrawColor(0, 255, 0, 255));
        ASSERT_TRUE(r.clear());
        Surface inside = r.readPixels();
        ASSERT_TRUE(inside) << SDL_GetError();
        SDL_Color c{0, 0, 0, 0};
        ASSERT_TRUE(inside.readPixel(0, 0, c.r, c.g, c.b, c.a));
        expectColor(c, 0, 255, 0);
    }
    // The drawing inside went to the texture, not the output
    expectColor(w.px(0, 0), 0, 0, 0);
    w.fillAll(255, 0, 0);
    expectColor(w.px(0, 0), 255, 0, 0);
    expectColor(w.px(SIZE - 1, SIZE - 1), 255, 0, 0);
}

TEST(RendererGuardTest, BlendModeGuardInvalidMode)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    SDL_SetError("unchanged");
    Renderer::DrawBlendModeGuard g(r, SDL_BLENDMODE_INVALID);
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'blendMode' is invalid");
    SDL_BlendMode mode = SDL_BLENDMODE_INVALID;
    EXPECT_TRUE(r.getDrawBlendMode(mode));
    EXPECT_EQ(mode, SDL_BLENDMODE_NONE);
}

TEST(RendererGuardTest, TargetGuardTextureOfAnotherRenderer)
{
    World a;
    World b;
    ASSERT_TRUE(a.ready()) << SDL_GetError();
    ASSERT_TRUE(b.ready()) << SDL_GetError();
    SDL_SetError("unchanged");
    Renderer::TargetGuard g(a.renderer, b.tex1);
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "Texture was not created with this renderer");
    EXPECT_FALSE(a.renderer.getTarget());
    EXPECT_FALSE(b.renderer.getTarget());
}

TEST(RendererGuardTest, TargetGuardNonTargetTexture)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Texture staticTexture = w.renderer.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4, 4);
    ASSERT_TRUE(staticTexture) << SDL_GetError();
    SDL_SetError("unchanged");
    Renderer::TargetGuard g(w.renderer, staticTexture);
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "Texture not created with SDL_TEXTUREACCESS_TARGET");
    EXPECT_FALSE(w.renderer.getTarget());
}

TEST(RendererGuardTest, ViewportGuardFailingSetter)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setViewport(&RECT1));
    SDL_Rect const negative{0, 0, -1, -1};
    SDL_SetError("unchanged");
    Renderer::ViewportGuard g(r, &negative);
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "rect has a negative size");
    EXPECT_TRUE(r.isViewportSet());
    expectRect(viewportOf(r), RECT1);
}

TEST(RendererGuardSdlBehavior, TextureHasItsOwnViewportAndClipRect)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    SDL_Rect const outputViewport{0, 0, 6, 6};
    SDL_Rect const outputClip{1, 1, 3, 3};
    ASSERT_TRUE(r.setViewport(&outputViewport));
    ASSERT_TRUE(r.setClipRect(&outputClip));
    {
        Renderer::TargetGuard target(r, w.tex1);
        ASSERT_TRUE(target) << SDL_GetError();
        EXPECT_FALSE(r.isViewportSet());
        EXPECT_FALSE(r.isClipEnabled());
        float x = 0.0f;
        float y = 0.0f;
        EXPECT_TRUE(r.getScale(x, y));
        EXPECT_EQ(x, 1.0f);
        EXPECT_EQ(y, 1.0f);
        {
            SDL_Rect const textureViewport{0, 0, 2, 2};
            SDL_Rect const textureClip{0, 0, 1, 1};
            Renderer::ViewportGuard viewport(r, &textureViewport);
            Renderer::ClipRectGuard clip(r, &textureClip);
            ASSERT_TRUE(viewport) << SDL_GetError();
            ASSERT_TRUE(clip) << SDL_GetError();
            EXPECT_TRUE(r.isViewportSet());
            expectRect(viewportOf(r), textureViewport);
            EXPECT_TRUE(r.isClipEnabled());
            expectRect(clipRectOf(r), textureClip);
        }
        EXPECT_FALSE(r.isViewportSet());
        EXPECT_FALSE(r.isClipEnabled());
    }

    // The output's viewport and clip rect are intact
    EXPECT_TRUE(r.isViewportSet());
    expectRect(viewportOf(r), outputViewport);
    EXPECT_TRUE(r.isClipEnabled());
    expectRect(clipRectOf(r), outputClip);
    w.blank();
    w.fillAll(255, 0, 0);
    expectColor(w.px(1, 1), 255, 0, 0);
    expectColor(w.px(3, 3), 255, 0, 0);
    expectColor(w.px(0, 0), 0, 0, 0);
    expectColor(w.px(4, 4), 0, 0, 0);
    expectColor(w.px(6, 6), 0, 0, 0);
}

TEST(RendererGuardSdlBehavior, TextureHasItsOwnScale)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setScale(2.0f, 3.0f));
    float x = 0.0f;
    float y = 0.0f;
    {
        Renderer::TargetGuard target(r, w.tex1);
        ASSERT_TRUE(target) << SDL_GetError();
        EXPECT_TRUE(r.getScale(x, y));
        EXPECT_EQ(x, 1.0f);
        EXPECT_EQ(y, 1.0f);
        {
            Renderer::ScaleGuard scale(r, 4.0f, 5.0f);
            ASSERT_TRUE(scale) << SDL_GetError();
            EXPECT_TRUE(r.getScale(x, y));
            EXPECT_EQ(x, 4.0f);
            EXPECT_EQ(y, 5.0f);
        }
        EXPECT_TRUE(r.getScale(x, y));
        EXPECT_EQ(x, 1.0f);
        EXPECT_EQ(y, 1.0f);
    }
    EXPECT_TRUE(r.getScale(x, y));
    EXPECT_EQ(x, 2.0f);
    EXPECT_EQ(y, 3.0f);
}

TEST(RendererGuardSdlBehavior, DrawColorBlendModeAndColorScaleBelongToTheRenderer)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    Renderer &r = w.renderer;
    ASSERT_TRUE(r.setDrawColorFloat(0.25f, 0.5f, 0.75f, 1.0f));
    ASSERT_TRUE(r.setDrawBlendMode(SDL_BLENDMODE_ADD));
    ASSERT_TRUE(r.setColorScale(0.5f));
    Renderer::TargetGuard target(r, w.tex1);
    ASSERT_TRUE(target) << SDL_GetError();
    std::array<float, 4> const c = drawColorOf(r);
    EXPECT_EQ(c[0], 0.25f);
    EXPECT_EQ(c[1], 0.5f);
    EXPECT_EQ(c[2], 0.75f);
    SDL_BlendMode mode = SDL_BLENDMODE_INVALID;
    EXPECT_TRUE(r.getDrawBlendMode(mode));
    EXPECT_EQ(mode, SDL_BLENDMODE_ADD);
    float s = 0.0f;
    EXPECT_TRUE(r.getColorScale(s));
    EXPECT_EQ(s, 0.5f);
}

namespace
{

using Prepare = std::function<void()>;
using Kill = std::function<void(World &)>;

// A guard whose renderer dies ends without any SDL call, and reads false from the moment its renderer dies
template <class K>
void checkDies(Prepare const &prepare, bool useWindow, Kill const &kill)
{
    SCOPED_TRACE(K::NAME);
    prepare();
    World w(useWindow);
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    typename K::Guard g = K::make(w.renderer, w, 1);
    ASSERT_TRUE(g) << SDL_GetError();
    kill(w);
    EXPECT_FALSE(g);
    SDL_SetError("unchanged");
    g.reset();
    EXPECT_FALSE(g);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// The same, ending the guard by its destructor
template <class K>
void checkDiesAndDestructs(Prepare const &prepare)
{
    SCOPED_TRACE(K::NAME);
    prepare();
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    {
        typename K::Guard g = K::make(w.renderer, w, 1);
        ASSERT_TRUE(g) << SDL_GetError();
        w.renderer.reset();
        EXPECT_FALSE(g);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// A guard follows the renderer when the Renderer object is moved
template <class K>
void checkRendererMoved(Prepare const &prepare)
{
    SCOPED_TRACE(K::NAME);
    prepare();
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    State const s0 = K::state(w.renderer);
    typename K::Guard g = K::make(w.renderer, w, 1);
    ASSERT_TRUE(g) << SDL_GetError();
    State const s1 = K::state(w.renderer);
    EXPECT_NE(s1, s0);

    Renderer moved(std::move(w.renderer));
    ASSERT_TRUE(moved);
    EXPECT_TRUE(g);
    EXPECT_EQ(K::state(moved), s1);
    g.reset();
    EXPECT_FALSE(g);
    EXPECT_EQ(K::state(moved), s0);

    // The guard follows the renderer to its end
    g = K::make(moved, w, 1);
    ASSERT_TRUE(g) << SDL_GetError();
    moved.reset();
    EXPECT_FALSE(g);
    SDL_SetError("unchanged");
    g.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// Provides video (the dummy driver) for each test, and shuts SDL down after it
class RendererGuardLifetime : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        prepare_ = [this]() { restartVideo(); };
        restartVideo();
        if (!video_)
        {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override
    {
        video_.reset();
        SDL_Quit();
    }

    void restartVideo()
    {
        video_.reset();
        SDL_Quit();
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
    }

    Sdlx::Subsystem video_;
    Prepare prepare_;
};

} // namespace

TEST_F(RendererGuardLifetime, RendererResetWhileGuardLives)
{
    Kill kill = [](World &w) { w.renderer.reset(); };
    FOR_EACH_KIND(checkDies, prepare_, false, kill);
}

TEST_F(RendererGuardLifetime, RendererDestroyedBeforeGuardDestructs)
{
    FOR_EACH_KIND(checkDiesAndDestructs, prepare_);
}

TEST_F(RendererGuardLifetime, RendererMovedWhileGuardLives)
{
    FOR_EACH_KIND(checkRendererMoved, prepare_);
}

TEST_F(RendererGuardLifetime, TargetGuardWhoseRendererIsDestroyed)
{
    World w;
    ASSERT_TRUE(w.ready()) << SDL_GetError();
    ASSERT_TRUE(w.renderer.setTarget(w.tex1));
    {
        Renderer::TargetGuard g(w.renderer, w.tex2);
        ASSERT_TRUE(g) << SDL_GetError();
        w.renderer.reset();
        EXPECT_FALSE(g);
        EXPECT_FALSE(w.tex1);
        SDL_SetError("unchanged");
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST_F(RendererGuardLifetime, VideoQuits)
{
    Kill kill = [this](World &) { video_.reset(); };
    FOR_EACH_KIND(checkDies, prepare_, false, kill);
}

TEST_F(RendererGuardLifetime, WindowDestroyedFirst)
{
    Kill kill = [](World &w) { w.window->reset(); };
    FOR_EACH_KIND(checkDies, prepare_, true, kill);
}

TEST_F(RendererGuardLifetime, SdlQuitWithGuardAlive)
{
    Kill kill = [](World &) { SDL_Quit(); };
    FOR_EACH_KIND(checkDies, prepare_, true, kill);
}
