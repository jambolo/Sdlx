/*
 * This example code shows usage of file dialog.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Event.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <iterator>
#include <memory>
#include <vector>

static const SDL_FRect OPEN_FILE_RECT = {50, 50, 220, 140};
static const SDL_Rect IMAGE_RECT = {370, 290, 220, 140};

static const SDL_DialogFileFilter filters[] = {{"JPG images", "jpg;jpeg"}, {"PNG images", "png"}};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    char const *initialPath = nullptr;
};

/* This function runs when files are chosen (or dialog is canceled, or error happens). */
static void SDLCALL callback(void *userdata, char const *const *files, int)
{
    auto &state = *static_cast<AppState *>(userdata);
    if (files) {
        if (*files) {
            Sdlx::Surface surface = Sdlx::Surface::load(*files);
            if (surface) {
                Sdlx::Surface scaled = surface.scaled(IMAGE_RECT.w, IMAGE_RECT.h, SDL_SCALEMODE_LINEAR);
                if (scaled) {
                    Sdlx::Surface converted = scaled.converted(SDL_PIXELFORMAT_RGBA8888);
                    if (converted) {
                        state.texture.update(nullptr, converted.get()->pixels, converted.get()->pitch);
                    }
                }
            }
        }

        while (*files) {
            SDL_Log("'%s'", *files);
            files++;
        }
    } else {
        SDL_Log("Error: %s", SDL_GetError());
    }
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't initialize SDL!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/misc/dialog", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't create window/renderer!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    state->initialPath = SDL_GetUserFolder(SDL_FOLDER_HOME);
    if (!state->initialPath) {
        SDL_Log("Will not use an initial path, couldn't get the home directory path: %s", SDL_GetError());
    }

    state->texture =
        Sdlx::Texture(state->renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, IMAGE_RECT.w, IMAGE_RECT.h);
    if (!state->texture) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't create texture!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }
    std::vector<Uint32> const blank(static_cast<std::size_t>(IMAGE_RECT.w) * IMAGE_RECT.h);
    const SDL_Rect rect = {0, 0, IMAGE_RECT.w, IMAGE_RECT.h};
    state->texture.update(&rect, blank.data(), IMAGE_RECT.w * static_cast<int>(sizeof(Uint32)));

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }

    if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        const SDL_FPoint p = {event->button.x, event->button.y};
        Sdlx::Window w = Sdlx::Event(*event).getWindow();
        if (SDL_PointInRectFloat(&p, &OPEN_FILE_RECT)) {
            SDL_ShowOpenFileDialog(callback, &state, w.get(), filters, static_cast<int>(std::size(filters)),
                                   state.initialPath, true);
        }
    }

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;

    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.clear();

    renderer.setDrawColor(255, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.fillRect(&OPEN_FILE_RECT);

    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.drawDebugText(OPEN_FILE_RECT.x + 5, OPEN_FILE_RECT.y + OPEN_FILE_RECT.h / 2, "Open File...");

    SDL_FRect rect;
    SDL_RectToFRect(&IMAGE_RECT, &rect);
    renderer.drawTexture(state.texture, nullptr, &rect);

    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
