/*
 * This example creates a window and a renderer, and then draws a streaming
 * texture to it every frame.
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

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

constexpr int TEXTURE_SIZE = 150;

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
    Sdlx::Session::setAppMetadata("Example Renderer Streaming Textures", "1.0", "com.example.renderer-streaming-textures");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/streaming-textures", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    state->texture = Sdlx::Texture(state->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING,
                                   TEXTURE_SIZE, TEXTURE_SIZE);
    if (!state->texture) {
        SDL_Log("Couldn't create streaming texture: %s", SDL_GetError());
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
    const Uint64 now = SDL_GetTicks();

    /* we'll have some color move around over a few seconds. */
    const float direction = ((now % 2000) >= 1000) ? 1.0f : -1.0f;
    const float scale = (static_cast<float>(static_cast<int>(now % 1000) - 500) / 500.0f) * direction;

    /* To update a streaming texture, you need to lock it first. This gets you access to the pixels.
       Note that this is considered a _write-only_ operation: the buffer you get from locking
       might not actually have the existing contents of the texture, and you have to write to every
       locked pixel! */

    /* You can use lock() to get an array of raw pixels, but we're going to use
       lockToSurface() here, because it wraps that array in a temporary Surface,
       letting us use the surface drawing functions instead of lighting up individual pixels. */
    {
        auto lock = state.texture.lockToSurface();
        if (lock) {
            Sdlx::Surface surface = lock.surface();
            surface.fillRect(nullptr, surface.mapRGB(0, 0, 0)); /* make the whole surface black */
            SDL_Rect r;
            r.w = TEXTURE_SIZE;
            r.h = TEXTURE_SIZE / 10;
            r.x = 0;
            r.y = static_cast<int>(static_cast<float>(TEXTURE_SIZE - r.h) * ((scale + 1.0f) / 2.0f));
            surface.fillRect(&r, surface.mapRGB(0, 255, 0)); /* make a strip of the surface green */
        } /* the lock ends here: that uploads the changes (and frees the temporary surface)! */
    }

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(66, 66, 66, SDL_ALPHA_OPAQUE); /* grey, full alpha */
    renderer.clear();                                    /* start with a blank canvas. */

    /* Just draw the static texture a few times. You can think of it like a
       stamp, there isn't a limit to the number of times you can draw with it. */

    /* Center this one. It'll draw the latest version of the texture we drew while it was locked. */
    SDL_FRect dstRect;
    dstRect.x = static_cast<float>(WINDOW_WIDTH - TEXTURE_SIZE) / 2.0f;
    dstRect.y = static_cast<float>(WINDOW_HEIGHT - TEXTURE_SIZE) / 2.0f;
    dstRect.w = dstRect.h = static_cast<float>(TEXTURE_SIZE);
    renderer.drawTexture(state.texture, nullptr, &dstRect);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the renderer, window and SDL itself. */
}
