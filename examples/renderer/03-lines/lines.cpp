/*
 * This example creates a window and a renderer, and then draws some lines to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Lines", "1.0", "com.example.renderer-lines");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/lines", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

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

    /* Lines (line segments, really) are drawn in terms of points: a set of
       X and Y coordinates, one set for each end of the line.
       (0, 0) is the top left of the window, and larger numbers go down
       and to the right. This isn't how geometry works, but this is pretty
       standard in 2D graphics. */
    static constexpr std::array<SDL_FPoint, 9> linePoints{{{100, 354},
                                                           {220, 230},
                                                           {140, 230},
                                                           {320, 100},
                                                           {500, 230},
                                                           {420, 230},
                                                           {540, 354},
                                                           {400, 354},
                                                           {100, 354}}};

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(100, 100, 100, SDL_ALPHA_OPAQUE); /* grey, full alpha */
    renderer.clear();                                       /* start with a blank canvas. */

    /* You can draw lines, one at a time, like these brown ones... */
    renderer.setDrawColor(127, 49, 32, SDL_ALPHA_OPAQUE);
    renderer.drawLine(240, 450, 400, 450);
    renderer.drawLine(240, 356, 400, 356);
    renderer.drawLine(240, 356, 240, 450);
    renderer.drawLine(400, 356, 400, 450);

    /* You can also draw a series of connected lines in a single batch... */
    renderer.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE);
    renderer.drawLines(linePoints.data(), static_cast<int>(linePoints.size()));

    /* here's a bunch of lines drawn out from a center point in a circle. */
    /* we randomize the color of each line, so it functions as animation. */
    for (int i = 0; i < 360; i++) {
        const float size = 30.0f;
        const float x = 320.0f;
        const float y = 95.0f - (size / 2.0f);
        const float r = static_cast<float>(i) * (SDL_PI_F / 180.0f);
        renderer.setDrawColor(static_cast<Uint8>(SDL_rand(256)), static_cast<Uint8>(SDL_rand(256)),
                              static_cast<Uint8>(SDL_rand(256)), SDL_ALPHA_OPAQUE);
        renderer.drawLine(x, y, x + std::cos(r) * size, y + std::sin(r) * size);
    }

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the renderer, window and SDL itself. */
}
