/*
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Keyboard.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

/* The highest and lowest scancodes a monkey can hit */
constexpr SDL_Scancode MIN_MONKEY_SCANCODE = SDL_SCANCODE_A;
constexpr SDL_Scancode MAX_MONKEY_SCANCODE = SDL_SCANCODE_SLASH;

static char const *const DEFAULT_TEXT = "Jabberwocky, by Lewis Carroll\n"
                                        "\n"
                                        "'Twas brillig, and the slithy toves\n"
                                        "      Did gyre and gimble in the wabe:\n"
                                        "All mimsy were the borogoves,\n"
                                        "      And the mome raths outgrabe.\n"
                                        "\n"
                                        "\"Beware the Jabberwock, my son!\n"
                                        "      The jaws that bite, the claws that catch!\n"
                                        "Beware the Jubjub bird, and shun\n"
                                        "      The frumious Bandersnatch!\"\n"
                                        "\n"
                                        "He took his vorpal sword in hand;\n"
                                        "      Long time the manxome foe he sought-\n"
                                        "So rested he by the Tumtum tree\n"
                                        "      And stood awhile in thought.\n"
                                        "\n"
                                        "And, as in uffish thought he stood,\n"
                                        "      The Jabberwock, with eyes of flame,\n"
                                        "Came whiffling through the tulgey wood,\n"
                                        "      And burbled as it came!\n"
                                        "\n"
                                        "One, two! One, two! And through and through\n"
                                        "      The vorpal blade went snicker-snack!\n"
                                        "He left it dead, and with its head\n"
                                        "      He went galumphing back.\n"
                                        "\n"
                                        "\"And hast thou slain the Jabberwock?\n"
                                        "      Come to my arms, my beamish boy!\n"
                                        "O frabjous day! Callooh! Callay!\"\n"
                                        "      He chortled in his joy.\n"
                                        "\n"
                                        "'Twas brillig, and the slithy toves\n"
                                        "      Did gyre and gimble in the wabe:\n"
                                        "All mimsy were the borogoves,\n"
                                        "      And the mome raths outgrabe.\n";

using Line = std::vector<Uint32>; /* the characters of one line; its size is the length */

static void DisplayLine(Sdlx::Renderer &renderer, float x, float y, Line const &line) {
    /* Allocate maximum space potentially needed for this line */
    std::string utf8(line.size() * 4 + 1, '\0');
    char *spot = utf8.data();

    for (Uint32 ch : line) {
        spot = SDL_UCS4ToUTF8(ch, spot);
    }
    *spot = '\0';

    renderer.drawDebugText(x, y, utf8.c_str());
}

static bool CanMonkeyType(Uint32 ch) {
    SDL_Keymod modstate;
    SDL_Scancode scancode = Sdlx::Keyboard::getScancodeFromKey(ch, modstate);
    if (scancode < MIN_MONKEY_SCANCODE || scancode > MAX_MONKEY_SCANCODE) {
        return false;
    }
    /* Monkeys can hit the shift key, but nothing else */
    if ((modstate & ~SDL_KMOD_SHIFT) != 0) {
        return false;
    }
    return true;
}

