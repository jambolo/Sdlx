/*
 * This example rumbles gamepads on button presses.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Gamepad.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <memory>

struct GamepadInfo
{
    SDL_JoystickID gamepadId = 0;
    char const *action = nullptr;
    Sdlx::Gamepad gamepad;
};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_GAMEPAD};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::array<GamepadInfo, 16> gamepadsInfo; /* if you have more than this, we'll ignore it. */
};

static GamepadInfo *findGamepadInfo(AppState &state, SDL_JoystickID which)
{
    for (GamepadInfo &info : state.gamepadsInfo) {
        if (info.gamepadId == which) {
            return &info;
        }
    }
    return nullptr; /* not found */
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Input Gamepad Rumble", "1.0", "com.example.input-gamepad-rumble");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/input/gamepad-rumble", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);
    GamepadInfo *info;

    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    } else if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        /* this event is sent for each hotplugged stick, but also each already-connected gamepad during SDL_Init(). */
        info = findGamepadInfo(state, 0); /* find an empty space */
        if (info) {
            info->gamepad = Sdlx::Gamepad::open(event->gdevice.which);
            if (info->gamepad) {
                info->gamepadId = event->gdevice.which;
                info->action = "idle";
            }
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        info = findGamepadInfo(state, event->gdevice.which);
        if (info) {
            info->gamepad.reset(); /* closes the gamepad. */
            info->gamepadId = 0;
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        info = findGamepadInfo(state, event->gbutton.which);
        if (info) {
            switch (event->gbutton.button) {
            case SDL_GAMEPAD_BUTTON_SOUTH:
                info->gamepad.rumble(0xFFFF, 0x0000, 5000);
                info->action = "rumble high frequency";
                break;

            case SDL_GAMEPAD_BUTTON_EAST:
                info->gamepad.rumble(0x0000, 0xFFFF, 5000);
                info->action = "rumble low frequency";
                break;

            default:
                break;
            }
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
        info = findGamepadInfo(state, event->gbutton.which);
        if (info) {
            info->gamepad.rumble(0x0000, 0x0000, 0);
            info->action = "idle";
        }
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

static void drawCenteredText(Sdlx::Renderer &renderer, const int rw, int &y, const char *str)
{
    const int x = (rw - (static_cast<int>(std::strlen(str)) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2;
    if (*str) {
        renderer.drawDebugText(static_cast<float>(x), static_cast<float>(y), str);
    }
    y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 2;
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    int rw = 0, rh = 0;

    renderer.getCurrentOutputSize(rw, rh);

    renderer.setDrawColor(0, 0, 0, 255); /* clear to black */
    renderer.clear();

    int y = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 8;
    renderer.setDrawColor(255, 255, 0, 255); /* yellow text */
    drawCenteredText(renderer, rw, y, "Connect gamepads and press buttons to rumble.");
    y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 3;

    /* report all the visible joysticks and what they are doing at the moment. */
    renderer.setDrawColor(255, 255, 255, 255); /* white text */
    for (GamepadInfo const &info : state.gamepadsInfo) {
        if (info.gamepadId == 0) {
            drawCenteredText(renderer, rw, y, ""); /* just leave a blank line. */
        } else {
            char str[128];
            std::snprintf(str, sizeof(str), "%s: %s", Sdlx::Gamepad::getNameForID(info.gamepadId).c_str(),
                          info.action);
            drawCenteredText(renderer, rw, y, str);
        }
    }

    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* closes the gamepads, then the renderer and window. */
}
