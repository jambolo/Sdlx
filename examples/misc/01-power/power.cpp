/*
 * This example code reports power status (plugged in, battery level, etc).
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class PowerApp : public Sdlx::Application
{
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override
    {
        Sdlx::Session::setAppMetadata("Example Misc Power", "1.0", "com.example.misc-power");

        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/misc/power", 640, 480, SDL_WINDOW_RESIZABLE, window_,
                                              renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override
    {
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

        renderer_.setDrawColor(clearr, clearg, clearb, 255);
        renderer_.clear();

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

            renderer_.setDrawColor(barr, barg, barb, 255); /* draw percent bar. */
            renderer_.fillRect(&pctrect);
            renderer_.setDrawColor(framer, frameg, frameb, 255); /* draw frame on top of bar. */
            renderer_.drawRect(&frame);
            renderer_.setDrawColor(textr, textg, textb, 255);
            renderer_.drawDebugText(x, y, msgbuf); /* draw text about battery level */
        }

        if (msg) {
            const float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
            const float y = frame.y - (CHAR_SIZE * 2);
            renderer_.setDrawColor(textr, textg, textb, 255);
            renderer_.drawDebugText(x, y, msg);
        }

        if (msg2) {
            const float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg2)))) / 2.0f);
            const float y = frame.y - (CHAR_SIZE * 4);
            renderer_.setDrawColor(textr, textg, textb, 255);
            renderer_.drawDebugText(x, y, msg2);
        }

        /* put the new rendering on the screen. */
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
};

SDLX_APPLICATION_MAIN(PowerApp)
