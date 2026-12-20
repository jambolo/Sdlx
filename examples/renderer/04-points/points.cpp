/*
 * This example creates a window and a renderer, and then draws some points to it every frame.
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
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

constexpr int NUM_POINTS = 500;
constexpr float MIN_PIXELS_PER_SECOND = 30.0f; /* move at least this much a second */
constexpr float MAX_PIXELS_PER_SECOND = 60.0f; /* move this much at most a second */

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class PointsApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Points", "1.0", "com.example.renderer-points");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/points", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* set up the data for a bunch of points_. */
        for (int i = 0; i < NUM_POINTS; ++i) {
            points_[i].x = SDL_randf() * static_cast<float>(WINDOW_WIDTH);
            points_[i].y = SDL_randf() * static_cast<float>(WINDOW_HEIGHT);
            pointSpeeds_[i] = MIN_PIXELS_PER_SECOND + (SDL_randf() * (MAX_PIXELS_PER_SECOND - MIN_PIXELS_PER_SECOND));
        }

        lastTime_ = std::chrono::steady_clock::now();

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        const float elapsed = std::chrono::duration<float>(now - lastTime_).count(); /* seconds since last iteration */

        /* let's move all our points a little for a new frame. */
        for (int i = 0; i < NUM_POINTS; ++i) {
            auto &point = points_[i];
            const float distance = elapsed * pointSpeeds_[i];
            point.x += distance;
            point.y += distance;
            if ((point.x >= WINDOW_WIDTH) || (point.y >= WINDOW_HEIGHT)) {
                /* off the screen; restart it elsewhere! */
                if (SDL_rand(2)) {
                    point.x = SDL_randf() * static_cast<float>(WINDOW_WIDTH);
                    point.y = 0.0f;
                } else {
                    point.x = 0.0f;
                    point.y = SDL_randf() * static_cast<float>(WINDOW_HEIGHT);
                }
                pointSpeeds_[i] =
                    MIN_PIXELS_PER_SECOND + (SDL_randf() * (MAX_PIXELS_PER_SECOND - MIN_PIXELS_PER_SECOND));
            }
        }

        lastTime_ = now;

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);       /* black, full alpha */
        renderer_.clear();                                       /* start with a blank canvas. */
        renderer_.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE); /* white, full alpha */
        renderer_.drawPoints(points_.data(), NUM_POINTS);        /* draw all the points! */

        /* You can also draw single points with drawPoint(), but it's
           cheaper (sometimes significantly so) to do them all at once. */

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    /* (track everything as parallel arrays, because we want to pass the point array to the renderer in one go.) */
    std::array<SDL_FPoint, NUM_POINTS> points_;
    std::array<float, NUM_POINTS> pointSpeeds_;
    std::chrono::steady_clock::time_point lastTime_;
};

SDLX_APPLICATION_MAIN(PointsApp)
