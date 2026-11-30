/*
 * This example creates a window and a renderer, and draws a rotating texture to it, reads back the rendered pixels,
 * converts them to black and white, and then draws the converted image to a corner of the screen.
 *
 * This isn't necessarily an efficient thing to do--in real life one might want to do this sort of thing with a render
 * target--but it's just a visual example of how to use Renderer::readPixels().
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <memory>
#include <string>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Texture texture;
    int textureWidth = 0;
    int textureHeight = 0;
    Sdlx::Texture convertedTexture;
    int convertedTextureWidth = 0;
    int convertedTextureHeight = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Renderer Read Pixels", "1.0", "com.example.renderer-read-pixels");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/renderer/read-pixels", WINDOW_WIDTH, WINDOW_HEIGHT,
                                          SDL_WINDOW_RESIZABLE, state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D engines refer to these
       as "sprites." We'll do a static texture (upload once, draw many times) with data from a bitmap file. */
    char const *basePath = SDL_GetBasePath();
    std::string pngPath = std::string(basePath ? basePath : "") + "sample.png";
    Sdlx::Surface surface = Sdlx::Surface::load(pngPath.c_str());
    if (!surface) {
        SDL_Log("Couldn't load bitmap: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->textureWidth = surface->w;
    state->textureHeight = surface->h;

    state->texture = Sdlx::Texture(state->renderer, surface);
    if (!state->texture) {
        SDL_Log("Couldn't create static texture: %s", SDL_GetError());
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
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;
    const Uint64 now = SDL_GetTicks();

    /* we'll have a texture rotate around over 2 seconds (2000 milliseconds). 360 degrees in a circle! */
    const float rotation = (static_cast<float>(static_cast<int>(now % 2000)) / 2000.0f) * 360.0f;

    /* as you can see from this, rendering draws over whatever was drawn before it. */
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
    renderer.clear();                                 /* start with a blank canvas. */

    /* Center this one, and draw it with some rotation so it spins! */
    SDL_FRect dstRect{static_cast<float>(WINDOW_WIDTH - state.textureWidth) / 2.0f,
                      static_cast<float>(WINDOW_HEIGHT - state.textureHeight) / 2.0f,
                      static_cast<float>(state.textureWidth), static_cast<float>(state.textureHeight)};
    /* rotate it around the center of the texture; you can rotate it from a different point, too! */
    SDL_FPoint center{state.textureWidth / 2.0f, state.textureHeight / 2.0f};
    renderer.drawTextureRotated(state.texture, nullptr, &dstRect, rotation, &center, SDL_FLIP_NONE);

    /* this next whole thing is _super_ expensive. Seriously, don't do this in real life. */

    /* Download the pixels of what has just been rendered. This has to wait for the GPU to finish rendering it and
       everything before it, and then make an expensive copy from the GPU to system RAM! */
    Sdlx::Surface surface = renderer.readPixels();

    /* This is also expensive, but easier: convert the pixels to a format we want. */
    if (surface && (surface->format != SDL_PIXELFORMAT_RGBA8888) && (surface->format != SDL_PIXELFORMAT_BGRA8888)) {
        surface = surface.converted(SDL_PIXELFORMAT_RGBA8888);
    }

    if (surface) {
        /* Rebuild convertedTexture if the dimensions have changed (window resized, etc). */
        if ((surface->w != state.convertedTextureWidth) || (surface->h != state.convertedTextureHeight)) {
            state.convertedTexture =
                Sdlx::Texture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, surface->w, surface->h);
            if (!state.convertedTexture) {
                SDL_Log("Couldn't (re)create conversion texture: %s", SDL_GetError());
                return SDL_APP_FAILURE;
            }
            state.convertedTextureWidth = surface->w;
            state.convertedTextureHeight = surface->h;
        }

        /* Turn each pixel into either black or white. This is a lousy technique but it works here. In real life,
           something like Floyd-Steinberg dithering might work better:
           https://en.wikipedia.org/wiki/Floyd%E2%80%93Steinberg_dithering*/
        for (int y = 0; y < surface->h; y++) {
            auto *pixels = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(surface->pixels) + (y * surface->pitch));
            for (int x = 0; x < surface->w; x++) {
                auto *p = reinterpret_cast<Uint8 *>(&pixels[x]);
                const Uint32 average = (static_cast<Uint32>(p[1]) + static_cast<Uint32>(p[2]) + static_cast<Uint32>(p[3])) / 3;
                if (average == 0) {
                    p[0] = p[3] = 0xFF; /* make pure black pixels red. */
                    p[1] = p[2] = 0;
                } else {
                    p[1] = p[2] = p[3] = (average > 50) ? 0xFF : 0x00; /* make everything else either black or white. */
                }
            }
        }

        /* upload the processed pixels back into a texture. */
        state.convertedTexture.update(nullptr, surface->pixels, surface->pitch);

        /* draw the texture to the top-left of the screen. */
        dstRect = {0.0f, 0.0f, static_cast<float>(WINDOW_WIDTH) / 4.0f, static_cast<float>(WINDOW_HEIGHT) / 4.0f};
        renderer.drawTexture(state.convertedTexture, nullptr, &dstRect);
    }

    renderer.present(); /* put it all on the screen! */

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the wrappers clean up the textures, renderer, window and SDL. */
}
