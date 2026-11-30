/*
 * This example creates a window and a renderer, and then draws a cube using affine-transformed textures every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <memory>
#include <string>

#include <algorithm>
#include <array>
#include <cmath>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Affine Textures", "1.0", "com.example.renderer-affine-textures");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/affine-textures", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D engines refer to these
       as "sprites." We'll do a static texture (upload once, draw many times) with data from a bitmap file. */
    char const *basePath = SDL_GetBasePath();
    std::string pngPath = std::string(basePath ? basePath : "") + "sample.png";
    Sdlx::Surface surface = Sdlx::Surface::load(pngPath.c_str());
    if (!surface) {
        SDL_Log("Couldn't load bitmap: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    state->texture = Sdlx::Texture(state->renderer, surface);
    if (!state->texture) {
        SDL_Log("Couldn't create static texture: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *, SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;

    const float x0 = 0.5f * WINDOW_WIDTH;
    const float y0 = 0.5f * WINDOW_HEIGHT;
    const float px = static_cast<float>(std::min(WINDOW_WIDTH, WINDOW_HEIGHT)) / std::sqrt(3.0f);

    const Uint64 now = SDL_GetTicks();
    const float rad = (static_cast<float>(static_cast<int>(now % 2000)) / 2000.0f) * SDL_PI_F * 2;
    const float cos = std::cos(rad);
    const float sin = std::sin(rad);

    const std::array<float, 3> k{3.0f / std::sqrt(50.0f), 4.0f / std::sqrt(50.0f), 5.0f / std::sqrt(50.0f)};
    const std::array<float, 9> mat{
        cos + (1.0f - cos) * k[0] * k[0],        -sin * k[2] + (1.0f - cos) * k[0] * k[1], sin * k[1] + (1.0f - cos) * k[0] * k[2],
        sin * k[2] + (1.0f - cos) * k[0] * k[1], cos + (1.0f - cos) * k[1] * k[1],         -sin * k[0] + (1.0f - cos) * k[1] * k[2],
        -sin * k[1] + (1.0f - cos) * k[0] * k[2], sin * k[0] + (1.0f - cos) * k[1] * k[2], cos + (1.0f - cos) * k[2] * k[2],
    };

    std::array<float, 16> corners;
    for (int i = 0; i < 8; i++) {
        const float x = (i & 1) ? -0.5f : 0.5f;
        const float y = (i & 2) ? -0.5f : 0.5f;
        const float z = (i & 4) ? -0.5f : 0.5f;
        corners[0 + 2 * i] = mat[0] * x + mat[1] * y + mat[2] * z;
        corners[1 + 2 * i] = mat[3] * x + mat[4] * y + mat[5] * z;
    }

    renderer.setDrawColor(0x42, 0x87, 0xf5, SDL_ALPHA_OPAQUE); // light blue background.
    renderer.clear();

    for (int i = 1; i < 7; i++) {
        const int dir = 3 & ((i & 4) ? ~i : i);
        const int odd = (i & 1) ^ ((i & 2) >> 1) ^ ((i & 4) >> 2);
        if (0 < (odd ? 1.0f : -1.0f) * mat[5 + dir]) {
            continue;
        }

        int originIndex = (1 << ((dir - 1) % 3));
        int rightIndex = (1 << ((dir + odd) % 3)) | originIndex;
        int downIndex = (1 << ((dir + (odd ^ 1)) % 3)) | originIndex;
        if (!odd) {
            originIndex ^= 7;
            rightIndex ^= 7;
            downIndex ^= 7;
        }

        const SDL_FPoint origin{x0 + px * corners[0 + 2 * originIndex], y0 + px * corners[1 + 2 * originIndex]};
        const SDL_FPoint right{x0 + px * corners[0 + 2 * rightIndex], y0 + px * corners[1 + 2 * rightIndex]};
        const SDL_FPoint down{x0 + px * corners[0 + 2 * downIndex], y0 + px * corners[1 + 2 * downIndex]};
        renderer.drawTextureAffine(state.texture, nullptr, &origin, &right, &down);
    }

    renderer.present();
    return SDL_APP_CONTINUE;
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the textures, renderer, window and SDL. */
}
