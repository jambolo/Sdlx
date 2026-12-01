/*
 * This example creates a window and a renderer, and then clears the window to a different color every frame, so you'll
 * effectively get a window that's smoothly fading between colors.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <cmath>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class ClearApp : public Sdlx::Application
{
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override
    {
        Sdlx::Session::setAppMetadata("Example Renderer Clear", "1.0", "com.example.renderer-clear");

        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/clear", 640, 480, SDL_WINDOW_RESIZABLE, window_,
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
        const double now = static_cast<double>(SDL_GetTicks()) / 1000.0; /* convert from milliseconds to seconds. */
        /* choose the color for the frame we will draw. The sine wave trick makes it fade between colors smoothly. */
        const float red = static_cast<float>(0.5 + 0.5 * std::sin(now));
        const float green = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 2 / 3));
        const float blue = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 4 / 3));
        renderer_.setDrawColorFloat(red, green, blue, SDL_ALPHA_OPAQUE_FLOAT); /* new color, full alpha. */

        /* clear the window to the draw color. */
        renderer_.clear();

        /* put the newly-cleared rendering on the screen. */
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
};

SDLX_APPLICATION_MAIN(ClearApp)
