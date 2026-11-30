/*
 * This example creates a window and a renderer, and then draws some points to it every frame.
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

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

constexpr int NUM_POINTS = 500;
constexpr float MIN_PIXELS_PER_SECOND = 30.0f; /* move at least this much a second */
constexpr float MAX_PIXELS_PER_SECOND = 60.0f; /* move this much at most a second */

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    /* (track everything as parallel arrays, because we want to pass the point array to the renderer in one go.) */
    std::array<SDL_FPoint, NUM_POINTS> points;
    std::array<float, NUM_POINTS> pointSpeeds;
    Uint64 lastTime = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Points", "1.0", "com.example.renderer-points");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/points", WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* set up the data for a bunch of points. */
    for (int i = 0; i < NUM_POINTS; ++i) {
        state->points[i].x = SDL_randf() * static_cast<float>(WINDOW_WIDTH);
        state->points[i].y = SDL_randf() * static_cast<float>(WINDOW_HEIGHT);
        state->pointSpeeds[i] = MIN_PIXELS_PER_SECOND + (SDL_randf() * (MAX_PIXELS_PER_SECOND - MIN_PIXELS_PER_SECOND));
    }

    state->lastTime = SDL_GetTicks();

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
    const float elapsed = static_cast<float>(now - state.lastTime) / 1000.0f; /* seconds since last iteration */

    /* let's move all our points a little for a new frame. */
    for (int i = 0; i < NUM_POINTS; ++i) {
        auto &point = state.points[i];
        const float distance = elapsed * state.pointSpeeds[i];
        point.x += distance;
        point.y += distance;
        if ((point.x >= WINDOW_WIDTH) || (point.y >= WINDOW_HEIGHT)) {
            /* off the screen; restart it elsewhere! */
            if (SDL_rand(2)) {
                point.x = SDL_randf() * static_cast<float>(WINDOW_WIDTH);
                point.y = 0.0f;
            } else {
                point.x = 0.0f;
                point.y = SDL_randf() * static_cast<float>(WINDOW_HEIGHT);
            }
            state.pointSpeeds[i] =
                MIN_PIXELS_PER_SECOND + (SDL_randf() * (MAX_PIXELS_PER_SECOND - MIN_PIXELS_PER_SECOND));
        }
    }

    state.lastTime = now;

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
    renderer.clear();                                 /* start with a blank canvas. */
    renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */
    renderer.drawPoints(state.points.data(), NUM_POINTS);   /* draw all the points! */

    /* You can also draw single points with drawPoint(), but it's
       cheaper (sometimes significantly so) to do them all at once. */

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the renderer, window and SDL itself. */
}
