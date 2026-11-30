/*
 * This example code creates a simple audio stream for playing sound, and generates a sine wave sound effect for it to
 * play as time goes on. Unlike the previous example, this uses a callback to generate sound.
 *
 * This might be the path of least resistance if you're moving an SDL2 program's audio code to SDL3.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/AudioStream.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_AUDIO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::AudioStream stream;
    int currentSineSample = 0; /* only touched by the audio callback once the stream is running. */
};

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Simple Audio Playback Callback", "1.0",
                                  "com.example.audio-simple-playback-callback");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    /* we don't _need_ a window for audio-only things but it's good policy to have one. */
    if (!Sdlx::Renderer::createWithWindow("examples/audio/simple-playback-callback", 640, 480, SDL_WINDOW_RESIZABLE,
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

    /* this callback will be called (usually in a background thread) when the audio stream is consuming data.
       The state outlives the stream, which is destroyed (and its callback cleared) before the state's other members. */
    AppState *raw = state.get();
    auto feedTheAudioStreamMore = [raw](Sdlx::AudioStream &astream, int additionalAmount, int /*totalAmount*/) {
        /* totalAmount is how much data the audio stream is eating right now, additionalAmount is how much more it
           needs than what it currently has queued (which might be zero!). You can supply any amount of data here; it
           will take what it needs and use the extra later. If you don't give it enough, it will take everything and
           then feed silence to the hardware for the rest. Ideally, though, we always give it what it needs and no
           extra, so we aren't buffering more than necessary. */
        additionalAmount /= static_cast<int>(sizeof(float)); /* convert from bytes to samples */
        while (additionalAmount > 0) {
            std::array<float, 128> samples; /* this will feed 128 samples each iteration until we have enough. */
            const int total = std::min(additionalAmount, static_cast<int>(samples.size()));

            /* generate a 440Hz pure tone */
            for (int i = 0; i < total; i++) {
                const int freq = 440;
                const float phase = raw->currentSineSample * freq / 8000.0f;
                samples[i] = std::sin(phase * 2 * SDL_PI_F);
                raw->currentSineSample++;
            }

            /* wrapping around to avoid floating-point errors */
            raw->currentSineSample %= 8000;

            /* feed the new data to the stream. It will queue at the end, and trickle out as the hardware needs more
               data. */
            astream.putData(samples.data(), total * static_cast<int>(sizeof(float)));
            additionalAmount -= total; /* subtract what we've just fed the stream. */
        }
    };
    state->stream = Sdlx::AudioStream::openDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feedTheAudioStreamMore);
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
    auto &renderer = static_cast<AppState *>(appstate)->renderer;

    /* we're not doing anything with the renderer, so just blank it out. */
    renderer.clear();
    renderer.present();

    /* all the work of feeding the audio stream is happening in a callback in a background thread. */
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
