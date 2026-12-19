/*
 * This example creates a window and a renderer, and then draws a streaming
 * texture to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

constexpr int TEXTURE_SIZE = 150;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class StreamingTexturesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Streaming Textures", "1.0",
                                      "com.example.renderer-streaming-textures");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/streaming-textures", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        texture_ = Sdlx::Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, Sdlx::Texture::Access::STREAMING, TEXTURE_SIZE,
                                 TEXTURE_SIZE);
        if (!texture_) {
            SDL_Log("Couldn't create streaming texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const std::int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_)
                .count(); /* milliseconds since the program started. */

        /* we'll have some color move around over a few seconds. */
        const float direction = ((now % 2000) >= 1000) ? 1.0f : -1.0f;
        const float scale = (static_cast<float>(static_cast<int>(now % 1000) - 500) / 500.0f) * direction;

        /* To update a streaming texture, you need to lock it first. This gets you access to the pixels.
           Note that this is considered a _write-only_ operation: the buffer you get from locking
           might not actually have the existing contents of the texture, and you have to write to every
           locked pixel! */

        /* You can use lock() to get an array of raw pixels, but we're going to use
           lockToSurface() here, because it wraps that array in a temporary Surface,
           letting us use the surface drawing functions instead of lighting up individual pixels. */
        {
            auto lock = texture_.lockToSurface();
            if (lock) {
                Sdlx::Surface surface = lock.surface();
                surface.fillRect(nullptr, surface.mapRGB(0, 0, 0)); /* make the whole surface black */
                SDL_Rect r;
                r.w = TEXTURE_SIZE;
                r.h = TEXTURE_SIZE / 10;
                r.x = 0;
                r.y = static_cast<int>(static_cast<float>(TEXTURE_SIZE - r.h) * ((scale + 1.0f) / 2.0f));
                surface.fillRect(&r, surface.mapRGB(0, 255, 0)); /* make a strip of the surface green */
            } /* the lock ends here: that uploads the changes (and frees the temporary surface)! */
        }

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(66, 66, 66, SDL_ALPHA_OPAQUE); /* grey, full alpha */
        renderer_.clear();                                    /* start with a blank canvas. */

        /* Just draw the static texture a few times. You can think of it like a
           stamp, there isn't a limit to the number of times you can draw with it. */

        /* Center this one. It'll draw the latest version of the texture we drew while it was locked. */
        SDL_FRect dstRect;
        dstRect.x = static_cast<float>(WINDOW_WIDTH - TEXTURE_SIZE) / 2.0f;
        dstRect.y = static_cast<float>(WINDOW_HEIGHT - TEXTURE_SIZE) / 2.0f;
        dstRect.w = dstRect.h = static_cast<float>(TEXTURE_SIZE);
        renderer_.drawTexture(texture_, nullptr, &dstRect);

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(StreamingTexturesApp)
