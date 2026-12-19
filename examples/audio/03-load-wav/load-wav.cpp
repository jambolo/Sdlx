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

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <cstdint>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class LoadWavApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Audio Load Wave", "1.0", "com.example.audio-load-wav");

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::AUDIO);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* we don't _need_ a window for audio-only things but it's good policy to have one. */
        if (!Sdlx::Renderer::createWithWindow("examples/audio/load-wav", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* Load the .wav file from wherever the app is being run from. */
        SDL_AudioSpec spec;
        std::string const wavPath = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "sample.wav";
        wavData_ = Sdlx::AudioStream::loadWAV(wavPath.c_str(), spec, wavDataLen_);
        if (!wavData_) {
            SDL_Log("Couldn't load .wav file: %s", SDL_GetError());
            return Result::FAILURE;
        }

        /* Create our audio stream in the same format as the .wav file. It'll convert to what the audio hardware
           wants. */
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
           We're being lazy here, but if there's less than the entire wav file left to play,
           just shove a whole copy of it into the queue, so we always have _tons_ of
           data queued for playback. */
        if (stream_.getQueued() < static_cast<int>(wavDataLen_)) {
            /* feed more data to the stream. It will queue at the end, and trickle out as the hardware needs more
               data. */
            stream_.putData(wavData_.get(), static_cast<int>(wavDataLen_));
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
    Sdlx::SdlPtr<std::uint8_t[]> wavData_; /* freed when the application is destroyed. */
    std::uint32_t wavDataLen_ = 0;
};

SDLX_APPLICATION_MAIN(LoadWavApp)
