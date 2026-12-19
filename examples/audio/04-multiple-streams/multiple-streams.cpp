/*
 * This example code loads two .wav files, puts them in audio streams and binds them for playback, repeating both
 * sounds on loop. This shows several streams mixing into a single playback device.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

/* things that are playing sound (the audiostream itself, plus the original data, so we can refill to loop. */
struct Sound {
    Sdlx::SdlPtr<std::uint8_t[]> wavData;
    std::uint32_t wavDataLen = 0;
    Sdlx::AudioStream stream;
};

static bool initSound(Sdlx::AudioDevice &audioDevice, char const *fname, Sound &sound) {
    SDL_AudioSpec spec;

    /* Load the .wav files from wherever the app is being run from. */
    std::string const wavPath = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + fname;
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

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class MultipleStreamsApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Audio Multiple Streams", "1.0", "com.example.audio-multiple-streams");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::AUDIO);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/audio/multiple-streams", 640, 480,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* open the default audio device in whatever format it prefers; our audio streams will adjust to it. */
        audioDevice_ = Sdlx::AudioDevice::open(Sdlx::AudioDevice::DEFAULT_PLAYBACK, nullptr);
        if (!audioDevice_) {
            SDL_Log("Couldn't open audio device: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!initSound(audioDevice_, "sample.wav", sounds_[0])) {
            return Result::FAILURE;
        } else if (!initSound(audioDevice_, "sword.wav", sounds_[1])) {
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        for (Sound &sound : sounds_) {
            /* If less than a full copy of the audio is queued for playback, put another copy in there.
               This is overkill, but easy when lots of RAM is cheap. One could be more careful and
               queue less at a time, as long as the stream doesn't run dry.  */
            if (sound.stream.getQueued() < static_cast<int>(sound.wavDataLen)) {
                sound.stream.putData(sound.wavData.get(), static_cast<int>(sound.wavDataLen));
            }
        }

        /* just blank the screen. */
        renderer_.setDrawColor(0, 0, 0, 255);
        renderer_.clear();
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::AudioDevice audioDevice_;
    std::array<Sound, 2> sounds_; /* destroyed before the device, so the streams are gone when it closes. */
};

SDLX_APPLICATION_MAIN(MultipleStreamsApp)
