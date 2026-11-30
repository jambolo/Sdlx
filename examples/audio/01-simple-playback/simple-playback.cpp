/*
 * This example code creates a simple audio stream for playing sound, and generates a sine wave sound effect for it to
 * play as time goes on. This is the simplest way to get up and running with procedural sound.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/AudioStream.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_AUDIO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::AudioStream stream;
    int currentSineSample = 0;
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Audio Simple Playback", "1.0", "com.example.audio-simple-playback");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* we don't _need_ a window for audio-only things but it's good policy to have one. */
    if (!Sdlx::Renderer::createWithWindow("examples/audio/simple-playback", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* We're just playing a single thing here, so we'll use the simplified option.
       We are always going to feed audio in as mono, float32 data at 8000Hz.
       The stream will convert it to whatever the hardware wants on the other side. */
    SDL_AudioSpec spec;
    spec.channels = 1;
    spec.format = SDL_AUDIO_F32;
    spec.freq = 8000;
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
       We're being lazy here, but if there's less than half a second queued, generate more.
       A sine wave is unchanging audio--easy to stream--but for video games, you'll want
       to generate significantly _less_ audio ahead of time! */
    const int minimumAudio = (8000 * sizeof(float)) / 2; /* 8000 float samples per second. Half of that. */
    if (state.stream.getQueued() < minimumAudio) {
        std::array<float, 512> samples; /* this will feed 512 samples each frame until we get to our maximum. */

        /* generate a 440Hz pure tone */
        for (float &sample : samples) {
            const int freq = 440;
            const float phase = state.currentSineSample * freq / 8000.0f;
            sample = std::sin(phase * 2 * SDL_PI_F);
            state.currentSineSample++;
        }

        /* wrapping around to avoid floating-point errors */
        state.currentSineSample %= 8000;

        /* feed the new data to the stream. It will queue at the end, and trickle out as the hardware needs more data. */
        state.stream.putData(samples.data(), static_cast<int>(sizeof(samples)));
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
