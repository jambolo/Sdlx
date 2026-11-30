/*
 * This example code reads pen/stylus input and draws lines. Darker lines for harder pressure.
 *
 * SDL can track multiple pens, but for simplicity here, this assumes any pen input we see was from one device.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture renderTarget;
    float pressure = 0.0f;
    float previousTouchX = -1.0f;
    float previousTouchY = -1.0f;
    float tiltX = 0.0f;
    float tiltY = 0.0f;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Pen Drawing Lines", "1.0", "com.example.pen-drawing-lines");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/pen/drawing-lines", 640, 480, 0, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* we make a render target so we can draw lines to it and not have to record and redraw every pen stroke each
       frame. Instead rendering a frame for us is a single texture draw. */

    /* make sure the render target matches output size (for hidpi displays, etc) so drawing matches the pen's position
       on a tablet display. */
    int w, h;
    state->renderer.getOutputSize(w, h);
    state->renderTarget = Sdlx::Texture(state->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!state->renderTarget) {
        SDL_Log("Couldn't create render target: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* just blank the render target to gray to start. */
    state->renderer.setTarget(state->renderTarget);
    state->renderer.setDrawColor(100, 100, 100, SDL_ALPHA_OPAQUE);
    state->renderer.clear();
    state->renderer.setTarget(Sdlx::Texture());
    state->renderer.setDrawBlendMode(SDL_BLENDMODE_BLEND);

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }

    /* There are several events that track the specific stages of pen activity, but we're only going to look for
       motion and pressure, for simplicity. */
    if (event->type == SDL_EVENT_PEN_MOTION) {
        /* you can check for when the pen is touching, but if pressure > 0.0f, it's definitely touching! */
        if (state.pressure > 0.0f) {
            if (state.previousTouchX >= 0.0f) { /* only draw if we're moving while touching */
                /* draw with the alpha set to the pressure, so you effectively get a fainter line for lighter
                   presses. */
                state.renderer.setTarget(state.renderTarget);
                state.renderer.setDrawColorFloat(0, 0, 0, state.pressure);
                state.renderer.drawLine(state.previousTouchX, state.previousTouchY, event->pmotion.x,
                                        event->pmotion.y);
            }
            state.previousTouchX = event->pmotion.x;
            state.previousTouchY = event->pmotion.y;
        } else {
            state.previousTouchX = state.previousTouchY = -1.0f;
        }
    } else if (event->type == SDL_EVENT_PEN_AXIS) {
        if (event->paxis.axis == SDL_PEN_AXIS_PRESSURE) {
            state.pressure = event->paxis.value; /* remember new pressure for later draws. */
        } else if (event->paxis.axis == SDL_PEN_AXIS_XTILT) {
            state.tiltX = event->paxis.value;
        } else if (event->paxis.axis == SDL_PEN_AXIS_YTILT) {
            state.tiltY = event->paxis.value;
        }
    }

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    char debugText[1024];

    /* make sure we're drawing to the window and not the render target */
    renderer.setTarget(Sdlx::Texture());
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.clear(); /* just in case. */
    renderer.drawTexture(state.renderTarget, nullptr, nullptr);
    std::snprintf(debugText, sizeof(debugText), "Tilt: %f %f", static_cast<double>(state.tiltX),
                  static_cast<double>(state.tiltY));
    renderer.drawDebugText(0, 8, debugText);
    renderer.present();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
