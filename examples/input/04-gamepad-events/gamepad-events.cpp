/*
 * This example code looks for gamepad input in the event handler, and reports any changes as a flood of info.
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

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Gamepad.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <string>

constexpr Uint64 MOTION_EVENT_COOLDOWN = 40;

struct EventMessage
{
    std::string str;
    SDL_Color color;
    Uint64 startTicks;
};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_GAMEPAD};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::map<SDL_JoystickID, Sdlx::Gamepad> gamepads; /* the opened gamepads, which close with the app. */
    std::array<SDL_Color, 64> colors;
    std::deque<EventMessage> messages;
    Uint64 axisMotionCooldownTime = 0; /* these are spammy, only show every X milliseconds. */
};

static char const *batteryStateString(SDL_PowerState state)
{
    switch (state) {
    case SDL_POWERSTATE_ERROR:
        return "ERROR";
    case SDL_POWERSTATE_UNKNOWN:
        return "UNKNOWN";
    case SDL_POWERSTATE_ON_BATTERY:
        return "ON BATTERY";
    case SDL_POWERSTATE_NO_BATTERY:
        return "NO BATTERY";
    case SDL_POWERSTATE_CHARGING:
        return "CHARGING";
    case SDL_POWERSTATE_CHARGED:
        return "CHARGED";
    default:
        break;
    }

    return "UNKNOWN";
}

static void addMessage(AppState &state, SDL_JoystickID jid, char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(3);
static void addMessage(AppState &state, SDL_JoystickID jid, char const *fmt, ...)
{
    char str[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(str, sizeof(str), fmt, ap);
    va_end(ap);

    state.messages.push_back({str, state.colors[static_cast<size_t>(jid) % state.colors.size()], SDL_GetTicks()});
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Input Gamepad Events", "1.0", "com.example.input-gamepad-events");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/input/gamepad-events", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    state->colors[0] = {255, 255, 255, 255};
    for (size_t i = 1; i < state->colors.size(); i++) {
        state->colors[i].r = static_cast<Uint8>(SDL_rand(255));
        state->colors[i].g = static_cast<Uint8>(SDL_rand(255));
        state->colors[i].b = static_cast<Uint8>(SDL_rand(255));
        state->colors[i].a = 255;
    }

    addMessage(*state, 0, "Please plug in a gamepad.");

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
        /* this event is sent for each hotplugged stick, but also each already-connected gamepad during SDL_Init(). */
        const SDL_JoystickID which = event->gdevice.which;
        Sdlx::Gamepad gamepad = Sdlx::Gamepad::open(which);
        if (!gamepad) {
            addMessage(state, which, "Gamepad #%u add, but not opened: %s", static_cast<unsigned int>(which),
                       SDL_GetError());
        } else {
            std::string mapping = gamepad.getMapping();
            addMessage(state, which, "Gamepad #%u ('%s') added", static_cast<unsigned int>(which),
                       gamepad.getName().c_str());
            if (!mapping.empty()) {
                addMessage(state, which, "Gamepad #%u mapping: %s", static_cast<unsigned int>(which), mapping.c_str());
            }
            state.gamepads[which] = std::move(gamepad);
        }
    } else if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        const SDL_JoystickID which = event->gdevice.which;
        state.gamepads.erase(which); /* the gamepad was unplugged, so close it. */
        addMessage(state, which, "Gamepad #%u removed", static_cast<unsigned int>(which));
    } else if (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION) {
        const Uint64 now = SDL_GetTicks();
        if (now >= state.axisMotionCooldownTime) {
            const SDL_JoystickID which = event->gaxis.which;
            state.axisMotionCooldownTime = now + MOTION_EVENT_COOLDOWN;
            addMessage(state, which, "Gamepad #%u axis %s -> %d", static_cast<unsigned int>(which),
                       Sdlx::Gamepad::getStringForAxis(static_cast<SDL_GamepadAxis>(event->gaxis.axis)).c_str(),
                       static_cast<int>(event->gaxis.value));
        }
    } else if ((event->type == SDL_EVENT_GAMEPAD_BUTTON_UP) || (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)) {
        const SDL_JoystickID which = event->gbutton.which;
        addMessage(state, which, "Gamepad #%u button %s -> %s", static_cast<unsigned int>(which),
                   Sdlx::Gamepad::getStringForButton(static_cast<SDL_GamepadButton>(event->gbutton.button)).c_str(),
                   event->gbutton.down ? "PRESSED" : "RELEASED");
    } else if (event->type == SDL_EVENT_JOYSTICK_BATTERY_UPDATED) {
        const SDL_JoystickID which = event->jbattery.which;
        if (Sdlx::Gamepad::isGamepad(which)) { /* this is only reported for joysticks, so make sure this joystick is _actually_ a gamepad. */
            addMessage(state, which, "Gamepad #%u battery -> %s - %d%%", static_cast<unsigned int>(which),
                       batteryStateString(event->jbattery.state), event->jbattery.percent);
        }
    }

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    const Uint64 now = SDL_GetTicks();
    const float msgLifetime = 3500.0f; /* milliseconds a message lives for. */
    float prevY = 0.0f;
    int winw = 640, winh = 480;

    state.renderer.setDrawColor(0, 0, 0, 255);
    state.renderer.clear();
    state.window.getSize(winw, winh);

    auto &messages = state.messages;
    for (size_t i = 0; i < messages.size();) {
        EventMessage &msg = messages[i];
        const float lifePercent = static_cast<float>(now - msg.startTicks) / msgLifetime;
        if (lifePercent >= 1.0f) { /* msg is done. */
            messages.erase(messages.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        const float x = (static_cast<float>(winw) - (msg.str.size() * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2.0f;
        const float y = static_cast<float>(winh) * lifePercent;
        if ((prevY != 0.0f) && ((prevY - y) < static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE))) {
            msg.startTicks = now;
            break; // wait for the previous message to tick up a little.
        }

        state.renderer.setDrawColor(msg.color.r, msg.color.g, msg.color.b,
                                    static_cast<Uint8>(static_cast<float>(msg.color.a) * (1.0f - lifePercent)));
        state.renderer.drawDebugText(x, y, msg.str.c_str());

        prevY = y;
        i++;
    }

    state.renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* closes the gamepads, then the renderer and window. */
}
