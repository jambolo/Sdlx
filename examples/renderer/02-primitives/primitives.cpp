/*
 * This example creates a window and a renderer, and then draws some
 * primitives (rectangles, points, lines) to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class PrimitivesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Primitives", "1.0", "com.example.renderer-primitives");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/primitives", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* set up some random points */
        for (auto &point : points_) {
            point.x = (SDL_randf() * 440.0f) + 100.0f;
            point.y = (SDL_randf() * 280.0f) + 100.0f;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        SDL_FRect rect;

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(33, 33, 33, SDL_ALPHA_OPAQUE); /* dark gray, full alpha */
        renderer_.clear();                                    /* start with a blank canvas. */

        /* draw a filled rectangle in the middle of the canvas. */
        renderer_.setDrawColor(0, 0, 255, SDL_ALPHA_OPAQUE); /* blue, full alpha */
        rect.x = rect.y = 100;
        rect.w = 440;
        rect.h = 280;
        renderer_.fillRect(&rect);

        /* draw some points across the canvas. */
        renderer_.setDrawColor(255, 0, 0, SDL_ALPHA_OPAQUE); /* red, full alpha */
        renderer_.drawPoints(points_.data(), static_cast<int>(points_.size()));

        /* draw a unfilled rectangle in-set a little bit. */
        renderer_.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE); /* green, full alpha */
        rect.x += 30;
        rect.y += 30;
        rect.w -= 60;
        rect.h -= 60;
        renderer_.drawRect(&rect);

        /* draw two lines in an X across the whole canvas. */
        renderer_.setDrawColor(255, 255, 0, SDL_ALPHA_OPAQUE); /* yellow, full alpha */
        renderer_.drawLine(0, 0, 640, 480);
        renderer_.drawLine(0, 480, 640, 0);

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::array<SDL_FPoint, 500> points_;
};

SDLX_APPLICATION_MAIN(PrimitivesApp)
