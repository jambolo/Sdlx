/*
 * This example creates a window and a renderer, and then draws some textures to it every frame, adjusting the
 * viewport.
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

#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class ViewportApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Viewport", "1.0", "com.example.renderer-viewport");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/viewport", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D engines refer to
           these as "sprites." We'll do a static texture (upload once, draw many times) with data from a bitmap file. */
        std::string const pngPath = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "sample.png";
        texture_ = Sdlx::loadTexture(renderer_, pngPath.c_str());
        if (!texture_) {
            SDL_Log("Couldn't load texture: %s", SDL_GetError());
            return Result::FAILURE;
        }
        textureWidth_ = texture_->w;
        textureHeight_ = texture_->h;

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        SDL_FRect dstRect{0, 0, static_cast<float>(textureWidth_), static_cast<float>(textureHeight_)};

        /* Setting a viewport has the effect of limiting the area that rendering can happen, and making coordinate (0,
           0) live somewhere else in the window. It does _not_ scale rendering to fit the viewport. */

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        /* Draw once with the whole window as the viewport. Each ViewportGuard below sets a viewport and puts the
           previous one (here, the whole window) back when it goes out of scope. */
        renderer_.drawTexture(texture_, nullptr, &dstRect);

        { /* bottom right quarter of the window. */
            const SDL_Rect viewport{WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2, WINDOW_WIDTH / 2, WINDOW_HEIGHT / 2};
            Sdlx::Renderer::ViewportGuard guard(renderer_, &viewport);
            renderer_.drawTexture(texture_, nullptr, &dstRect);
        }

        { /* bottom 20% of the window. Note it clips the width! */
            const SDL_Rect viewport{0, WINDOW_HEIGHT - (WINDOW_HEIGHT / 5), WINDOW_WIDTH / 5, WINDOW_HEIGHT / 5};
            Sdlx::Renderer::ViewportGuard guard(renderer_, &viewport);
            renderer_.drawTexture(texture_, nullptr, &dstRect);
        }

        { /* what happens if you try to draw above the viewport? It should clip! */
            const SDL_Rect viewport{100, 200, WINDOW_WIDTH, WINDOW_HEIGHT};
            Sdlx::Renderer::ViewportGuard guard(renderer_, &viewport);
            dstRect.y = -50;
            renderer_.drawTexture(texture_, nullptr, &dstRect);
        }

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    int textureWidth_ = 0;
    int textureHeight_ = 0;
};

SDLX_APPLICATION_MAIN(ViewportApp)
