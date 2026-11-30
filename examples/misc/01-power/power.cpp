/*
 * This example code reports power status (plugged in, battery level, etc).
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <cstring>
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
    Sdlx::Session::setAppMetadata("Example Misc Power", "1.0", "com.example.misc-power");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/misc/power", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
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
    constexpr float CHAR_SIZE = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    const SDL_FRect frame = {100, 200, 440, 80}; /* the percentage bar dimensions. */

    /* Query for battery info */
    int seconds = 0, percent = 0;
    const SDL_PowerState powerState = SDL_GetPowerInfo(&seconds, &percent);

    /* We set up different drawing details for each power state, then run it all through the same drawing code. */
    Uint8 clearr = 0, clearg = 0, clearb = 0;    /* clear window to this color. */
    Uint8 textr = 255, textg = 255, textb = 255; /* draw messages in this color. */
    Uint8 framer = 255, frameg = 255, frameb = 255; /* draw a percentage bar frame in this color. */
    Uint8 barr = 0, barg = 0, barb = 0;          /* draw a percentage bar in this color. */
    char const *msg = nullptr;
    char const *msg2 = nullptr;

    switch (powerState) {
        case SDL_POWERSTATE_ERROR:
            msg2 = "ERROR GETTING POWER STATE";
            msg = SDL_GetError();
            clearr = 255; /* red background */
            break;

        default: /* in case this does something unexpected later, treat it as unknown. */
        case SDL_POWERSTATE_UNKNOWN:
            msg = "Power state is unknown.";
            clearr = clearb = clearg = 50; /* grey background */
            break;

        case SDL_POWERSTATE_ON_BATTERY:
            msg = "Running on battery.";
            barr = 255; /* draw in red */
            break;

        case SDL_POWERSTATE_NO_BATTERY:
            msg = "Plugged in, no battery available.";
            clearg = 50; /* green background */
            break;

        case SDL_POWERSTATE_CHARGING:
            msg = "Charging.";
            barb = barg = 255; /* draw in cyan */
            break;

        case SDL_POWERSTATE_CHARGED:
            msg = "Charged.";
            barg = 255; /* draw in green */
            break;
    }

    renderer.setDrawColor(clearr, clearg, clearb, 255);
    renderer.clear();

    if (percent >= 0) {
        SDL_FRect pctrect = frame;
        pctrect.w *= static_cast<float>(percent) / 100.0f;

        char remainstr[64];
        if (seconds < 0) {
            std::snprintf(remainstr, sizeof(remainstr), "unknown time");
        } else {
            const int hours = seconds / (60 * 60);
            seconds -= hours * (60 * 60);
            const int minutes = seconds / 60;
            seconds -= minutes * 60;
            std::snprintf(remainstr, sizeof(remainstr), "%02d:%02d:%02d", hours, minutes, seconds);
        }

        char msgbuf[128];
        std::snprintf(msgbuf, sizeof(msgbuf), "Battery: %3d percent, %s remaining", percent, remainstr);
        const float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msgbuf)))) / 2.0f);
        const float y = frame.y + frame.h + CHAR_SIZE;

        renderer.setDrawColor(barr, barg, barb, 255); /* draw percent bar. */
        renderer.fillRect(&pctrect);
        renderer.setDrawColor(framer, frameg, frameb, 255); /* draw frame on top of bar. */
        renderer.drawRect(&frame);
        renderer.setDrawColor(textr, textg, textb, 255);
        renderer.drawDebugText(x, y, msgbuf); /* draw text about battery level */
    }

    if (msg) {
        const float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
        const float y = frame.y - (CHAR_SIZE * 2);
        renderer.setDrawColor(textr, textg, textb, 255);
        renderer.drawDebugText(x, y, msg);
    }

    if (msg2) {
        const float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg2)))) / 2.0f);
        const float y = frame.y - (CHAR_SIZE * 4);
        renderer.setDrawColor(textr, textg, textb, 255);
        renderer.drawDebugText(x, y, msg2);
    }

    /* put the new rendering on the screen. */
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
