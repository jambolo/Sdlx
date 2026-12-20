/*
 * This example code creates a simple audio stream for playing sound, and generates a sine wave sound effect for it to
 * play as time goes on. Unlike the previous example, this uses a callback to generate sound.
 *
 * This might be the path of least resistance if you're moving an SDL2 program's audio code to SDL3.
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

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class SimplePlaybackCallbackApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Simple Audio Playback Callback", "1.0",
                                      "com.example.audio-simple-playback-callback");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::AUDIO);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* we don't _need_ a window for audio-only things but it's good policy to have one. */
        if (!Sdlx::Renderer::createWithWindow("examples/audio/simple-playback-callback", 640, 480,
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

        /* this callback will be called (usually in a background thread) when the audio stream is consuming data.
           The application outlives the stream, which is destroyed (and its callback cleared) before the
           application's other members. */
        auto feedTheAudioStreamMore = [this](Sdlx::AudioStream &astream, int additionalAmount, int /*totalAmount*/) {
            /* totalAmount is how much data the audio stream is eating right now, additionalAmount is how much more it
               needs than what it currently has queued (which might be zero!). You can supply any amount of data
               here; it will take what it needs and use the extra later. If you don't give it enough, it will take
               everything and then feed silence to the hardware for the rest. Ideally, though, we always give it what
               it needs and no extra, so we aren't buffering more than necessary. */
            additionalAmount /= static_cast<int>(sizeof(float)); /* convert from bytes to samples */
            while (additionalAmount > 0) {
                std::array<float, 128> samples; /* this will feed 128 samples each iteration until we have enough. */
                const int total = std::min(additionalAmount, static_cast<int>(samples.size()));

                /* generate a 440Hz pure tone */
                for (int i = 0; i < total; i++) {
                    const int freq = 440;
                    const float phase = currentSineSample_ * freq / 8000.0f;
                    samples[i] = std::sin(phase * 2 * SDL_PI_F);
                    currentSineSample_++;
                }

                /* wrapping around to avoid floating-point errors */
                currentSineSample_ %= 8000;

                /* feed the new data to the stream. It will queue at the end, and trickle out as the hardware needs
                   more data. */
                astream.putData(samples.data(), total * static_cast<int>(sizeof(float)));
                additionalAmount -= total; /* subtract what we've just fed the stream. */
            }
        };
        stream_ = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &spec, feedTheAudioStreamMore);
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
        /* we're not doing anything with the renderer, so just blank it out. */
        renderer_.clear();
        renderer_.present();

        /* all the work of feeding the audio stream is happening in a callback in a background thread. */
        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    int currentSineSample_ = 0; /* only touched by the audio callback once the stream is running. */
    Sdlx::AudioStream stream_;  /* declared last, so it is destroyed first and its callback stops before the rest */
};

SDLX_APPLICATION_MAIN(SimplePlaybackCallbackApp)
