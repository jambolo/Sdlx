/*
 * This example code loads a bitmap with asynchronous i/o and renders it.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/AsyncIO.h>
#include <Sdlx/Filesystem.h>
#include <Sdlx/MessageDialog.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <any>
#include <array>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

constexpr int TOTAL_TEXTURES = 4;
static char const *const pngs[TOTAL_TEXTURES] = {"sample.png", "gamepad_front.png", "speaker.png", "icon2x.png"};
static const SDL_FRect textureRects[TOTAL_TEXTURES] = {
    {116, 156, 408, 167}, {20, 200, 96, 60}, {525, 180, 96, 96}, {288, 375, 64, 64}};

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class LoadBitmapsApp : public Sdlx::Application
{
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override
    {
        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_) {
            Sdlx::MessageDialog::showSimple(SDL_MESSAGEBOX_ERROR, "Couldn't initialize SDL!", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/asyncio/load-bitmaps", 640, 480, SDL_WINDOW_RESIZABLE, window_,
                                              renderer_)) {
            Sdlx::MessageDialog::showSimple(SDL_MESSAGEBOX_ERROR, "Couldn't create window/renderer!", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

        queue_ = Sdlx::AsyncIOQueue::create();
        if (!queue_) {
            Sdlx::MessageDialog::showSimple(SDL_MESSAGEBOX_ERROR, "Couldn't create async i/o queue!", SDL_GetError());
            return Result::FAILURE;
        }

        /* Load some .png files asynchronously from wherever the app is being run from, put them in the same queue. */
        std::string const basePath = Sdlx::Filesystem::getBasePath();
        for (std::size_t i = 0; i < TOTAL_TEXTURES; i++) {
            std::string const path = basePath + pngs[i]; /* the full file path */
            /* you _should_ check for failure, but we'll just go on without files here. */
            /* attach the index as app-specific data, so we can see it later. */
            Sdlx::loadFileAsync(path.c_str(), queue_, i);
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override
    {
        /* a .png file load has finished? The outcome owns the loaded data and frees it when it goes away. */
        if (std::optional<Sdlx::AsyncIOOutcome> outcome = queue_.getResult()) {
            if (outcome->result == SDL_ASYNCIO_COMPLETE) {
                /* this might be _any_ of the pngs; they might finish loading in any order. The index we attached to
                   the load tells us which one. */
                std::size_t const *index = std::any_cast<std::size_t>(&outcome->userValue);
                if (index && *index < TOTAL_TEXTURES) { /* (just in case.) */
                    /* the renderer is not multithreaded, so create the texture here once the data loads. */
                    std::istringstream stream(std::string(reinterpret_cast<char const *>(outcome->data.get()),
                                                          static_cast<std::size_t>(outcome->bytesTransferred)),
                                              std::ios::binary);
                    Sdlx::Surface surface = Sdlx::Surface::load(stream);
                    textures_[*index] = Sdlx::Texture(renderer_, surface);
                    if (!textures_[*index]) {
                        Sdlx::MessageDialog::showSimple(SDL_MESSAGEBOX_ERROR, "Couldn't create texture!",
                                                        SDL_GetError());
                        return Result::FAILURE;
                    }
                }
            }
        }

        renderer_.setDrawColor(0, 0, 0, 255);
        renderer_.clear();

        for (std::size_t i = 0; i < textures_.size(); i++) {
            if (textures_[i]) {
                renderer_.drawTexture(textures_[i], nullptr, &textureRects[i]);
            }
        }

        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::array<Sdlx::Texture, TOTAL_TEXTURES> textures_;
    Sdlx::AsyncIOQueue queue_;
};

SDLX_APPLICATION_MAIN(LoadBitmapsApp)
