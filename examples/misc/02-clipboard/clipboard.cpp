/*
 * This example code lets the user copy and paste with the system clipboard.
 *
 * This only handles text, but the Clipboard class supports other data types, too.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Clipboard.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

constexpr float CHAR_SIZE = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
constexpr char const *COPY_BUTTON_STR = "Click here to copy!";
constexpr char const *PASTE_BUTTON_STR = "Click here to paste!";

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed, the
   event handler below ends the program. */
class ClipboardApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Misc Clipboard", "1.0", "com.example.misc-clipboard");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/misc/clipboard", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(640, 480, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        calculateCurrentTimeString();

        /* set up the locations where we'll draw stuff. */
        currentTimeRect_ = {30, 10, 390, CHAR_SIZE + 10};

        copyButtonRect_.x = currentTimeRect_.x + currentTimeRect_.w + 30;
        copyButtonRect_.y = currentTimeRect_.y;
        copyButtonRect_.w = (CHAR_SIZE * static_cast<float>(std::strlen(COPY_BUTTON_STR))) + 10;
        copyButtonRect_.h = currentTimeRect_.h;

        pasteTextRect_.x = 10;
        pasteTextRect_.y = currentTimeRect_.y + currentTimeRect_.h + 10;
        pasteTextRect_.w = 620;
        pasteTextRect_.h = ((480 - pasteTextRect_.y) - copyButtonRect_.h) - 20;

        pasteButtonRect_.w = (CHAR_SIZE * static_cast<float>(std::strlen(PASTE_BUTTON_STR))) + 10;
        pasteButtonRect_.x = (640 - pasteButtonRect_.w) / 2.0f;
        pasteButtonRect_.y = pasteTextRect_.y + pasteTextRect_.h + 10;
        pasteButtonRect_.h = copyButtonRect_.h;

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        /* the event is read-only, so convert a copy of it to drawing coordinates. */
        Sdlx::Event converted = event;
        renderer_.convertEventToRenderCoordinates(converted);
        if (converted.type() == Sdlx::Event::Type::QUIT) {
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        } else if (converted.type() == Sdlx::Event::Type::MOUSE_BUTTON_DOWN) {
            if (converted->button.button == SDL_BUTTON_LEFT) {
                const SDL_FPoint p = {converted->button.x, converted->button.y};
                copyPressed_ = SDL_PointInRectFloat(&p, &copyButtonRect_);
                pastePressed_ = SDL_PointInRectFloat(&p, &pasteButtonRect_);
            }
        } else if (converted.type() == Sdlx::Event::Type::MOUSE_BUTTON_UP) {
            if (converted->button.button == SDL_BUTTON_LEFT) {
                const SDL_FPoint p = {converted->button.x, converted->button.y};
                if (copyPressed_ && SDL_PointInRectFloat(&p, &copyButtonRect_)) {
                    Sdlx::Clipboard::setText(currentTime_);
                } else if (pastePressed_ && SDL_PointInRectFloat(&p, &pasteButtonRect_)) {
                    pastedStr_ = Sdlx::Clipboard::getText();
                }
                copyPressed_ = pastePressed_ = false;
            }
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        calculateCurrentTimeString();

        renderer_.setDrawColor(0, 0, 0, 255); /* black */
        renderer_.clear();

        /* draw a frame around the current time. */
        renderer_.setDrawColor(0, 0, 255, 255);
        renderer_.fillRect(&currentTimeRect_);
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawRect(&currentTimeRect_);

        /* draw the current time inside the frame. */
        float const x = currentTimeRect_.x +
                        ((currentTimeRect_.w - (CHAR_SIZE * static_cast<float>(std::strlen(currentTime_)))) / 2.0f);
        float const y = currentTimeRect_.y + 5;
        renderer_.setDrawColor(255, 255, 0, 255);
        renderer_.drawDebugText(x, y, currentTime_);

        /* draw a frame for the "copy the current time to the clipboard" button. */
        if (copyPressed_) {
            renderer_.setDrawColor(0, 255, 0, 255);
        } else {
            renderer_.setDrawColor(255, 0, 0, 255);
        }
        renderer_.fillRect(&copyButtonRect_);
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawRect(&copyButtonRect_);

        /* draw the "copy this text" button string. */
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawDebugText(copyButtonRect_.x + 5, copyButtonRect_.y + 5, COPY_BUTTON_STR);

        /* draw a frame for the pasted text area. */
        renderer_.setDrawColor(0, 53, 25, 255);
        renderer_.fillRect(&pasteTextRect_);
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawRect(&pasteTextRect_);

        /* draw pasted text. */
        renderer_.setDrawColor(0, 219, 107, 255);
        renderPastedText();

        /* draw a frame for the "paste from the clipboard" button. */
        if (pastePressed_) {
            renderer_.setDrawColor(0, 255, 0, 255);
        } else {
            renderer_.setDrawColor(255, 0, 0, 255);
        }
        renderer_.fillRect(&pasteButtonRect_);
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawRect(&pasteButtonRect_);

        /* draw the "paste some text" button string. */
        renderer_.setDrawColor(255, 255, 255, 255);
        renderer_.drawDebugText(pasteButtonRect_.x + 5, pasteButtonRect_.y + 5, PASTE_BUTTON_STR);

        /* put the new rendering on the screen. */
        renderer_.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    void calculateCurrentTimeString() {
        std::time_t const now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm const *dt = std::localtime(&now);
        if (!dt) {
            std::snprintf(currentTime_, sizeof(currentTime_), "(Don't know the current time, sorry.)");
        } else {
            static char const *month[12] = {"January", "February", "March",     "April",   "May",      "June",
                                            "July",    "August",   "September", "October", "November", "December"};
            static char const *day[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
            std::snprintf(currentTime_, sizeof(currentTime_), "%s, %s %d, %d   %02d:%02d:%02d", day[dt->tm_wday],
                          month[dt->tm_mon], dt->tm_mday, dt->tm_year + 1900, dt->tm_hour, dt->tm_min, dt->tm_sec);
        }
    }

    void renderPastedText() {
        if (pastedStr_.empty()) {
            return;
        }

        float const x = pasteTextRect_.x + 5;
        float y = pasteTextRect_.y + 5;
        float const w = pasteTextRect_.w - 10;
        float const h = pasteTextRect_.h;
        std::size_t const maxCharsPerLine = static_cast<std::size_t>(w / CHAR_SIZE);

        /* this doesn't wordwrap, or deal with Unicode....this is just a simple example app! */
        auto drawLine = [&](std::string line) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            line.resize(std::min(line.size(), maxCharsPerLine));
            renderer_.drawDebugText(x, y, line.c_str());
        };

        std::string const &str = pastedStr_;
        std::size_t start = 0;
        std::size_t newline;
        while ((newline = str.find('\n', start)) != std::string::npos) {
            drawLine(str.substr(start, newline - start));
            start = newline + 1;
            y += (CHAR_SIZE + 2);
            if ((h - y) < CHAR_SIZE) {
                return; // no space for another line, stop here.
            }
        }

        /* last text after newline, if there's room. */
        if ((h - y) >= CHAR_SIZE) {
            drawLine(str.substr(start));
        }
    }

    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    SDL_FRect currentTimeRect_{};
    SDL_FRect copyButtonRect_{};
    SDL_FRect pasteTextRect_{};
    SDL_FRect pasteButtonRect_{};
    bool copyPressed_ = false;
    bool pastePressed_ = false;
    char currentTime_[64] = {};
    std::string pastedStr_;
};

SDLX_APPLICATION_MAIN(ClipboardApp)
