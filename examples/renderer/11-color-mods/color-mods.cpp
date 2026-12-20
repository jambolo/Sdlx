/*
 * This example creates a window and a renderer, and then draws some textures
 * with different color modulations to it every frame.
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
#include <cmath>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class ColorModsApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Color Mods", "1.0", "com.example.renderer-color-mods");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/color-mods", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D
           engines refer to these as "sprites." We'll do a static texture (upload once, draw many
           times) with data from a bitmap file. */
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
        const float w = static_cast<float>(textureWidth_);
        const float h = static_cast<float>(textureHeight_);
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start_)
                               .count(); /* seconds since the program started. */

        /* choose the modulation values for the center texture. The sine wave trick makes it fade between colors
         * smoothly. */
        const float red = static_cast<float>(0.5 + 0.5 * std::sin(now));
        const float green = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 2 / 3));
        const float blue = static_cast<float>(0.5 + 0.5 * std::sin(now + SDL_PI_D * 4 / 3));

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        /* Just draw the static texture a few times. You can think of it like a
           stamp, there isn't a limit to the number of times you can draw with it. */

        /* Color modulation multiplies each pixel's red, green, and blue intensities by the mod values,
           so multiplying by 1.0f will leave a color intensity alone, 0.0f will shut off that color
           completely, etc. */

        /* top left; let's make this one blue! */
        SDL_FRect dstRect{0.0f, 0.0f, w, h};
        texture_.setColorModFloat(0.0f, 0.0f, 1.0f); /* kill all red and green. */
        renderer_.drawTexture(texture_, nullptr, &dstRect);

        /* center this one, and have it cycle through red/green/blue modulations. */
        dstRect = {(WINDOW_WIDTH - w) / 2.0f, (WINDOW_HEIGHT - h) / 2.0f, w, h};
        texture_.setColorModFloat(red, green, blue);
        renderer_.drawTexture(texture_, nullptr, &dstRect);

        /* bottom right; let's make this one red! */
        dstRect = {WINDOW_WIDTH - w, WINDOW_HEIGHT - h, w, h};
        texture_.setColorModFloat(1.0f, 0.0f, 0.0f); /* kill all green and blue. */
        renderer_.drawTexture(texture_, nullptr, &dstRect);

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
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(ColorModsApp)
