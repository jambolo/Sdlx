/*
 * Blending combines a source color 'src', with the pixels already on the screen 'dst', to produce transparency and
 * other visual effects.
 *
 * formula: dst := (a * dst) op (b * src)
 *
 * where:
 *     dst: existed pixel on the screen.
 *     src: new pixel.
 *     a:   dst factor.
 *     b:   src factor.
 *     op:  blend operation (usually addition).
 *
 * In graphics programming, color and alpha are usually blended separately:
 *     dstRGB := (a * srcRGB) op (b * dstRGB)
 *     dstA   := (c * srcA)   op (d * dstA)
 *
 * This example uses Texture::setBlendMode() to apply blending to textures, and uses SDL_ComposeCustomBlendMode() to
 * create a custom blend mode.
 *
 * You can also use Renderer::setDrawBlendMode() to apply blending to the entire renderer, but it only affects filled
 * rects and lines, not textures.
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

#include <array>
#include <cstdint>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* UI Constants */
constexpr int ROWS = 2;
constexpr int COLS = 3;
constexpr float GRID_SIZE = (WINDOW_WIDTH - 1) / 18.0f;
constexpr float PANEL_SIZE = GRID_SIZE * 4;
constexpr float ROW_OFFSET = (WINDOW_HEIGHT - ROWS * PANEL_SIZE) / 4;
constexpr float COL_OFFSET = GRID_SIZE * COLS;
constexpr float RECT_SIZE = 50.0f;
constexpr float RED_OFFSET = GRID_SIZE;
constexpr float GREEN_OFFSET = RECT_SIZE / 3 + GRID_SIZE;
constexpr float BLUE_OFFSET = RECT_SIZE * 2 / 3 + GRID_SIZE;

constexpr std::array<char const *, ROWS * COLS> BLEND_MODE_NAMES{"NONE", "BLEND", "ADD",
                                                                 "MOD",  "MUL",   "SCREEN \"CUSTOM\""};

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed, the
   event handler below ends the program. */
class BlendingApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Blending", "1.0", "com.example.blending");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/blending", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        for (int row = 0; row < ROWS; row++) {
            for (int col = 0; col < COLS; col++) {
                panels_[col + row * COLS] = {col * PANEL_SIZE + col * COL_OFFSET,
                                             row * PANEL_SIZE + (row + 1) * ROW_OFFSET, PANEL_SIZE, PANEL_SIZE};
            }
        }

        /* Create 'screen blend' mode */
        blendModes_[ROWS * COLS - 1] =
            SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE_MINUS_DST_COLOR, /* srcRGB factor    := (1 - dstRGB) */
                                       SDL_BLENDFACTOR_ONE,                 /* dstRGB factor    := 1            */
                                       SDL_BLENDOPERATION_ADD,              /* RGB    operation := +            */
                                       SDL_BLENDFACTOR_ZERO,                /* srcA   factor    := 0            */
                                       SDL_BLENDFACTOR_ONE,                 /* dstA   factor    := dstA         */
                                       SDL_BLENDOPERATION_ADD               /* A      operation := +            */
            );

        Sdlx::Surface surface(static_cast<int>(RECT_SIZE), static_cast<int>(RECT_SIZE), SDL_PIXELFORMAT_RGBA8888);
        if (!surface) {
            SDL_Log("Couldn't create surface: %s", SDL_GetError());
            return Result::FAILURE;
        }

        surface.fillRect(nullptr, 0xFF0000FF); /* Red */
        redRectTexture_ = Sdlx::Texture(renderer_, surface);
        if (!redRectTexture_) {
            SDL_Log("Couldn't create texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        surface.fillRect(nullptr, 0x00FF00FF); /* Green */
        greenRectTexture_ = Sdlx::Texture(renderer_, surface);
        if (!greenRectTexture_) {
            SDL_Log("Couldn't create texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        surface.fillRect(nullptr, 0x0000FFFF); /* Blue */
        blueRectTexture_ = Sdlx::Texture(renderer_, surface);
        if (!blueRectTexture_) {
            SDL_Log("Couldn't create texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE;
    }

    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS;
        }

        if (event.type() == Sdlx::Event::Type::KEY_DOWN) {
            /* UP arrow increase alpha */
            if (event->key.key == SDLK_UP && alpha_ <= 255 - 8) {
                alpha_ += 8;
            }
            /* DOWN arrow decrease alpha */
            if (event->key.key == SDLK_DOWN && alpha_ >= 8) {
                alpha_ -= 8;
            }
        }

        return Result::CONTINUE;
    }

    Result iterate() override {
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.clear();

        /* Render checkerboard panels */
        for (int i = 0; i < ROWS * COLS; i++) {
            /* Loop through the panel pixels */
            for (float y = panels_[i].y; y < PANEL_SIZE + panels_[i].y; y += GRID_SIZE) {
                for (float x = panels_[i].x; x < PANEL_SIZE + panels_[i].x; x += GRID_SIZE) {
                    SDL_FRect grid{x, y, GRID_SIZE, GRID_SIZE};
                    bool dark = static_cast<int>(x / GRID_SIZE + y / GRID_SIZE) % 2;
                    if (dark) {
                        renderer_.setDrawColor(70, 70, 70, 255); /* Darker color  */
                    } else {
                        renderer_.setDrawColor(110, 110, 110, 255); /* Lighter color */
                    }
                    renderer_.fillRect(&grid);
                }
            }

            /* Label the blend mode */
            renderer_.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE);
            renderer_.drawDebugText(panels_[i].x, panels_[i].y - 15, BLEND_MODE_NAMES[i]);
        }

        /* Render panels */
        renderer_.drawRects(panels_.data(), ROWS * COLS);

        /* Render UI text */
        renderer_.drawDebugText((WINDOW_WIDTH - 176) / 2, WINDOW_HEIGHT - 30, "UP/DOWN: CHANGE ALPHA");
        renderer_.drawDebugTextFormat((WINDOW_WIDTH - 80) / 2, WINDOW_HEIGHT - 20, "ALPHA: %d", alpha_);

        /* Update textures alpha mod */
        redRectTexture_.setAlphaMod(alpha_);
        greenRectTexture_.setAlphaMod(alpha_);
        blueRectTexture_.setAlphaMod(alpha_);

        /* Render panels */
        for (int i = 0; i < ROWS * COLS; i++) {
            /* Update rects destination */
            SDL_FRect redDst{panels_[i].x + RED_OFFSET, panels_[i].y + RED_OFFSET, RECT_SIZE, RECT_SIZE};
            SDL_FRect greenDst{panels_[i].x + GREEN_OFFSET, panels_[i].y + GREEN_OFFSET, RECT_SIZE, RECT_SIZE};
            SDL_FRect blueDst{panels_[i].x + BLUE_OFFSET, panels_[i].y + BLUE_OFFSET, RECT_SIZE, RECT_SIZE};

            /* Apply the current blend mode */
            const bool supported = redRectTexture_.setBlendMode(static_cast<Sdlx::BlendMode>(
                blendModes_[i])); /* just make sure the renderer supports this blend mode */
            greenRectTexture_.setBlendMode(static_cast<Sdlx::BlendMode>(blendModes_[i]));
            blueRectTexture_.setBlendMode(static_cast<Sdlx::BlendMode>(blendModes_[i]));

            /* Render textures */
            renderer_.drawTexture(redRectTexture_, nullptr, &redDst);
            renderer_.drawTexture(greenRectTexture_, nullptr, &greenDst);
            renderer_.drawTexture(blueRectTexture_, nullptr, &blueDst);

            /* Not all renderers support all blend modes. The renderer will try to pick something close in this case,
               but it should be noted that the results might be unexpected, so we add "[UNSUPPORTED]" to this panel. */
            if (!supported) {
                const float textWidth = 104.0f;
                const SDL_FRect dst{panels_[i].x + ((panels_[i].w - textWidth) / 2.0f),
                                    panels_[i].y + (panels_[i].h - 8), textWidth, 8};
                renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
                renderer_.fillRect(&dst);
                renderer_.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE);
                renderer_.drawDebugText(dst.x, dst.y, "[UNSUPPORTED]");
            }
        }

        renderer_.present();
        return Result::CONTINUE;
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture redRectTexture_;
    Sdlx::Texture greenRectTexture_;
    Sdlx::Texture blueRectTexture_;
    std::array<SDL_FRect, ROWS * COLS> panels_{};
    std::uint8_t alpha_ = 255;
    std::array<SDL_BlendMode, ROWS * COLS> blendModes_{/* The default no blending: dstRGB := srcRGB
                                                                                   dstA   := srcA   */
                                                       SDL_BLENDMODE_NONE,

                                                       /* Alpha blending: dstRGB := srcA * srcRGB + (1 - srcA) * dstRGB
                                                                          dstA   := srcA          + (1 - srcA) * dstA */
                                                       SDL_BLENDMODE_BLEND,

                                                       /* Additive blending: dstRGB := srcRGB + dstRGB
                                                                             dstA   := srcA   + dstA   */
                                                       SDL_BLENDMODE_ADD,

                                                       /* Modulate blending: dstRGB := srcRGB * dstRGB
                                                                             dstA   := dstA            */
                                                       SDL_BLENDMODE_MOD,

                                                       /* Multiply blending: dstRGB := srcRGB * dstRGB + (1 - srcA) *
                                                          dstRGB dstA   := dstA                                  */
                                                       SDL_BLENDMODE_MUL,

                                                       /* Our custom blending 'Screen Blending': dstRGB := 1 - (1 -
                                                          dstRGB) * (1 - srcRGB) dstA   := dstA */
                                                       0};
};

SDLX_APPLICATION_MAIN(BlendingApp)
