/*
 * This example creates a window and a renderer, and then draws some
 * primitives (rectangles, points, lines) to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::array<SDL_FPoint, 500> points;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Primitives", "1.0", "com.example.renderer-primitives");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/primitives", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* set up some random points */
    for (auto &point : state->points) {
        point.x = (SDL_randf() * 440.0f) + 100.0f;
        point.y = (SDL_randf() * 280.0f) + 100.0f;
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
    SDL_FRect rect;

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(33, 33, 33, SDL_ALPHA_OPAQUE); /* dark gray, full alpha */
    renderer.clear();                                    /* start with a blank canvas. */

    /* draw a filled rectangle in the middle of the canvas. */
    renderer.setDrawColor(0, 0, 255, SDL_ALPHA_OPAQUE); /* blue, full alpha */
    rect.x = rect.y = 100;
    rect.w = 440;
    rect.h = 280;
    renderer.fillRect(&rect);

    /* draw some points across the canvas. */
    renderer.setDrawColor(255, 0, 0, SDL_ALPHA_OPAQUE); /* red, full alpha */
    renderer.drawPoints(state.points.data(), static_cast<int>(state.points.size()));

    /* draw a unfilled rectangle in-set a little bit. */
    renderer.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE); /* green, full alpha */
    rect.x += 30;
    rect.y += 30;
    rect.w -= 60;
    rect.h -= 60;
    renderer.drawRect(&rect);

    /* draw two lines in an X across the whole canvas. */
    renderer.setDrawColor(255, 255, 0, SDL_ALPHA_OPAQUE); /* yellow, full alpha */
    renderer.drawLine(0, 0, 640, 480);
    renderer.drawLine(0, 480, 640, 0);

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the renderer, window and SDL itself. */
}
