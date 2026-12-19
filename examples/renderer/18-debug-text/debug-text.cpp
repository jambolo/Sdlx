/*
 * This example creates a window and a renderer, and then draws some text using Renderer::drawDebugText() every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <chrono>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class DebugTextApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Debug Texture", "1.0", "com.example.renderer-debug-text");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/debug-text", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const int charsize = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        renderer_.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */
        renderer_.drawDebugText(272, 100, "Hello world!");
        renderer_.drawDebugText(224, 150, "This is some debug text.");

        { /* the guard sets light blue, full alpha, and puts white back when it goes out of scope. */
            Sdlx::Renderer::DrawColorGuard color(renderer_, 51, 102, 255, SDL_ALPHA_OPAQUE);
            renderer_.drawDebugText(184, 200, "You can do it in different colors.");
        }

        { /* the guard sets the scale, and puts the old scale back when it goes out of scope. */
            Sdlx::Renderer::ScaleGuard scale(renderer_, 4.0f, 4.0f);
            renderer_.drawDebugText(14, 65, "It can be scaled.");
        }
        renderer_.drawDebugText(64, 350, "This only does ASCII chars. So this laughing emoji won't draw: 🤣");

        renderer_.drawDebugTextFormat(
            static_cast<float>(WINDOW_WIDTH - (charsize * 46)) / 2, 400,
            "(This program has been running for %lld seconds.)",
            static_cast<long long>(
                std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start_).count()));

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(DebugTextApp)
