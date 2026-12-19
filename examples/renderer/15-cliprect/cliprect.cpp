/*
 * This example creates a window and a renderer, and then draws a scene to it every frame, while sliding around a
 * clipping rectangle.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Sdlx.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <chrono>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;
constexpr int CLIPRECT_SIZE = 250;
constexpr int CLIPRECT_SPEED = 200; /* pixels per second */

/* A lot of this program is examples/renderer/02-primitives, so we have a good visual that we can slide a clip rect
   around. The actual new magic in here is Renderer::ClipRectGuard, which calls Renderer::setClipRect().

   Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class CliprectApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Clipping Rectangle", "1.0", "com.example.renderer-cliprect");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/cliprect", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        lastTime_ = std::chrono::steady_clock::now();

        /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D engines refer to
           these as "sprites." We'll do a static texture (upload once, draw many times) with data from a bitmap file. */
        std::string const pngPath = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "sample.png";
        texture_ = Sdlx::loadTexture(renderer_, pngPath.c_str());
        if (!texture_) {
            SDL_Log("Couldn't load texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        auto &position = cliprectPosition_;
        auto &direction = cliprectDirection_;

        const SDL_Rect cliprect{static_cast<int>(SDL_roundf(position.x)), static_cast<int>(SDL_roundf(position.y)),
                                CLIPRECT_SIZE, CLIPRECT_SIZE};
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        const float elapsed = std::chrono::duration<float>(now - lastTime_).count(); /* seconds since last iteration */
        const float distance = elapsed * CLIPRECT_SPEED;

        /* Set a new clipping rectangle position */
        position.x += distance * direction.x;
        if (position.x < -CLIPRECT_SIZE) {
            position.x = -CLIPRECT_SIZE;
            direction.x = 1.0f;
        } else if (position.x >= WINDOW_WIDTH) {
            position.x = WINDOW_WIDTH - 1;
            direction.x = -1.0f;
        }

        position.y += distance * direction.y;
        if (position.y < -CLIPRECT_SIZE) {
            position.y = -CLIPRECT_SIZE;
            direction.y = 1.0f;
        } else if (position.y >= WINDOW_HEIGHT) {
            position.y = WINDOW_HEIGHT - 1;
            direction.y = -1.0f;
        }
        lastTime_ = now;

        /* The guard sets the clipping rectangle until it goes out of scope, at the end of this function. */
        Sdlx::Renderer::ClipRectGuard clip(renderer_, &cliprect);

        /* okay, now draw! */

        /* Note that Renderer::clear is _not_ affected by the clipping rectangle! */
        renderer_.setDrawColor(33, 33, 33, SDL_ALPHA_OPAQUE); /* grey, full alpha */
        renderer_.clear();                                    /* start with a blank canvas. */

        /* stretch the texture across the entire window. Only the piece in the clipping rectangle will actually render,
           though! */
        renderer_.drawTexture(texture_, nullptr, nullptr);

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    SDL_FPoint cliprectPosition_{0.0f, 0.0f};
    SDL_FPoint cliprectDirection_{1.0f, 1.0f};
    std::chrono::steady_clock::time_point lastTime_;
};

SDLX_APPLICATION_MAIN(CliprectApp)
