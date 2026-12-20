/*
 * This example creates a window and a renderer, and then draws a cube using affine-transformed textures every frame.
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

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class AffineTexturesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Affine Textures", "1.0",
                                      "com.example.renderer-affine-textures");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/affine-textures", WINDOW_WIDTH, WINDOW_HEIGHT,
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

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const float x0 = 0.5f * WINDOW_WIDTH;
        const float y0 = 0.5f * WINDOW_HEIGHT;
        const float px = static_cast<float>(std::min(WINDOW_WIDTH, WINDOW_HEIGHT)) / std::sqrt(3.0f);

        const std::int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_)
                .count(); /* milliseconds since the program started. */
        const float rad = (static_cast<float>(static_cast<int>(now % 2000)) / 2000.0f) * SDL_PI_F * 2;
        const float cos = std::cos(rad);
        const float sin = std::sin(rad);

        const std::array<float, 3> k{3.0f / std::sqrt(50.0f), 4.0f / std::sqrt(50.0f), 5.0f / std::sqrt(50.0f)};
        const std::array<float, 9> mat{
            cos + (1.0f - cos) * k[0] * k[0],         -sin * k[2] + (1.0f - cos) * k[0] * k[1],
            sin * k[1] + (1.0f - cos) * k[0] * k[2],  sin * k[2] + (1.0f - cos) * k[0] * k[1],
            cos + (1.0f - cos) * k[1] * k[1],         -sin * k[0] + (1.0f - cos) * k[1] * k[2],
            -sin * k[1] + (1.0f - cos) * k[0] * k[2], sin * k[0] + (1.0f - cos) * k[1] * k[2],
            cos + (1.0f - cos) * k[2] * k[2],
        };

        std::array<float, 16> corners;
        for (int i = 0; i < 8; i++) {
            const float x = (i & 1) ? -0.5f : 0.5f;
            const float y = (i & 2) ? -0.5f : 0.5f;
            const float z = (i & 4) ? -0.5f : 0.5f;
            corners[0 + 2 * i] = mat[0] * x + mat[1] * y + mat[2] * z;
            corners[1 + 2 * i] = mat[3] * x + mat[4] * y + mat[5] * z;
        }

        renderer_.setDrawColor(0x42, 0x87, 0xf5, SDL_ALPHA_OPAQUE); // light blue background.
        renderer_.clear();

        for (int i = 1; i < 7; i++) {
            const int dir = 3 & ((i & 4) ? ~i : i);
            const int odd = (i & 1) ^ ((i & 2) >> 1) ^ ((i & 4) >> 2);
            if (0 < (odd ? 1.0f : -1.0f) * mat[5 + dir]) {
                continue;
            }

            int originIndex = (1 << ((dir - 1) % 3));
            int rightIndex = (1 << ((dir + odd) % 3)) | originIndex;
            int downIndex = (1 << ((dir + (odd ^ 1)) % 3)) | originIndex;
            if (!odd) {
                originIndex ^= 7;
                rightIndex ^= 7;
                downIndex ^= 7;
            }

            const SDL_FPoint origin{x0 + px * corners[0 + 2 * originIndex], y0 + px * corners[1 + 2 * originIndex]};
            const SDL_FPoint right{x0 + px * corners[0 + 2 * rightIndex], y0 + px * corners[1 + 2 * rightIndex]};
            const SDL_FPoint down{x0 + px * corners[0 + 2 * downIndex], y0 + px * corners[1 + 2 * downIndex]};
            renderer_.drawTextureAffine(texture_, nullptr, &origin, &right, &down);
        }

        renderer_.present();
        return Result::CONTINUE;
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(AffineTexturesApp)
