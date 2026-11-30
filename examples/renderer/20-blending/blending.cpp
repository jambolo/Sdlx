/*
 * Blending combines a source color 'src', with the pixels already on the screen 'dst', to produce transparency and
 * other visual effects.
 *
 * formula: dst := (a * dst) op (b * src)
 *
 * where:
 *     dst: existed pixel on the screen.
 *     src: new pixel.
 *     a:   dst factor.
 *     b:   src factor.
 *     op:  blend operation (usually addition).
 *
 * In graphics programming, color and alpha are usually blended separately:
 *     dstRGB := (a * srcRGB) op (b * dstRGB)
 *     dstA   := (c * srcA)   op (d * dstA)
 *
 * This example uses Texture::setBlendMode() to apply blending to textures, and uses SDL_ComposeCustomBlendMode() to
 * create a custom blend mode.
 *
 * You can also use Renderer::setDrawBlendMode() to apply blending to the entire renderer, but it only affects filled
 * rects and lines, not textures.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <memory>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* UI Constants */
constexpr int ROWS = 2;
constexpr int COLS = 3;
constexpr float GRID_SIZE = (WINDOW_WIDTH - 1) / 18.0f;
constexpr float PANEL_SIZE = GRID_SIZE * 4;
constexpr float ROW_OFFSET = (WINDOW_HEIGHT - ROWS * PANEL_SIZE) / 4;
constexpr float COL_OFFSET = GRID_SIZE * COLS;
constexpr float RECT_SIZE = 50.0f;
constexpr float RED_OFFSET = GRID_SIZE;
constexpr float GREEN_OFFSET = RECT_SIZE / 3 + GRID_SIZE;
constexpr float BLUE_OFFSET = RECT_SIZE * 2 / 3 + GRID_SIZE;

constexpr std::array<char const *, ROWS * COLS> BLEND_MODE_NAMES{"NONE", "BLEND", "ADD", "MOD", "MUL",
                                                                 "SCREEN \"CUSTOM\""};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture redRectTexture;
    Sdlx::Texture greenRectTexture;
    Sdlx::Texture blueRectTexture;
    std::array<SDL_FRect, ROWS * COLS> panels{};
    Uint8 alpha = 255;
    std::array<SDL_BlendMode, ROWS * COLS> blendModes{
        /* The default no blending: dstRGB := srcRGB
                                    dstA   := srcA   */
        SDL_BLENDMODE_NONE,

        /* Alpha blending: dstRGB := srcA * srcRGB + (1 - srcA) * dstRGB
                           dstA   := srcA          + (1 - srcA) * dstA   */
        SDL_BLENDMODE_BLEND,

        /* Additive blending: dstRGB := srcRGB + dstRGB
                              dstA   := srcA   + dstA   */
        SDL_BLENDMODE_ADD,

        /* Modulate blending: dstRGB := srcRGB * dstRGB
                              dstA   := dstA            */
        SDL_BLENDMODE_MOD,

        /* Multiply blending: dstRGB := srcRGB * dstRGB + (1 - srcA) * dstRGB
                              dstA   := dstA                                  */
        SDL_BLENDMODE_MUL,

        /* Our custom blending 'Screen Blending': dstRGB := 1 - (1 - dstRGB) * (1 - srcRGB)
                                                  dstA   := dstA                            */
        0};
};

SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Blending", "1.0", "com.example.blending");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/blending", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    for (int row = 0; row < ROWS; row++) {
        for (int col = 0; col < COLS; col++) {
            state->panels[col + row * COLS] = {col * PANEL_SIZE + col * COL_OFFSET,
                                               row * PANEL_SIZE + (row + 1) * ROW_OFFSET, PANEL_SIZE, PANEL_SIZE};
        }
    }

    /* Create 'screen blend' mode */
    state->blendModes[ROWS * COLS - 1] = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_ONE_MINUS_DST_COLOR, /* srcRGB factor    := (1 - dstRGB) */
        SDL_BLENDFACTOR_ONE,                 /* dstRGB factor    := 1            */
        SDL_BLENDOPERATION_ADD,              /* RGB    operation := +            */
        SDL_BLENDFACTOR_ZERO,                /* srcA   factor    := 0            */
        SDL_BLENDFACTOR_ONE,                 /* dstA   factor    := dstA         */
        SDL_BLENDOPERATION_ADD               /* A      operation := +            */
    );

    Sdlx::Surface surface(static_cast<int>(RECT_SIZE), static_cast<int>(RECT_SIZE), SDL_PIXELFORMAT_RGBA8888);
    if (!surface) {
        SDL_Log("Couldn't create surface: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    surface.fillRect(nullptr, 0xFF0000FF); /* Red */
    state->redRectTexture = Sdlx::Texture(state->renderer, surface);
    if (!state->redRectTexture) {
        SDL_Log("Couldn't create texture: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    surface.fillRect(nullptr, 0x00FF00FF); /* Green */
    state->greenRectTexture = Sdlx::Texture(state->renderer, surface);
    if (!state->greenRectTexture) {
        SDL_Log("Couldn't create texture: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    surface.fillRect(nullptr, 0x0000FFFF); /* Blue */
    state->blueRectTexture = Sdlx::Texture(state->renderer, surface);
    if (!state->blueRectTexture) {
        SDL_Log("Couldn't create texture: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &alpha = static_cast<AppState *>(appstate)->alpha;

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS;
    }

    if (event->type == SDL_EVENT_KEY_DOWN) {
        /* UP arrow increase alpha */
        if (event->key.key == SDLK_UP && alpha <= 255 - 8) {
            alpha += 8;
        }
        /* DOWN arrow decrease alpha */
        if (event->key.key == SDLK_DOWN && alpha >= 8) {
            alpha -= 8;
        }
    }

    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;

    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.clear();

    /* Render checkerboard panels */
    for (int i = 0; i < ROWS * COLS; i++) {
        /* Loop through the panel pixels */
        for (float y = state.panels[i].y; y < PANEL_SIZE + state.panels[i].y; y += GRID_SIZE) {
            for (float x = state.panels[i].x; x < PANEL_SIZE + state.panels[i].x; x += GRID_SIZE) {
                SDL_FRect grid{x, y, GRID_SIZE, GRID_SIZE};
                bool dark = static_cast<int>(x / GRID_SIZE + y / GRID_SIZE) % 2;
                if (dark) {
                    renderer.setDrawColor(70, 70, 70, 255); /* Darker color  */
                } else {
                    renderer.setDrawColor(110, 110, 110, 255); /* Lighter color */
                }
                renderer.fillRect(&grid);
            }
        }

        /* Label the blend mode */
        renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE);
        renderer.drawDebugText(state.panels[i].x, state.panels[i].y - 15, BLEND_MODE_NAMES[i]);
    }

    /* Render panels */
    renderer.drawRects(state.panels.data(), ROWS * COLS);

    /* Render UI text */
    renderer.drawDebugText((WINDOW_WIDTH - 176) / 2, WINDOW_HEIGHT - 30, "UP/DOWN: CHANGE ALPHA");
    renderer.drawDebugTextFormat((WINDOW_WIDTH - 80) / 2, WINDOW_HEIGHT - 20, "ALPHA: %d", state.alpha);

    /* Update textures alpha mod */
    state.redRectTexture.setAlphaMod(state.alpha);
    state.greenRectTexture.setAlphaMod(state.alpha);
    state.blueRectTexture.setAlphaMod(state.alpha);

    /* Render panels */
    for (int i = 0; i < ROWS * COLS; i++) {
        /* Update rects destination */
        SDL_FRect redDst{state.panels[i].x + RED_OFFSET, state.panels[i].y + RED_OFFSET, RECT_SIZE, RECT_SIZE};
        SDL_FRect greenDst{state.panels[i].x + GREEN_OFFSET, state.panels[i].y + GREEN_OFFSET, RECT_SIZE, RECT_SIZE};
        SDL_FRect blueDst{state.panels[i].x + BLUE_OFFSET, state.panels[i].y + BLUE_OFFSET, RECT_SIZE, RECT_SIZE};

        /* Apply the current blend mode */
        const bool supported = state.redRectTexture.setBlendMode(state.blendModes[i]); /* just make sure the renderer supports this blend mode */
        state.greenRectTexture.setBlendMode(state.blendModes[i]);
        state.blueRectTexture.setBlendMode(state.blendModes[i]);

        /* Render textures */
        renderer.drawTexture(state.redRectTexture, nullptr, &redDst);
        renderer.drawTexture(state.greenRectTexture, nullptr, &greenDst);
        renderer.drawTexture(state.blueRectTexture, nullptr, &blueDst);

        /* Not all renderers support all blend modes. The renderer will try to pick something close in this case, but
           it should be noted that the results might be unexpected, so we add "[UNSUPPORTED]" to this panel. */
        if (!supported) {
            const float textWidth = 104.0f;
            const SDL_FRect dst{state.panels[i].x + ((state.panels[i].w - textWidth) / 2.0f),
                                state.panels[i].y + (state.panels[i].h - 8), textWidth, 8};
            renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
            renderer.fillRect(&dst);
            renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE);
            renderer.drawDebugText(dst.x, dst.y, "[UNSUPPORTED]");
        }
    }

    renderer.present();
    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
