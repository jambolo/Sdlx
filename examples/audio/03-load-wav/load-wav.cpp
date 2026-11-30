/*
 * This example code creates a simple audio stream for playing sound, and loads a .wav file that is pushed through the
 * stream in a loop.
 *
 * This code is public domain. Feel free to use it for any purpose!
 *
 * The .wav file is a sample from Will Provost's song, The Living Proof, used with permission.
 *
 *    From the album The Living Proof
 *    Publisher: 5 Guys Named Will
 *    Copyright 1996 Will Provost
 *    https://itunes.apple.com/us/album/the-living-proof/id4153978
 *    https://www.amazon.com/The-Living-Proof-Will-Provost/dp/B00004R8RH
 *    https://music.amazon.com/albums/B0G39SYDX1
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/AudioStream.h>
#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <memory>
#include <string>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_AUDIO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::AudioStream stream;
    Sdlx::SdlPtr<Uint8[]> wavData; /* freed by the wrapper, so there is nothing to do at shutdown. */
    Uint32 wavDataLen = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Audio Load Wave", "1.0", "com.example.audio-load-wav");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* we don't _need_ a window for audio-only things but it's good policy to have one. */
    if (!Sdlx::Renderer::createWithWindow("examples/audio/load-wav", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* Load the .wav file from wherever the app is being run from. */
    SDL_AudioSpec spec;
    char const *basePath = SDL_GetBasePath();
    std::string wavPath = std::string(basePath ? basePath : "") + "sample.wav";
    state->wavData = Sdlx::AudioStream::loadWAV(wavPath.c_str(), spec, state->wavDataLen);
    if (!state->wavData) {
        SDL_Log("Couldn't load .wav file: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* Create our audio stream in the same format as the .wav file. It'll convert to what the audio hardware wants. */
    state->stream = Sdlx::AudioStream::openDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!state->stream) {
        SDL_Log("Couldn't create audio stream: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* openDevice starts the device paused. You have to tell it to start! */
    state->stream.resumeDevice();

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

    /* see if we need to feed the audio stream more data yet.
       We're being lazy here, but if there's less than the entire wav file left to play,
       just shove a whole copy of it into the queue, so we always have _tons_ of
       data queued for playback. */
    if (state.stream.getQueued() < static_cast<int>(state.wavDataLen)) {
        /* feed more data to the stream. It will queue at the end, and trickle out as the hardware needs more data. */
        state.stream.putData(state.wavData.get(), static_cast<int>(state.wavDataLen));
    }

    /* we're not doing anything with the renderer, so just blank it out. */
    state.renderer.clear();
    state.renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
