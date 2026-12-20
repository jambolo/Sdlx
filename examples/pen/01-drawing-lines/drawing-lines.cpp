/*
 * This example code reads pen/stylus input and draws lines. Darker lines for harder pressure.
 *
 * A program can track multiple pens, but for simplicity here, this assumes any pen input we see was from one device.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class DrawingLinesApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Pen Drawing Lines", "1.0", "com.example.pen-drawing-lines");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/pen/drawing-lines", 640, 480, Sdlx::Window::Flags{}, window_,
                                              renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* we make a render target so we can draw lines to it and not have to record and redraw every pen stroke each
           frame. Instead rendering a frame for us is a single texture draw. */

        /* make sure the render target matches output size (for hidpi displays, etc) so drawing matches the pen's
           position on a tablet display. */
        int w, h;
        renderer_.getOutputSize(w, h);
        renderTarget_ = Sdlx::Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, Sdlx::Texture::Access::TARGET, w, h);
        if (!renderTarget_) {
            SDL_Log("Couldn't create render target: %s", SDL_GetError());
            return Result::FAILURE;
        }

        { /* just blank the render target to gray to start. The guard draws to the target until it goes out of scope. */
            Sdlx::Renderer::TargetGuard target(renderer_, renderTarget_);
            renderer_.setDrawColor(100, 100, 100, SDL_ALPHA_OPAQUE);
            renderer_.clear();
        }
        renderer_.setDrawBlendMode(Sdlx::BlendMode::BLEND);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        }

        /* There are several events that track the specific stages of pen activity, but we're only going to look for
           motion and pressure, for simplicity. */
        if (event.type() == Sdlx::Event::Type::PEN_MOTION) {
            /* you can check for when the pen is touching, but if pressure > 0.0f, it's definitely touching! */
            if (pressure_ > 0.0f) {
                if (previousTouchX_ >= 0.0f) { /* only draw if we're moving while touching */
                    /* draw with the alpha set to the pressure, so you effectively get a fainter line for lighter
                       presses. */
                    Sdlx::Renderer::TargetGuard target(renderer_, renderTarget_);
                    renderer_.setDrawColorFloat(0, 0, 0, pressure_);
                    renderer_.drawLine(previousTouchX_, previousTouchY_, event->pmotion.x, event->pmotion.y);
                }
                previousTouchX_ = event->pmotion.x;
                previousTouchY_ = event->pmotion.y;
            } else {
                previousTouchX_ = previousTouchY_ = -1.0f;
            }
        } else if (event.type() == Sdlx::Event::Type::PEN_AXIS) {
            if (event->paxis.axis == SDL_PEN_AXIS_PRESSURE) {
                pressure_ = event->paxis.value; /* remember new pressure for later draws. */
            } else if (event->paxis.axis == SDL_PEN_AXIS_XTILT) {
                tiltX_ = event->paxis.value;
            } else if (event->paxis.axis == SDL_PEN_AXIS_YTILT) {
                tiltY_ = event->paxis.value;
            }
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        char debugText[1024];

        /* the TargetGuards put the window back as the target, so this draws to the window. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.clear(); /* just in case. */
        renderer_.drawTexture(renderTarget_, nullptr, nullptr);
        std::snprintf(debugText, sizeof(debugText), "Tilt: %f %f", static_cast<double>(tiltX_),
                      static_cast<double>(tiltY_));
        renderer_.drawDebugText(0, 8, debugText);
        renderer_.present();
        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture renderTarget_;
    float pressure_ = 0.0f;
    float previousTouchX_ = -1.0f;
    float previousTouchY_ = -1.0f;
    float tiltX_ = 0.0f;
    float tiltY_ = 0.0f;
};

SDLX_APPLICATION_MAIN(DrawingLinesApp)
