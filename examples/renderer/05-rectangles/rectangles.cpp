/*
 * This example creates a window and a renderer, and then draws some rectangles to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class RectanglesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Rectangles", "1.0", "com.example.renderer-rectangles");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/rectangles", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        std::array<SDL_FRect, 16> rects;
        const std::int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_)
                .count(); /* milliseconds since the program started. */

        /* we'll have the rectangles grow and shrink over a few seconds. */
        const float direction = ((now % 2000) >= 1000) ? 1.0f : -1.0f;
        const float scale = (static_cast<float>(static_cast<int>(now % 1000) - 500) / 500.0f) * direction;

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        /* Rectangles are comprised of set of X and Y coordinates, plus width and
           height. (0, 0) is the top left of the window, and larger numbers go
           down and to the right. This isn't how geometry works, but this is
           pretty standard in 2D graphics. */

        /* Let's draw a single rectangle (square, really). */
        rects[0].x = rects[0].y = 100;
        rects[0].w = rects[0].h = 100 + (100 * scale);
        renderer_.setDrawColor(255, 0, 0, SDL_ALPHA_OPAQUE); /* red, full alpha */
        renderer_.drawRect(&rects[0]);

        /* Now let's draw several rectangles with one function call. */
        for (int i = 0; i < 3; i++) {
            const float size = (i + 1) * 50.0f;
            rects[i].w = rects[i].h = size + (size * scale);
            rects[i].x = (WINDOW_WIDTH - rects[i].w) / 2;  /* center it. */
            rects[i].y = (WINDOW_HEIGHT - rects[i].h) / 2; /* center it. */
        }
        renderer_.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE); /* green, full alpha */
        renderer_.drawRects(rects.data(), 3);                /* draw three rectangles at once */

        /* those were rectangle _outlines_, really. You can also draw _filled_ rectangles! */
        rects[0].x = 400;
        rects[0].y = 50;
        rects[0].w = 100 + (100 * scale);
        rects[0].h = 50 + (50 * scale);
        renderer_.setDrawColor(0, 0, 255, SDL_ALPHA_OPAQUE); /* blue, full alpha */
        renderer_.fillRect(&rects[0]);

        /* ...and also fill a bunch of rectangles at once... */
        for (std::size_t i = 0; i < rects.size(); i++) {
            const float w = static_cast<float>(WINDOW_WIDTH) / static_cast<float>(rects.size());
            const float h = static_cast<float>(i) * 8.0f;
            rects[i].x = static_cast<float>(i) * w;
            rects[i].y = WINDOW_HEIGHT - h;
            rects[i].w = w;
            rects[i].h = h;
        }
        renderer_.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */
        renderer_.fillRects(rects.data(), static_cast<int>(rects.size()));

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(RectanglesApp)
