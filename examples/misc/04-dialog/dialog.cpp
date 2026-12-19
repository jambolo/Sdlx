/*
 * This example code shows usage of file dialog.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/FileDialog.h>
#include <Sdlx/MessageDialog.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <cstdint>
#include <string>
#include <vector>

static const SDL_FRect OPEN_FILE_RECT = {50, 50, 220, 140};
static const SDL_Rect IMAGE_RECT = {370, 290, 220, 140};

static const std::vector<Sdlx::FileDialog::Filter> filters = {{"JPG images", "jpg;jpeg"}, {"PNG images", "png"}};

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed, the
   event handler below ends the program. The file dialog's callback captures the application, which outlives it. */
class DialogApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            Sdlx::MessageDialog::showSimple(Sdlx::MessageDialog::Flags::ERROR_ICON, "Couldn't initialize SDL!",
                                            SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/misc/dialog", 640, 480, Sdlx::Window::Flags::RESIZABLE, window_,
                                              renderer_)) {
            Sdlx::MessageDialog::showSimple(Sdlx::MessageDialog::Flags::ERROR_ICON, "Couldn't create window/renderer!",
                                            SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        initialPath_ = SDL_GetUserFolder(SDL_FOLDER_HOME) ? SDL_GetUserFolder(SDL_FOLDER_HOME) : "";
        if (initialPath_.empty()) {
            SDL_Log("Will not use an initial path, couldn't get the home directory path: %s", SDL_GetError());
        }

        texture_ = Sdlx::Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, Sdlx::Texture::Access::STATIC, IMAGE_RECT.w,
                                 IMAGE_RECT.h);
        if (!texture_) {
            Sdlx::MessageDialog::showSimple(Sdlx::MessageDialog::Flags::ERROR_ICON, "Couldn't create texture!",
                                            SDL_GetError());
            return Result::FAILURE;
        }
        std::vector<std::uint32_t> const blank(static_cast<std::size_t>(IMAGE_RECT.w) * IMAGE_RECT.h);
        const SDL_Rect rect = {0, 0, IMAGE_RECT.w, IMAGE_RECT.h};
        texture_.update(&rect, blank.data(), IMAGE_RECT.w * static_cast<int>(sizeof(std::uint32_t)));

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        if (event.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        }

        if (event.type() == Sdlx::Event::Type::MOUSE_BUTTON_UP) {
            const SDL_FPoint p = {event->button.x, event->button.y};
            if (SDL_PointInRectFloat(&p, &OPEN_FILE_RECT)) {
                /* FileDialog keeps the filters and the callable alive until the dialog is done. */
                Sdlx::FileDialog::openFile(
                    window_, [this](Sdlx::FileDialog::Result result) { onFilesChosen(result); }, filters, initialPath_,
                    true);
            }
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.clear();

        renderer_.setDrawColor(255, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.fillRect(&OPEN_FILE_RECT);

        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.drawDebugText(OPEN_FILE_RECT.x + 5, OPEN_FILE_RECT.y + OPEN_FILE_RECT.h / 2, "Open File...");

        SDL_FRect rect;
        SDL_RectToFRect(&IMAGE_RECT, &rect);
        renderer_.drawTexture(texture_, nullptr, &rect);

        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    /* This function runs when files are chosen (or dialog is canceled, or error happens). */
    void onFilesChosen(Sdlx::FileDialog::Result const &result) {
        if (result.status != Sdlx::FileDialog::Status::FAILED) {
            if (!result.paths.empty()) {
                Sdlx::Surface surface = Sdlx::Surface::load(result.paths.front().c_str());
                if (surface) {
                    Sdlx::Surface scaled = surface.scaled(IMAGE_RECT.w, IMAGE_RECT.h, Sdlx::ScaleMode::LINEAR);
                    if (scaled) {
                        Sdlx::Surface converted = scaled.converted(SDL_PIXELFORMAT_RGBA8888);
                        if (converted) {
                            texture_.update(nullptr, converted.get()->pixels, converted.get()->pitch);
                        }
                    }
                }
            }

            for (std::string const &path : result.paths) {
                SDL_Log("'%s'", path.c_str());
            }
        } else {
            SDL_Log("Error: %s", SDL_GetError());
        }
    }

    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    std::string initialPath_;
};

SDLX_APPLICATION_MAIN(DialogApp)
