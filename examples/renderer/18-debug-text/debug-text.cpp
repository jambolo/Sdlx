/*
 * This example creates a window and a renderer, and then draws some text using Renderer::drawDebugText() every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <memory>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Debug Texture", "1.0", "com.example.renderer-debug-text");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/debug-text", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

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
    auto &renderer = static_cast<AppState *>(appstate)->renderer;
    const int charsize = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
    renderer.clear();                                 /* start with a blank canvas. */

    renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */
    renderer.drawDebugText(272, 100, "Hello world!");
    renderer.drawDebugText(224, 150, "This is some debug text.");

    renderer.setDrawColor(51, 102, 255, SDL_ALPHA_OPAQUE); /* light blue, full alpha */
    renderer.drawDebugText(184, 200, "You can do it in different colors.");
    renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */

    renderer.setScale(4.0f, 4.0f);
    renderer.drawDebugText(14, 65, "It can be scaled.");
    renderer.setScale(1.0f, 1.0f);
    renderer.drawDebugText(64, 350, "This only does ASCII chars. So this laughing emoji won't draw: 🤣");

    renderer.drawDebugTextFormat(static_cast<float>(WINDOW_WIDTH - (charsize * 46)) / 2, 400,
                                 "(This program has been running for %" SDL_PRIu64 " seconds.)", SDL_GetTicks() / 1000);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
