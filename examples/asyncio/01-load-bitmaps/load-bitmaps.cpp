/*
 * This example code loads a bitmap with asynchronous i/o and renders it.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/IOStream.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <memory>
#include <string>

constexpr int TOTAL_TEXTURES = 4;
static char const *const pngs[TOTAL_TEXTURES] = {"sample.png", "gamepad_front.png", "speaker.png", "icon2x.png"};
static const SDL_FRect textureRects[TOTAL_TEXTURES] = {
    {116, 156, 408, 167}, {20, 200, 96, 60}, {525, 180, 96, 96}, {288, 375, 64, 64}};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::array<Sdlx::Texture, TOTAL_TEXTURES> textures;
    SDL_AsyncIOQueue *queue = nullptr; /* Sdlx has no async i/o wrapper. */

    ~AppState() { SDL_DestroyAsyncIOQueue(queue); }
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't initialize SDL!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/asyncio/load-bitmaps", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't create window/renderer!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    state->queue = SDL_CreateAsyncIOQueue();
    if (!state->queue) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't create async i/o queue!", SDL_GetError(), nullptr);
        return SDL_APP_FAILURE;
    }

    /* Load some .png files asynchronously from wherever the app is being run from, put them in the same queue. */
    char const *basePath = SDL_GetBasePath();
    for (char const *png : pngs) {
        std::string path = std::string(basePath ? basePath : "") + png; /* the full file path */
        /* you _should_ check for failure, but we'll just go on without files here. */
        /* attach the filename as app-specific data, so we can see it later. */
        SDL_LoadFileAsync(path.c_str(), state->queue, const_cast<char *>(png));
    }

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *, SDL_Event *event)
{
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    }

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    SDL_AsyncIOOutcome outcome;

    if (SDL_GetAsyncIOResult(state.queue, &outcome)) { /* a .png file load has finished? */
        if (outcome.result == SDL_ASYNCIO_COMPLETE) {
            /* this might be _any_ of the pngs; they might finish loading in any order. */
            int i;
            for (i = 0; i < TOTAL_TEXTURES; i++) {
                /* this doesn't need a strcmp because we gave the pointer from this array to SDL_LoadFileAsync */
                if (outcome.userdata == pngs[i]) {
                    break;
                }
            }

            if (i < TOTAL_TEXTURES) { /* (just in case.) */
                /* the renderer is not multithreaded, so create the texture here once the data loads. */
                Sdlx::Surface surface = Sdlx::Surface::load(
                    Sdlx::IOStream::fromConstMemory(outcome.buffer, static_cast<std::size_t>(outcome.bytes_transferred)));
                state.textures[static_cast<std::size_t>(i)] = Sdlx::Texture(renderer, surface);
                if (!state.textures[static_cast<std::size_t>(i)]) {
                    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Couldn't create texture!", SDL_GetError(),
                                             nullptr);
                    SDL_free(outcome.buffer);
                    return SDL_APP_FAILURE;
                }
            }
        }
        SDL_free(outcome.buffer);
    }

    renderer.setDrawColor(0, 0, 0, 255);
    renderer.clear();

    for (std::size_t i = 0; i < state.textures.size(); i++) {
        if (state.textures[i]) {
            renderer.drawTexture(state.textures[i], nullptr, &textureRects[i]);
        }
    }

    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
