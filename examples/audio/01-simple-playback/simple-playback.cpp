/*
 * This example code creates a simple audio stream for playing sound, and generates a sine wave sound effect for it to
 * play as time goes on. This is the simplest way to get up and running with procedural sound.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <cmath>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class SimplePlaybackApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Audio Simple Playback", "1.0", "com.example.audio-simple-playback");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::AUDIO);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* we don't _need_ a window for audio-only things but it's good policy to have one. */
        if (!Sdlx::Renderer::createWithWindow("examples/audio/simple-playback", 640, 480,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* We're just playing a single thing here, so we'll use the simplified option.
           We are always going to feed audio in as mono, float32 data at 8000Hz.
           The stream will convert it to whatever the hardware wants on the other side. */
        SDL_AudioSpec spec;
        spec.channels = 1;
        spec.format = SDL_AUDIO_F32;
        spec.freq = 8000;
        stream_ = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &spec);
        if (!stream_) {
            SDL_Log("Couldn't create audio stream: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* openDevice starts the device paused. You have to tell it to start! */
        stream_.resumeDevice();

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        /* see if we need to feed the audio stream more data yet.
           We're being lazy here, but if there's less than half a second queued, generate more.
           A sine wave is unchanging audio--easy to stream--but for video games, you'll want
           to generate significantly _less_ audio ahead of time! */
        const int minimumAudio = (8000 * sizeof(float)) / 2; /* 8000 float samples per second. Half of that. */
        if (stream_.getQueued() < minimumAudio) {
            std::array<float, 512> samples; /* this will feed 512 samples each frame until we get to our maximum. */

            /* generate a 440Hz pure tone */
            for (float &sample : samples) {
                const int freq = 440;
                const float phase = currentSineSample_ * freq / 8000.0f;
                sample = std::sin(phase * 2 * SDL_PI_F);
                currentSineSample_++;
            }

            /* wrapping around to avoid floating-point errors */
            currentSineSample_ %= 8000;

            /* feed the new data to the stream. It will queue at the end, and trickle out as the hardware needs more
               data. */
            stream_.putData(samples.data(), static_cast<int>(sizeof(samples)));
        }

        /* we're not doing anything with the renderer, so just blank it out. */
        renderer_.clear();
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::AudioStream stream_;
    int currentSineSample_ = 0;
};

SDLX_APPLICATION_MAIN(SimplePlaybackApp)
