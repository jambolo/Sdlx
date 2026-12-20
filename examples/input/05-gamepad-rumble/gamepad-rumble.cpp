/*
 * This example rumbles gamepads on button presses.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Gamepad.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct GamepadInfo {
    SDL_JoystickID gamepadId = 0;
    char const *action = nullptr;
    Sdlx::Gamepad gamepad;
};

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse, so the gamepads close first,
   then the renderer and window. */
class GamepadRumbleApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Input Gamepad Rumble", "1.0", "com.example.input-gamepad-rumble");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::GAMEPAD);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/input/gamepad-rumble", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        GamepadInfo *info;

        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_ADDED) {
            /* this event is sent for each hotplugged stick, but also each already-connected gamepad when the gamepad
               subsystem starts. */
            info = findGamepadInfo(0); /* find an empty space */
            if (info) {
                info->gamepad = Sdlx::Gamepad::open(event->gdevice.which);
                if (info->gamepad) {
                    info->gamepadId = event->gdevice.which;
                    info->action = "idle";
                }
            }
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_REMOVED) {
            info = findGamepadInfo(event->gdevice.which);
            if (info) {
                info->gamepad.reset(); /* closes the gamepad. */
                info->gamepadId = 0;
            }
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_BUTTON_DOWN) {
            info = findGamepadInfo(event->gbutton.which);
            if (info) {
                switch (event->gbutton.button) {
                case SDL_GAMEPAD_BUTTON_SOUTH:
                    info->gamepad.rumble(0xFFFF, 0x0000, std::chrono::seconds{5});
                    info->action = "rumble high frequency";
                    break;

                case SDL_GAMEPAD_BUTTON_EAST:
                    info->gamepad.rumble(0x0000, 0xFFFF, std::chrono::seconds{5});
                    info->action = "rumble low frequency";
                    break;

                default:
                    break;
                }
            }
        } else if (event.type() == Sdlx::Event::Type::GAMEPAD_BUTTON_UP) {
            info = findGamepadInfo(event->gbutton.which);
            if (info) {
                info->gamepad.rumble(0x0000, 0x0000, std::chrono::milliseconds{0});
                info->action = "idle";
            }
        }
        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        auto &renderer = renderer_;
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
        for (GamepadInfo const &info : gamepadsInfo_) {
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

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    GamepadInfo *findGamepadInfo(SDL_JoystickID which) {
        for (GamepadInfo &info : gamepadsInfo_) {
            if (info.gamepadId == which) {
                return &info;
            }
        }
        return nullptr; /* not found */
    }

    static void drawCenteredText(Sdlx::Renderer &renderer, const int rw, int &y, const char *str) {
        const int x = (rw - (static_cast<int>(std::strlen(str)) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE)) / 2;
        if (*str) {
            renderer.drawDebugText(static_cast<float>(x), static_cast<float>(y), str);
        }
        y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * 2;
    }

    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::array<GamepadInfo, 16> gamepadsInfo_; /* if you have more than this, we'll ignore it. */
};

SDLX_APPLICATION_MAIN(GamepadRumbleApp)
