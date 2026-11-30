/*
 * This example code looks for the current joystick state once per frame, and draws a visual representation of it.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

/* Joysticks are low-level interfaces: there's something with a bunch of
   buttons, axes and hats, in no understood order or position. This is
   a flexible interface, but you'll need to build some sort of configuration
   UI to let people tell you what button, etc, does what. On top of this
   interface, SDL offers the "gamepad" API, which works with lots of devices,
   and knows how to map arbitrary buttons and such to look like an
   Xbox/PlayStation/etc gamepad. This is easier, and better, for many games,
   but isn't necessarily a good fit for complex apps and hardware. A flight
   simulator, a realistic racing game, etc, might want the joystick interface
   instead of gamepads. */

/* SDL can handle multiple joysticks, but for simplicity, this program only
   deals with the first stick it sees. */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Joystick.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_JOYSTICK};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Joystick joystick;
    std::array<SDL_Color, 64> colors;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Input Joystick Polling", "1.0", "com.example.input-joystick-polling");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/input/joystick-polling", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    for (SDL_Color &color : state->colors) {
        color.r = static_cast<Uint8>(SDL_rand(255));
        color.g = static_cast<Uint8>(SDL_rand(255));
        color.b = static_cast<Uint8>(SDL_rand(255));
        color.a = 255;
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    } else if (event->type == SDL_EVENT_JOYSTICK_ADDED) {
        /* this event is sent for each hotplugged stick, but also each already-connected joystick during SDL_Init(). */
        if (!state.joystick) { /* we don't have a stick yet and one was added, open it! */
            state.joystick = Sdlx::Joystick::open(event->jdevice.which);
            if (!state.joystick) {
                SDL_Log("Failed to open joystick ID %u: %s", static_cast<unsigned int>(event->jdevice.which),
                        SDL_GetError());
            }
        }
    } else if (event->type == SDL_EVENT_JOYSTICK_REMOVED) {
        if (state.joystick && (state.joystick.getID() == event->jdevice.which)) {
            state.joystick.reset(); /* our joystick was unplugged. */
        }
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    auto &joystick = state.joystick;
    int winw = 640, winh = 480;
    std::string text = "Plug in a joystick, please.";
    float x, y;

    if (joystick) { /* we have a stick opened? */
        text = joystick.getName();
    }

    renderer.setDrawColor(0, 0, 0, 255);
    renderer.clear();
    state.window.getSize(winw, winh);

    /* note that you can get input as events, instead of polling, which is
       better since it won't miss button presses if the system is lagging,
       but often times checking the current state per-frame is good enough,
       and maybe better if you'd rather _drop_ inputs due to lag. */

    if (joystick) { /* we have a stick opened? */
        const float size = 30.0f;
        int total;

        /* draw axes as bars going across middle of screen. We don't know if it's an X or Y or whatever axis, so we
           can't do more than this. */
        total = joystick.getNumAxes();
        y = (winh - (total * size)) / 2;
        x = static_cast<float>(winw) / 2.0f;
        for (int i = 0; i < total; i++) {
            const SDL_Color &color = state.colors[i % state.colors.size()];
            const float val = static_cast<float>(joystick.getAxis(i)) / 32767.0f; /* make it -1.0f to 1.0f */
            const float dx = x + (val * x);
            const SDL_FRect dst = {dx, y, x - std::fabs(dx), size};
            renderer.setDrawColor(color.r, color.g, color.b, color.a);
            renderer.fillRect(&dst);
            y += size;
        }

        /* draw buttons as blocks across top of window. We only know the button numbers, but not where they are on the
           device. */
        total = joystick.getNumButtons();
        x = (winw - (total * size)) / 2;
        for (int i = 0; i < total; i++) {
            const SDL_Color &color = state.colors[i % state.colors.size()];
            const SDL_FRect dst = {x, 0.0f, size, size};
            if (joystick.getButton(i)) {
                renderer.setDrawColor(color.r, color.g, color.b, color.a);
            } else {
                renderer.setDrawColor(0, 0, 0, 255);
            }
            renderer.fillRect(&dst);
            renderer.setDrawColor(255, 255, 255, color.a);
            renderer.drawRect(&dst); /* outline it */
            x += size;
        }

        /* draw hats across the bottom of the screen. */
        total = joystick.getNumHats();
        x = ((winw - (total * (size * 2.0f))) / 2.0f) + (size / 2.0f);
        y = static_cast<float>(winh) - size;
        for (int i = 0; i < total; i++) {
            const SDL_Color &color = state.colors[i % state.colors.size()];
            const float thirdsize = size / 3.0f;
            const std::array<SDL_FRect, 2> cross = {
                {{x, y + thirdsize, size, thirdsize}, {x + thirdsize, y, thirdsize, size}}};
            const Uint8 hat = joystick.getHat(i);

            renderer.setDrawColor(90, 90, 90, 255);
            renderer.fillRects(cross.data(), static_cast<int>(cross.size()));

            renderer.setDrawColor(color.r, color.g, color.b, color.a);

            if (hat & SDL_HAT_UP) {
                const SDL_FRect dst = {x + thirdsize, y, thirdsize, thirdsize};
                renderer.fillRect(&dst);
            }

            if (hat & SDL_HAT_RIGHT) {
                const SDL_FRect dst = {x + (thirdsize * 2), y + thirdsize, thirdsize, thirdsize};
                renderer.fillRect(&dst);
            }

            if (hat & SDL_HAT_DOWN) {
                const SDL_FRect dst = {x + thirdsize, y + (thirdsize * 2), thirdsize, thirdsize};
                renderer.fillRect(&dst);
            }

            if (hat & SDL_HAT_LEFT) {
                const SDL_FRect dst = {x, y + thirdsize, thirdsize, thirdsize};
                renderer.fillRect(&dst);
            }

            x += size * 2;
        }
    }

    x = (static_cast<float>(winw) - (text.size() * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2.0f;
    y = (static_cast<float>(winh) - SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE) / 2.0f;
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawDebugText(x, y, text.c_str());
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* closes the joystick, then the renderer and window. */
}
