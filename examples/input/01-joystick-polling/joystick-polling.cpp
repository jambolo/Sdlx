/*
 * This example code looks for the current joystick state once per frame, and draws a visual representation of it.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

/* Joysticks are low-level interfaces: there's something with a bunch of buttons, axes and hats, in no understood order
   or position. This is a flexible interface, but you'll need to build some sort of configuration UI to let people tell
   you what button, etc, does what. On top of this interface, the Gamepad class works with lots of devices, and knows
   how to map arbitrary buttons and such to look like an Xbox/PlayStation/etc gamepad. This is easier, and better, for
   many games, but isn't necessarily a good fit for complex apps and hardware. A flight simulator, a realistic racing
   game, etc, might want the joystick interface instead of gamepads. */

/* A program can handle multiple joysticks, but for simplicity, this one only deals with the first stick it sees. */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Joystick.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse, so the joystick closes first,
   then the renderer and window. */
class JoystickPollingApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Input Joystick Polling", "1.0", "com.example.input-joystick-polling");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::JOYSTICK);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/input/joystick-polling", 640, 480,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        for (SDL_Color &color : colors_) {
            color.r = static_cast<std::uint8_t>(SDL_rand(255));
            color.g = static_cast<std::uint8_t>(SDL_rand(255));
            color.b = static_cast<std::uint8_t>(SDL_rand(255));
            color.a = 255;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (event.type() == Sdlx::Event::Type::JOYSTICK_ADDED) {
            /* this event is sent for each hotplugged stick, but also each already-connected joystick when the joystick
               subsystem starts. */
            if (!joystick_) { /* we don't have a stick yet and one was added, open it! */
                joystick_ = Sdlx::Joystick::open(event->jdevice.which);
                if (!joystick_) {
                    SDL_Log("Failed to open joystick ID %u: %s", static_cast<unsigned int>(event->jdevice.which),
                            SDL_GetError());
                }
            }
        } else if (event.type() == Sdlx::Event::Type::JOYSTICK_REMOVED) {
            if (joystick_ && (joystick_.getID() == event->jdevice.which)) {
                joystick_.reset(); /* our joystick was unplugged. */
            }
        }
        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        auto &renderer = renderer_;
        auto &joystick = joystick_;
        int winw = 640, winh = 480;
        std::string text = "Plug in a joystick, please.";
        float x, y;

        if (joystick) { /* we have a stick opened? */
            text = joystick.getName();
        }

        renderer.setDrawColor(0, 0, 0, 255);
        renderer.clear();
        window_.getSize(winw, winh);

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
                const SDL_Color &color = colors_[i % colors_.size()];
                const float val = static_cast<float>(joystick.getAxis(i)) / 32767.0f; /* make it -1.0f to 1.0f */
                const float dx = x + (val * x);
                const SDL_FRect dst = {dx, y, x - std::fabs(dx), size};
                renderer.setDrawColor(color.r, color.g, color.b, color.a);
                renderer.fillRect(&dst);
                y += size;
            }

            /* draw buttons as blocks across top of window. We only know the button numbers, but not where they are on
               the device. */
            total = joystick.getNumButtons();
            x = (winw - (total * size)) / 2;
            for (int i = 0; i < total; i++) {
                const SDL_Color &color = colors_[i % colors_.size()];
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
                const SDL_Color &color = colors_[i % colors_.size()];
                const float thirdsize = size / 3.0f;
                const std::array<SDL_FRect, 2> cross = {
                    {{x, y + thirdsize, size, thirdsize}, {x + thirdsize, y, thirdsize, size}}};
                const Sdlx::Joystick::Hat hat = joystick.getHat(i);

                renderer.setDrawColor(90, 90, 90, 255);
                renderer.fillRects(cross.data(), static_cast<int>(cross.size()));

                renderer.setDrawColor(color.r, color.g, color.b, color.a);

                if (Sdlx::hasAny(hat, Sdlx::Joystick::Hat::UP)) {
                    const SDL_FRect dst = {x + thirdsize, y, thirdsize, thirdsize};
                    renderer.fillRect(&dst);
                }

                if (Sdlx::hasAny(hat, Sdlx::Joystick::Hat::RIGHT)) {
                    const SDL_FRect dst = {x + (thirdsize * 2), y + thirdsize, thirdsize, thirdsize};
                    renderer.fillRect(&dst);
                }

                if (Sdlx::hasAny(hat, Sdlx::Joystick::Hat::DOWN)) {
                    const SDL_FRect dst = {x + thirdsize, y + (thirdsize * 2), thirdsize, thirdsize};
                    renderer.fillRect(&dst);
                }

                if (Sdlx::hasAny(hat, Sdlx::Joystick::Hat::LEFT)) {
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

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Joystick joystick_;
    std::array<SDL_Color, 64> colors_;
};

SDLX_APPLICATION_MAIN(JoystickPollingApp)
