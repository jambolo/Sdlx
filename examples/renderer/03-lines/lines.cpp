/*
 * This example creates a window and a renderer, and then draws some lines to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class LinesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Lines", "1.0", "com.example.renderer-lines");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/lines", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {

        /* Lines (line segments, really) are drawn in terms of points: a set of
           X and Y coordinates, one set for each end of the line.
           (0, 0) is the top left of the window, and larger numbers go down
           and to the right. This isn't how geometry works, but this is pretty
           standard in 2D graphics. */
        static constexpr std::array<SDL_FPoint, 9> linePoints{{{100, 354},
                                                               {220, 230},
                                                               {140, 230},
                                                               {320, 100},
                                                               {500, 230},
                                                               {420, 230},
                                                               {540, 354},
                                                               {400, 354},
                                                               {100, 354}}};

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(100, 100, 100, SDL_ALPHA_OPAQUE); /* grey, full alpha */
        renderer_.clear();                                       /* start with a blank canvas. */

        /* You can draw lines, one at a time, like these brown ones... */
        renderer_.setDrawColor(127, 49, 32, SDL_ALPHA_OPAQUE);
        renderer_.drawLine(240, 450, 400, 450);
        renderer_.drawLine(240, 356, 400, 356);
        renderer_.drawLine(240, 356, 240, 450);
        renderer_.drawLine(400, 356, 400, 450);

        /* You can also draw a series of connected lines in a single batch... */
        renderer_.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE);
        renderer_.drawLines(linePoints.data(), static_cast<int>(linePoints.size()));

        /* here's a bunch of lines drawn out from a center point in a circle. */
        /* we randomize the color of each line, so it functions as animation. */
        for (int i = 0; i < 360; i++) {
            const float size = 30.0f;
            const float x = 320.0f;
            const float y = 95.0f - (size / 2.0f);
            const float r = static_cast<float>(i) * (SDL_PI_F / 180.0f);
            renderer_.setDrawColor(static_cast<std::uint8_t>(SDL_rand(256)), static_cast<std::uint8_t>(SDL_rand(256)),
                                   static_cast<std::uint8_t>(SDL_rand(256)), SDL_ALPHA_OPAQUE);
            renderer_.drawLine(x, y, x + std::cos(r) * size, y + std::sin(r) * size);
        }

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
};

SDLX_APPLICATION_MAIN(LinesApp)
