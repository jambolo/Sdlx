/*
 * This example code looks for the current gamepad state once per frame, and draws a visual representation of it. See
 * 01-joystick-polling for the equivalent example code for the lower-level joystick API.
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

/* SDL can handle multiple gamepads, but for simplicity, this program only
   deals with the first gamepad it sees. */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Gamepad.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_GAMEPAD};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    Sdlx::Gamepad gamepad;
    Uint64 leftThumbLast = 0xFFFFFFFF;
    Uint64 rightThumbLast = 0xFFFFFFFF;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Input Gamepad Polling", "1.0", "com.example.input-gamepad-polling");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/input/gamepad-polling", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    if (!state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_STRETCH)) {
        return SDL_APP_FAILURE;
    }

    /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D engines refer to these
       as "sprites." We'll do a static texture (upload once, draw many times) with data from a bitmap file. */
    char const *basePath = SDL_GetBasePath();
    std::string pngPath = std::string(basePath ? basePath : "") + "gamepad_front.png";
    Sdlx::Surface surface = Sdlx::Surface::load(pngPath.c_str());
    if (surface) {
        state->texture = Sdlx::Texture(state->renderer, surface);
    }
    if (!state->texture) {
        SDL_Log("Couldn't load bitmap: %s", SDL_GetError());
        return SDL_APP_FAILURE;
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
    } else if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        /* this event is sent for each hotplugged gamepad, but also each already-connected gamepad during SDL_Init(). */
        if (!state.gamepad) { /* we don't have a stick yet and one was added, open it! */
            state.gamepad = Sdlx::Gamepad::open(event->gdevice.which);
            if (!state.gamepad) {
                SDL_Log("Failed to open gamepad ID %u: %s", static_cast<unsigned int>(event->gdevice.which),
                        SDL_GetError());
            }
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        if (state.gamepad && (state.gamepad.getID() == event->gdevice.which)) {
            state.gamepad.reset(); /* our controller was unplugged. */
        }
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    auto &gamepad = state.gamepad;
    std::string text = "Plug in a gamepad, please.";
    const Uint64 now = SDL_GetTicks();

    if (gamepad) { /* we have a stick opened? */
        text = gamepad.getName();
    }

    renderer.setDrawColor(0xFF, 0xFF, 0xFF, 0xFF); /* white */
    renderer.clear();

    /* note that you can get input as events, instead of polling, which is
       better since it won't miss button presses if the system is lagging,
       but often times checking the current state per-frame is good enough,
       and maybe better if you'd rather _drop_ inputs due to lag. */

    if (gamepad) { /* we have a stick opened? */
        /* where to draw the buttons */
        const std::array<SDL_FRect, 16> buttons = {{
            {497, 266, 38, 38},  /* SDL_GAMEPAD_BUTTON_SOUTH */
            {550, 217, 38, 38},  /* SDL_GAMEPAD_BUTTON_EAST */
            {445, 221, 38, 38},  /* SDL_GAMEPAD_BUTTON_WEST */
            {499, 173, 38, 38},  /* SDL_GAMEPAD_BUTTON_NORTH */
            {235, 228, 32, 29},  /* SDL_GAMEPAD_BUTTON_BACK */
            {287, 195, 69, 69},  /* SDL_GAMEPAD_BUTTON_GUIDE */
            {377, 228, 32, 29},  /* SDL_GAMEPAD_BUTTON_START */
            {91, 234, 63, 63},   /* SDL_GAMEPAD_BUTTON_LEFT_STICK */
            {381, 354, 63, 63},  /* SDL_GAMEPAD_BUTTON_RIGHT_STICK */
            {74, 73, 102, 29},   /* SDL_GAMEPAD_BUTTON_LEFT_SHOULDER */
            {468, 73, 102, 29},  /* SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER */
            {207, 316, 32, 32},  /* SDL_GAMEPAD_BUTTON_DPAD_UP */
            {207, 384, 32, 32},  /* SDL_GAMEPAD_BUTTON_DPAD_DOWN */
            {173, 351, 32, 32},  /* SDL_GAMEPAD_BUTTON_DPAD_LEFT */
            {242, 351, 32, 32},  /* SDL_GAMEPAD_BUTTON_DPAD_RIGHT */
            {310, 286, 23, 27},  /* SDL_GAMEPAD_BUTTON_MISC1 */
            /* there are other buttons: paddles on the back of the gamepad, touchpads, etc, but this is good enough
               for now. */
        }};

        renderer.drawTexture(state.texture, nullptr, nullptr); /* draw the gamepad picture to the whole window. */

        /* draw green boxes over buttons that are currently pressed. */
        renderer.setDrawColor(0x00, 0xFF, 0x00, 0xFF); /* green */
        for (size_t i = 0; i < buttons.size(); i++) {
            if (gamepad.getButton(static_cast<SDL_GamepadButton>(i))) {
                renderer.fillRect(&buttons[i]);
            }
        }

        /* draw axes in blue. */
        renderer.setDrawColor(0x00, 0x00, 0xFF, 0xFF); /* blue */

        /* left thumb axis. */
        Sint16 axisX = gamepad.getAxis(SDL_GAMEPAD_AXIS_LEFTX);
        Sint16 axisY = gamepad.getAxis(SDL_GAMEPAD_AXIS_LEFTY);
        if ((std::abs(axisX) > 1000) || (std::abs(axisY) > 1000)) { /* zero means centered, but it might be a little off zero... */
            state.leftThumbLast = now; /* keep drawing, we're still moving. */
        }
        if ((now - state.leftThumbLast) < 500) { /* draw if there was movement in the last half-second. */
            const SDL_FRect box = {107 + ((axisX / 32767.0f) * 30.0f), 252 + ((axisY / 32767.0f) * 30.0f), 30, 30};
            renderer.fillRect(&box);
        }

        /* right thumb axis. */
        axisX = gamepad.getAxis(SDL_GAMEPAD_AXIS_RIGHTX);
        axisY = gamepad.getAxis(SDL_GAMEPAD_AXIS_RIGHTY);
        if ((std::abs(axisX) > 1000) || (std::abs(axisY) > 1000)) { /* zero means centered, but it might be a little off zero... */
            state.rightThumbLast = now; /* keep drawing, we're still moving. */
        }
        if ((now - state.rightThumbLast) < 500) { /* draw if there was movement in the last half-second. */
            const SDL_FRect box = {397 + ((axisX / 32767.0f) * 30.0f), 370 + ((axisY / 32767.0f) * 30.0f), 30, 30};
            renderer.fillRect(&box);
        }

        /* left trigger. */
        axisY = gamepad.getAxis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
        if (axisY > 1000) { /* zero means unpressed, but it might be a little off zero... */
            const float height = ((axisY / 32767.0f) * 65.0f);
            const SDL_FRect box = {127, 1 + (65.0f - height), 37, height};
            renderer.fillRect(&box);
        }

        /* right trigger. */
        axisY = gamepad.getAxis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
        if (axisY > 1000) { /* zero means unpressed, but it might be a little off zero... */
            const float height = ((axisY / 32767.0f) * 65.0f);
            const SDL_FRect box = {481, 1 + (65.0f - height), 37, height};
            renderer.fillRect(&box);
        }
    }

    const float x = (static_cast<float>(WINDOW_WIDTH) - (text.size() * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2.0f;
    float y;
    if (gamepad) {
        y = static_cast<float>(WINDOW_HEIGHT - (SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE + 2));
    } else {
        y = (static_cast<float>(WINDOW_HEIGHT) - SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE) / 2.0f;
    }
    renderer.setDrawColor(0x00, 0x00, 0xFF, 0xFF); /* blue */
    renderer.drawDebugText(x, y, text.c_str());
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* closes the gamepad, then frees the texture, renderer and window. */
}
