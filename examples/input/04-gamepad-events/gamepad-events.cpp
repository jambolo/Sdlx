/*
 * This example code looks for gamepad input in the event handler, and reports any changes as a flood of info.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

/* Joysticks are low-level interfaces: there's something with a bunch of buttons, axes and hats, in no understood order
   or position. This is a flexible interface, but you'll need to build some sort of configuration UI to let people tell
   you what button, etc, does what. On top of this interface, the Gamepad class works with lots of devices, and knows
   how to map arbitrary buttons and such to look like an Xbox/PlayStation/etc gamepad. This is easier, and better, for
   many games, but isn't necessarily a good fit for complex apps and hardware. A flight simulator, a realistic racing
   game, etc, might want the joystick interface instead of gamepads. */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Gamepad.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <string>
#include <vector>

constexpr std::chrono::milliseconds MOTION_EVENT_COOLDOWN{40};

struct EventMessage {
    std::string str;
    SDL_Color color;
    std::chrono::steady_clock::time_point startTime;
};

static char const *batteryStateString(SDL_PowerState state) {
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

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse, so the gamepads close first,
   then the renderer and window. */
class GamepadEventsApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Input Gamepad Events", "1.0", "com.example.input-gamepad-events");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::GAMEPAD);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/input/gamepad-events", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        colors_[0] = {255, 255, 255, 255};
        for (size_t i = 1; i < colors_.size(); i++) {
            colors_[i].r = static_cast<std::uint8_t>(SDL_rand(255));
            colors_[i].g = static_cast<std::uint8_t>(SDL_rand(255));
            colors_[i].b = static_cast<std::uint8_t>(SDL_rand(255));
            colors_[i].a = 255;
        }

        addMessage(0, "Please plug in a gamepad.");

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_ADDED) {
            /* this event is sent for each hotplugged stick, but also each already-connected gamepad when the gamepad
               subsystem starts. */
            const SDL_JoystickID which = event->gdevice.which;
            Sdlx::Gamepad gamepad = Sdlx::Gamepad::open(which);
            if (!gamepad) {
                addMessage(which, "Gamepad #%u add, but not opened: %s", static_cast<unsigned int>(which),
                           SDL_GetError());
            } else {
                std::string mapping = gamepad.getMapping();
                addMessage(which, "Gamepad #%u ('%s') added", static_cast<unsigned int>(which),
                           gamepad.getName().c_str());
                if (!mapping.empty()) {
                    addMessage(which, "Gamepad #%u mapping: %s", static_cast<unsigned int>(which), mapping.c_str());
                }
                gamepads_[which] = std::move(gamepad);
            }
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_REMOVED) {
            const SDL_JoystickID which = event->gdevice.which;
            gamepads_.erase(which); /* the gamepad was unplugged, so close it. */
            addMessage(which, "Gamepad #%u removed", static_cast<unsigned int>(which));
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_AXIS_MOTION) {
            const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
            if (now >= axisMotionCooldownTime_) {
                const SDL_JoystickID which = event->gaxis.which;
                axisMotionCooldownTime_ = now + MOTION_EVENT_COOLDOWN;
                addMessage(which, "Gamepad #%u axis %s -> %d", static_cast<unsigned int>(which),
                           Sdlx::Gamepad::getStringForAxis(static_cast<Sdlx::Gamepad::Axis>(event->gaxis.axis)).c_str(),
                           static_cast<int>(event->gaxis.value));
            }
        } else if ((event.type() == Sdlx::Event::Type::GAMEPAD_BUTTON_UP) ||
                   (event.type() == Sdlx::Event::Type::GAMEPAD_BUTTON_DOWN)) {
            const SDL_JoystickID which = event->gbutton.which;
            addMessage(
                which, "Gamepad #%u button %s -> %s", static_cast<unsigned int>(which),
                Sdlx::Gamepad::getStringForButton(static_cast<Sdlx::Gamepad::Button>(event->gbutton.button)).c_str(),
                event->gbutton.down ? "PRESSED" : "RELEASED");
        } else if (event.type() == Sdlx::Event::Type::JOYSTICK_BATTERY_UPDATED) {
            const SDL_JoystickID which = event->jbattery.which;
            if (Sdlx::Gamepad::isGamepad(which)) { /* this is only reported for joysticks, so make sure this joystick is
                                                      _actually_ a gamepad. */
                addMessage(which, "Gamepad #%u battery -> %s - %d%%", static_cast<unsigned int>(which),
                           batteryStateString(event->jbattery.state), event->jbattery.percent);
            }
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        const std::chrono::duration<float> msgLifetime =
            std::chrono::milliseconds{3500}; /* how long a message lives. */
        float prevY = 0.0f;
        int winw = 640, winh = 480;

        renderer_.setDrawColor(0, 0, 0, 255);
        renderer_.clear();
        window_.getSize(winw, winh);

        auto &messages = messages_;
        for (size_t i = 0; i < messages.size();) {
            EventMessage &msg = messages[i];
            const float lifePercent = std::chrono::duration<float>(now - msg.startTime) / msgLifetime;
            if (lifePercent >= 1.0f) { /* msg is done. */
                messages.erase(messages.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }

            const float x = (static_cast<float>(winw) - (msg.str.size() * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2.0f;
            const float y = static_cast<float>(winh) * lifePercent;
            if ((prevY != 0.0f) && ((prevY - y) < static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE))) {
                msg.startTime = now;
                break; // wait for the previous message to tick up a little.
            }

            renderer_.setDrawColor(msg.color.r, msg.color.g, msg.color.b,
                                   static_cast<std::uint8_t>(static_cast<float>(msg.color.a) * (1.0f - lifePercent)));
            renderer_.drawDebugText(x, y, msg.str.c_str());

            prevY = y;
            i++;
        }

        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    void addMessage(SDL_JoystickID jid, char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(3);

    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::map<SDL_JoystickID, Sdlx::Gamepad> gamepads_; /* the opened gamepads, which close with the app. */
    std::array<SDL_Color, 64> colors_;
    std::deque<EventMessage> messages_;
    std::chrono::steady_clock::time_point
        axisMotionCooldownTime_; /* these are spammy, only show every X milliseconds. */
};

void GamepadEventsApp::addMessage(SDL_JoystickID jid, char const *fmt, ...) {
    char str[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(str, sizeof(str), fmt, ap);
    va_end(ap);

    messages_.push_back({str, colors_[static_cast<size_t>(jid) % colors_.size()], std::chrono::steady_clock::now()});
}

SDLX_APPLICATION_MAIN(GamepadEventsApp)
