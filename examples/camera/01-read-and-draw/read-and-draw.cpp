/*
 * This example code reads frames from a camera and draws it to the screen.
 *
 * This is a very simple approach that is often Good Enough. You can get fancier with this: multiple cameras,
 * front/back facing cameras on phones, color spaces, choosing formats and framerates...this just requests
 * _anything_ and goes with what it is handed.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <memory>

/* Sdlx has no camera wrapper, so a small deleter keeps the SDL_Camera from leaking. */
struct CameraDeleter
{
    void operator()(SDL_Camera *camera) const { SDL_CloseCamera(camera); }
};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_CAMERA};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::unique_ptr<SDL_Camera, CameraDeleter> camera;
    Sdlx::Texture texture;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Camera Read and Draw", "1.0", "com.example.camera-read-and-draw");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/camera/read-and-draw", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    int devcount = 0;
    Sdlx::SdlPtr<SDL_CameraID> devices(SDL_GetCameras(&devcount));
    if (!devices) {
        SDL_Log("Couldn't enumerate camera devices: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    } else if (devcount == 0) {
        SDL_Log("Couldn't find any camera devices! Please connect a camera and try again.");
        return SDL_APP_FAILURE;
    }

    state->camera.reset(SDL_OpenCamera(devices.get()[0], nullptr)); // just take the first thing we see in any format it wants.
    if (!state->camera) {
        SDL_Log("Couldn't open camera: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *, SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    } else if (event->type == SDL_EVENT_CAMERA_DEVICE_APPROVED) {
        SDL_Log("Camera use approved by user!");
    } else if (event->type == SDL_EVENT_CAMERA_DEVICE_DENIED) {
        SDL_Log("Camera use denied by user!");
        return SDL_APP_FAILURE;
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    Uint64 timestampNS = 0;
    SDL_Surface *frame = SDL_AcquireCameraFrame(state.camera.get(), &timestampNS);

    if (frame) {
        /* Some platforms (like Emscripten) don't know _what_ the camera offers until the user gives permission, so we
           build the texture and resize the window when we get a first frame from the camera. */
        if (!state.texture) {
            state.window.setSize(frame->w, frame->h); /* Resize the window to match */
            renderer.setLogicalPresentation(frame->w, frame->h, SDL_LOGICAL_PRESENTATION_LETTERBOX);
            state.texture = Sdlx::Texture(renderer, frame->format, SDL_TEXTUREACCESS_STREAMING, frame->w, frame->h);
        }

        if (state.texture) {
            state.texture.update(nullptr, frame->pixels, frame->pitch);
        }

        SDL_ReleaseCameraFrame(state.camera.get(), frame);
    }

    renderer.setDrawColor(0x99, 0x99, 0x99, SDL_ALPHA_OPAQUE);
    renderer.clear();
    if (state.texture) { /* draw the latest camera frame, if available. */
        renderer.drawTexture(state.texture, nullptr, nullptr);
    }
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* closes the camera, then the texture, renderer and window. */
}
