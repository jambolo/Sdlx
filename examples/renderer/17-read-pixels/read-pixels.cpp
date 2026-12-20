/*
 * This example creates a window and a renderer, and draws a rotating texture to it, reads back the rendered pixels,
 * converts them to black and white, and then draws the converted image to a corner of the screen.
 *
 * This isn't necessarily an efficient thing to do--in real life one might want to do this sort of thing with a render
 * target--but it's just a visual example of how to use Renderer::readPixels().
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Sdlx.h>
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

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class ReadPixelsApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Read Pixels", "1.0", "com.example.renderer-read-pixels");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/read-pixels", WINDOW_WIDTH, WINDOW_HEIGHT,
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
        const std::int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_)
                .count(); /* milliseconds since the program started. */

        /* we'll have a texture rotate around over 2 seconds (2000 milliseconds). 360 degrees in a circle! */
        const float rotation = (static_cast<float>(static_cast<int>(now % 2000)) / 2000.0f) * 360.0f;

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        /* Center this one, and draw it with some rotation so it spins! */
        SDL_FRect dstRect{static_cast<float>(WINDOW_WIDTH - textureWidth_) / 2.0f,
                          static_cast<float>(WINDOW_HEIGHT - textureHeight_) / 2.0f, static_cast<float>(textureWidth_),
                          static_cast<float>(textureHeight_)};
        /* rotate it around the center of the texture; you can rotate it from a different point, too! */
        SDL_FPoint center{textureWidth_ / 2.0f, textureHeight_ / 2.0f};
        renderer_.drawTextureRotated(texture_, nullptr, &dstRect, rotation, &center, Sdlx::FlipMode::NONE);

        /* this next whole thing is _super_ expensive. Seriously, don't do this in real life. */

        /* Download the pixels of what has just been rendered. This has to wait for the GPU to finish rendering it and
           everything before it, and then make an expensive copy from the GPU to system RAM! */
        Sdlx::Surface surface = renderer_.readPixels();

        /* This is also expensive, but easier: convert the pixels to a format we want. */
        if (surface && (surface->format != SDL_PIXELFORMAT_RGBA8888) && (surface->format != SDL_PIXELFORMAT_BGRA8888)) {
            surface = surface.converted(SDL_PIXELFORMAT_RGBA8888);
        }

        if (surface) {
            /* Rebuild convertedTexture_ if the dimensions have changed (window resized, etc). */
            if ((surface->w != convertedTextureWidth_) || (surface->h != convertedTextureHeight_)) {
                convertedTexture_ = Sdlx::Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, Sdlx::Texture::Access::STREAMING,
                                                  surface->w, surface->h);
                if (!convertedTexture_) {
                    SDL_Log("Couldn't (re)create conversion texture: %s", SDL_GetError());
                    return Result::FAILURE;
                }
                convertedTextureWidth_ = surface->w;
                convertedTextureHeight_ = surface->h;
            }

            /* Turn each pixel into either black or white. This is a lousy technique but it works here. In real life,
               something like Floyd-Steinberg dithering might work better:
               https://en.wikipedia.org/wiki/Floyd%E2%80%93Steinberg_dithering*/
            for (int y = 0; y < surface->h; y++) {
                auto *pixels = reinterpret_cast<std::uint32_t *>(static_cast<std::uint8_t *>(surface->pixels) +
                                                                 (y * surface->pitch));
                for (int x = 0; x < surface->w; x++) {
                    auto *p = reinterpret_cast<std::uint8_t *>(&pixels[x]);
                    const std::uint32_t average = (static_cast<std::uint32_t>(p[1]) + static_cast<std::uint32_t>(p[2]) +
                                                   static_cast<std::uint32_t>(p[3])) /
                                                  3;
                    if (average == 0) {
                        p[0] = p[3] = 0xFF; /* make pure black pixels red. */
                        p[1] = p[2] = 0;
                    } else {
                        p[1] = p[2] = p[3] =
                            (average > 50) ? 0xFF : 0x00; /* make everything else either black or white. */
                    }
                }
            }

            /* upload the processed pixels back into a texture. */
            convertedTexture_.update(nullptr, surface->pixels, surface->pitch);

            /* draw the texture to the top-left of the screen. */
            dstRect = {0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH) / 4.0f, static_cast<float>(WINDOW_HEIGHT) / 4.0f};
            renderer_.drawTexture(convertedTexture_, nullptr, &dstRect);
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
    Sdlx::Texture convertedTexture_;
    int convertedTextureWidth_ = 0;
    int convertedTextureHeight_ = 0;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(ReadPixelsApp)
