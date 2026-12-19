/*
 * This example code reads frames from a camera and draws it to the screen.
 *
 * This is a very simple approach that is often Good Enough. You can get fancier with this: multiple cameras,
 * front/back facing cameras on phones, color spaces, choosing formats and framerates...this just requests
 * _anything_ and goes with what it is handed.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Camera.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse (the texture, then the camera,
   renderer and window). */
class ReadAndDrawApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Camera Read and Draw", "1.0", "com.example.camera-read-and-draw");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::CAMERA);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/camera/read-and-draw", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }

        std::vector<SDL_CameraID> const devices = Sdlx::Camera::getAll();
        if (devices.empty()) {
            SDL_Log("Couldn't find any camera devices! Please connect a camera and try again.");
            return Result::FAILURE;
        }

        camera_ = Sdlx::Camera::open(devices[0]); // just take the first thing we see in any format it wants.
        if (!camera_) {
            SDL_Log("Couldn't open camera: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (event.type() == Sdlx::Event::Type::CAMERA_DEVICE_APPROVED) {
            SDL_Log("Camera use approved by user!");
        } else if (event.type() == Sdlx::Event::Type::CAMERA_DEVICE_DENIED) {
            SDL_Log("Camera use denied by user!");
            return Result::FAILURE;
        }
        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        /* The Frame gives the frame back to the camera when it goes out of scope. */
        Sdlx::Camera::Frame const cameraFrame = camera_.acquireFrame();

        if (cameraFrame) {
            Sdlx::Surface const frame = cameraFrame.surface();

            /* Some platforms (like Emscripten) don't know _what_ the camera offers until the user gives permission, so
               we build the texture and resize the window when we get a first frame from the camera. */
            if (!texture_) {
                window_.setSize(frame->w, frame->h); /* Resize the window to match */
                renderer_.setLogicalPresentation(frame->w, frame->h, Sdlx::Renderer::LogicalPresentation::LETTERBOX);
                texture_ =
                    Sdlx::Texture(renderer_, frame->format, Sdlx::Texture::Access::STREAMING, frame->w, frame->h);
            }

            if (texture_) {
                texture_.update(nullptr, frame->pixels, frame->pitch);
            }
        }

        renderer_.setDrawColor(0x99, 0x99, 0x99, SDL_ALPHA_OPAQUE);
        renderer_.clear();
        if (texture_) { /* draw the latest camera frame, if available. */
            renderer_.drawTexture(texture_, nullptr, nullptr);
        }
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Camera camera_;
    Sdlx::Texture texture_;
};

SDLX_APPLICATION_MAIN(ReadAndDrawApp)
