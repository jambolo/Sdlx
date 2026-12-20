/*
 * This example code reports the currently selected locales.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class LocaleApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Misc Locale", "1.0", "com.example.misc-locale");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/misc/locale", 640, 480, Sdlx::Window::Flags::RESIZABLE, window_,
                                              renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        constexpr float CHAR_SIZE = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
        const SDL_FRect frame = {0, 0, 640, 480};
        char msg[128] = {};

        renderer_.setDrawColor(0, 0, 0, 255);
        renderer_.clear();

        int count = 0;
        /* SDL_GetPreferredLocales returns one allocation that the caller frees. */
        Sdlx::SdlPtr<SDL_Locale *> locales(SDL_GetPreferredLocales(&count));
        if (!locales) {
            float const x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
            float const y = frame.y;
            renderer_.setDrawColor(255, 255, 255, 255);
            renderer_.drawDebugText(x, y, msg);
        } else {
            std::snprintf(msg, sizeof(msg), "Locales, in order of preference (%d total):", count);

            float x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
            float y = frame.y;
            renderer_.setDrawColor(255, 255, 255, 255);
            renderer_.drawDebugText(x, y, msg);

            for (int i = 0; locales.get()[i]; ++i) {
                SDL_Locale const *l = locales.get()[i];
                char const *c = l->country;

                std::snprintf(msg, sizeof(msg), " - %s%s%s", l->language, c ? "_" : "", c ? c : "");

                x = frame.x + ((frame.w - (CHAR_SIZE * static_cast<float>(std::strlen(msg)))) / 2.0f);
                y = frame.y + ((CHAR_SIZE * 2) * static_cast<float>(i + 1));
                renderer_.setDrawColor(255, 255, 255, 255);
                renderer_.drawDebugText(x, y, msg);
            }
        }

        /* put the new rendering on the screen. */
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
};

SDLX_APPLICATION_MAIN(LocaleApp)
