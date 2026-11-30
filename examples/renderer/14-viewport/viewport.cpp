/*
 * This example creates a window and a renderer, and then draws some textures to it every frame, adjusting the
 * viewport.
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

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    int textureWidth = 0;
    int textureHeight = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Viewport", "1.0", "com.example.renderer-viewport");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/viewport", WINDOW_WIDTH, WINDOW_HEIGHT,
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
    state->textureWidth = surface->w;
    state->textureHeight = surface->h;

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
    SDL_FRect dstRect{0, 0, static_cast<float>(state.textureWidth), static_cast<float>(state.textureHeight)};
    SDL_Rect viewport;

    /* Setting a viewport has the effect of limiting the area that rendering can happen, and making coordinate (0, 0)
       live somewhere else in the window. It does _not_ scale rendering to fit the viewport. */

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
    renderer.clear();                                 /* start with a blank canvas. */

    /* Draw once with the whole window as the viewport. */
    viewport = {0, 0, WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2};
    renderer.setViewport(nullptr); /* nullptr means "use the whole window" */
    renderer.drawTexture(state.texture, nullptr, &dstRect);

    /* bottom right quarter of the window. */
    viewport = {WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2, WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2};
    renderer.setViewport(&viewport);
    renderer.drawTexture(state.texture, nullptr, &dstRect);

    /* bottom 20% of the window. Note it clips the width! */
    viewport = {0, WINDOW_HEIGHT - (WINDOW_HEIGHT / 5), WINDOW_WIDTH / 5, WINDOW_HEIGHT / 5};
    renderer.setViewport(&viewport);
    renderer.drawTexture(state.texture, nullptr, &dstRect);

    /* what happens if you try to draw above the viewport? It should clip! */
    viewport = {100, 200, WINDOW_WIDTH, WINDOW_HEIGHT};
    renderer.setViewport(&viewport);
    dstRect.y = -50;
    renderer.drawTexture(state.texture, nullptr, &dstRect);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the textures, renderer, window and SDL. */
}
