/*
 * This example creates a window and a renderer, and then draws a scene to it every frame, while sliding around a
 * clipping rectangle.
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

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;
constexpr int CLIPRECT_SIZE = 250;
constexpr int CLIPRECT_SPEED = 200; /* pixels per second */

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    SDL_FPoint cliprectPosition{0.0f, 0.0f};
    SDL_FPoint cliprectDirection{1.0f, 1.0f};
    Uint64 lastTime = 0;
};

/* A lot of this program is examples/renderer/02-primitives, so we have a good visual that we can slide a clip rect
   around. The actual new magic in here is the Renderer::setClipRect() function. */

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Clipping Rectangle", "1.0", "com.example.renderer-cliprect");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/cliprect", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    state->lastTime = SDL_GetTicks();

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
    auto &position = state.cliprectPosition;
    auto &direction = state.cliprectDirection;

    const SDL_Rect cliprect{static_cast<int>(SDL_roundf(position.x)), static_cast<int>(SDL_roundf(position.y)),
                            CLIPRECT_SIZE, CLIPRECT_SIZE};
    const Uint64 now = SDL_GetTicks();
    const float elapsed = static_cast<float>(now - state.lastTime) / 1000.0f; /* seconds since last iteration */
    const float distance = elapsed * CLIPRECT_SPEED;

    /* Set a new clipping rectangle position */
    position.x += distance * direction.x;
    if (position.x < -CLIPRECT_SIZE) {
        position.x = -CLIPRECT_SIZE;
        direction.x = 1.0f;
    } else if (position.x >= WINDOW_WIDTH) {
        position.x = WINDOW_WIDTH - 1;
        direction.x = -1.0f;
    }

    position.y += distance * direction.y;
    if (position.y < -CLIPRECT_SIZE) {
        position.y = -CLIPRECT_SIZE;
        direction.y = 1.0f;
    } else if (position.y >= WINDOW_HEIGHT) {
        position.y = WINDOW_HEIGHT - 1;
        direction.y = -1.0f;
    }
    renderer.setClipRect(&cliprect);

    state.lastTime = now;

    /* okay, now draw! */

    /* Note that Renderer::clear is _not_ affected by the clipping rectangle! */
    renderer.setDrawColor(33, 33, 33, SDL_ALPHA_OPAQUE); /* grey, full alpha */
    renderer.clear();                                    /* start with a blank canvas. */

    /* stretch the texture across the entire window. Only the piece in the clipping rectangle will actually render,
       though! */
    renderer.drawTexture(state.texture, nullptr, nullptr);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the textures, renderer, window and SDL. */
}
