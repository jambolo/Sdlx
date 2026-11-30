/*
 * This example code loads two .wav files, puts them in audio streams and binds them for playback, repeating both
 * sounds on loop. This shows several streams mixing into a single playback device.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <array>
#include <memory>
#include <string>

/* things that are playing sound (the audiostream itself, plus the original data, so we can refill to loop. */
struct Sound
{
    Sdlx::SdlPtr<Uint8[]> wavData;
    Uint32 wavDataLen = 0;
    Sdlx::AudioStream stream;
};

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO | SDL_INIT_AUDIO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::AudioDevice audioDevice;
    std::array<Sound, 2> sounds; /* destroyed before the device, so the streams are gone when it closes. */
};

static bool initSound(Sdlx::AudioDevice &audioDevice, char const *fname, Sound &sound)
{
    SDL_AudioSpec spec;

    /* Load the .wav files from wherever the app is being run from. */
    char const *basePath = SDL_GetBasePath();
    std::string wavPath = std::string(basePath ? basePath : "") + fname;
    sound.wavData = Sdlx::AudioStream::loadWAV(wavPath.c_str(), spec, sound.wavDataLen);
    if (!sound.wavData) {
        SDL_Log("Couldn't load .wav file: %s", SDL_GetError());
        return false;
    }

    /* Create an audio stream. Set the source format to the wav's format (what we'll input), leave the dest format
       nullptr here (it'll change to what the device wants once we bind it). */
    sound.stream = Sdlx::AudioStream(&spec, nullptr);
    if (!sound.stream) {
        SDL_Log("Couldn't create audio stream: %s", SDL_GetError());
        return false;
    }
    /* once bound, it'll start playing when there is data available! */
    if (!audioDevice.bind(sound.stream)) {
        SDL_Log("Failed to bind '%s' stream to device: %s", fname, SDL_GetError());
        return false;
    }
    return true; /* success! */
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Audio Multiple Streams", "1.0", "com.example.audio-multiple-streams");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/audio/multiple-streams", 640, 480, SDL_WINDOW_RESIZABLE,
                                          state->window, state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    /* open the default audio device in whatever format it prefers; our audio streams will adjust to it. */
    state->audioDevice = Sdlx::AudioDevice::open(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!state->audioDevice) {
        SDL_Log("Couldn't open audio device: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!initSound(state->audioDevice, "sample.wav", state->sounds[0])) {
        return SDL_APP_FAILURE;
    } else if (!initSound(state->audioDevice, "sword.wav", state->sounds[1])) {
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

    for (Sound &sound : state.sounds) {
        /* If less than a full copy of the audio is queued for playback, put another copy in there.
           This is overkill, but easy when lots of RAM is cheap. One could be more careful and
           queue less at a time, as long as the stream doesn't run dry.  */
        if (sound.stream.getQueued() < static_cast<int>(sound.wavDataLen)) {
            sound.stream.putData(sound.wavData.get(), static_cast<int>(sound.wavDataLen));
        }
    }

    /* just blank the screen. */
    state.renderer.setDrawColor(0, 0, 0, 255);
    state.renderer.clear();
    state.renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate); /* the streams, the device and the wav data are all released here. */
}