static Uint32 MonkeyPlay() {
    int count = (MAX_MONKEY_SCANCODE - MIN_MONKEY_SCANCODE + 1);
    SDL_Scancode scancode = static_cast<SDL_Scancode>(MIN_MONKEY_SCANCODE + SDL_rand(count));
    SDL_Keymod modstate = (SDL_rand(2) ? SDL_KMOD_SHIFT : 0);

    return Sdlx::Keyboard::getKeyFromScancode(scancode, modstate, false);
}

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class InfiniteMonkeysApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &args) override {
        size_t arg = 1;

        Sdlx::Session::setAppMetadata("Infinite Monkeys", "1.0", "com.example.infinite-monkeys");

        video_ = Sdlx::Subsystem(SDL_INIT_VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/demo/infinite-monkeys", 640, 480, 0, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setVSync(1);

        if (arg < args.size() && args[arg] == "--monkeys") {
            ++arg;
            if (arg < args.size()) {
                monkeys_ = SDL_atoi(args[arg].c_str());
                ++arg;
            } else {
                SDL_Log("Usage: %s [--monkeys N] [file.txt]", args[0].c_str());
                return Result::FAILURE;
            }
        }

        if (arg < args.size()) {
            const char *file = args[arg].c_str();
            std::ifstream input(std::filesystem::u8path(file), std::ios::binary);
            if (!input) {
                SDL_Log("Couldn't open %s", file);
                return Result::FAILURE;
            }
            text_.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
        } else {
            text_ = DEFAULT_TEXT;
        }
        end_ = text_.c_str() + text_.size();
        progress_ = text_.c_str();

        SDL_GetCurrentTime(&startTime_);

        onWindowSizeChanged();

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs when a new event (mouse input, keypresses, etc) occurs. */
    Result event(Sdlx::Event const &event) override {
        switch (event.type()) {
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            onWindowSizeChanged();
            break;
        case SDL_EVENT_QUIT:
            return Result::SUCCESS; /* end the program, reporting success to the OS. */
        default:
            break;
        }
        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        Sdlx::Renderer &renderer = renderer_;
        Uint32 next_char = 0, ch;
        float x, y;
        SDL_Time now, elapsed;
        int hours, minutes, seconds;
        SDL_FRect rect;

        for (int monkey = 0; monkey < monkeys_; ++monkey) {
            if (next_char == 0) {
                next_char = getNextChar();
                if (!next_char) {
                    /* All done! */
                    break;
                }
            }

            ch = MonkeyPlay();
            if (ch == next_char) {
                addMonkeyChar(monkey, ch);
                next_char = 0;
            }
        }

        /* Clear the screen */
        renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer.clear();

        /* Show the text already decoded */
        renderer.setDrawColor(255, 255, 255, SDL_ALPHA_OPAQUE);
        x = 0.0f;
        y = 0.0f;
        if (!lines_.empty()) {
            int row_offset = row_ - rows_ + 1;
            if (row_offset < 0) {
                row_offset = 0;
            }
            for (int i = 0; i < rows_; ++i) {
                DisplayLine(renderer, x, y, lines_[static_cast<size_t>((row_offset + i) % rows_)]);
                y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
            }

            /* Show the caption */
            y = static_cast<float>((rows_ + 1) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
            if (progress_ == end_) {
                if (!endTime_) {
                    SDL_GetCurrentTime(&endTime_);
                }
                now = endTime_;
            } else {
                SDL_GetCurrentTime(&now);
            }
            elapsed = (now - startTime_);
            elapsed /= SDL_NS_PER_SECOND;
            seconds = static_cast<int>(elapsed % 60);
            elapsed /= 60;
            minutes = static_cast<int>(elapsed % 60);
            elapsed /= 60;
            hours = static_cast<int>(elapsed);
            renderer.drawDebugTextFormat(x, y, "Monkeys: %d - %dH:%dM:%dS", monkeys_, hours, minutes, seconds);
            y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

            /* Show the characters currently typed */
            DisplayLine(renderer, x, y, monkeyChars_);
            y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
        }

        /* Show the current progress */
        renderer.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE);
        rect.x = x;
        rect.y = y;
        rect.w = (static_cast<float>(progress_ - text_.c_str()) / static_cast<float>(end_ - text_.c_str())) *
                 static_cast<float>(cols_ * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
        rect.h = static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
        renderer.fillRect(&rect);

        renderer.present();

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    void onWindowSizeChanged() {
        int w, h;

        if (!renderer_.getCurrentOutputSize(w, h)) {
            return;
        }

        lines_.clear();
        monkeyChars_.clear();

        row_ = 0;
        rows_ = (h / SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE) - 4;
        cols_ = (w / SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
        if (rows_ > 0 && cols_ > 0) {
            lines_.assign(static_cast<size_t>(rows_), Line());
            for (Line &line : lines_) {
                line.reserve(static_cast<size_t>(cols_));
            }
            monkeyChars_.assign(static_cast<size_t>(cols_), ' ');
        }
    }

    void advanceRow() {
        ++row_;
        lines_[static_cast<size_t>(row_ % rows_)].clear();
    }

    void addMonkeyChar(int monkey, Uint32 ch) {
        if (monkey >= 0 && !monkeyChars_.empty()) {
            monkeyChars_[static_cast<size_t>(monkey % cols_)] = ch;
        }

        if (!lines_.empty()) {
            if (ch == '\n') {
                advanceRow();
            } else {
                Line &line = lines_[static_cast<size_t>(row_ % rows_)];
                line.push_back(ch);
                if (static_cast<int>(line.size()) == cols_) {
                    advanceRow();
                }
            }
        }

        SDL_StepUTF8(&progress_, nullptr);
    }

    Uint32 getNextChar() {
        Uint32 ch = 0;
        while (progress_ < end_) {
            const char *spot = progress_;
            ch = SDL_StepUTF8(&spot, nullptr);
            if (CanMonkeyType(ch)) {
                break;
            } else {
                /* This is a freebie, monkeys can't type this */
                addMonkeyChar(-1, ch);
            }
        }
        return ch;
    }

    Sdlx::Subsystem video_;
    /* We will use this renderer to draw into this window every frame. */
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    std::string text_;
    char const *end_ = nullptr;
    char const *progress_ = nullptr;
    SDL_Time startTime_ = 0;
    SDL_Time endTime_ = 0;
    int row_ = 0;
    int rows_ = 0;
    int cols_ = 0;
    std::vector<Line> lines_;
    Line monkeyChars_;
    int monkeys_ = 100;
};

SDLX_APPLICATION_MAIN(InfiniteMonkeysApp)
