/*
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Keyboard.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

/* The highest and lowest scancodes a monkey can hit */
constexpr Sdlx::Keyboard::Scancode MIN_MONKEY_SCANCODE = Sdlx::Keyboard::Scancode::A;
constexpr Sdlx::Keyboard::Scancode MAX_MONKEY_SCANCODE = Sdlx::Keyboard::Scancode::SLASH;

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

using Line = std::vector<std::uint32_t>; /* the characters of one line; its size is the length */

static void DisplayLine(Sdlx::Renderer &renderer, float x, float y, Line const &line) {
    /* Allocate maximum space potentially needed for this line */
    std::string utf8(line.size() * 4 + 1, '\0');
    char *spot = utf8.data();

    for (std::uint32_t ch : line) {
        spot = SDL_UCS4ToUTF8(ch, spot);
    }
    *spot = '\0';

    renderer.drawDebugText(x, y, utf8.c_str());
}

static bool CanMonkeyType(std::uint32_t ch) {
    Sdlx::Keyboard::Keymod modstate{};
    Sdlx::Keyboard::Scancode scancode = Sdlx::Keyboard::getScancodeFromKey(ch, modstate);
    if (scancode < MIN_MONKEY_SCANCODE || scancode > MAX_MONKEY_SCANCODE) {
        return false;
    }
    /* Monkeys can hit the shift key, but nothing else */
    if (Sdlx::hasAny(modstate, ~Sdlx::Keyboard::Keymod::SHIFT)) {
        return false;
    }
    return true;
}

static std::uint32_t MonkeyPlay() {
    int count = static_cast<int>(MAX_MONKEY_SCANCODE) - static_cast<int>(MIN_MONKEY_SCANCODE) + 1;
    auto scancode = static_cast<Sdlx::Keyboard::Scancode>(static_cast<int>(MIN_MONKEY_SCANCODE) + SDL_rand(count));
    Sdlx::Keyboard::Keymod const modstate = SDL_rand(2) ? Sdlx::Keyboard::Keymod::SHIFT : Sdlx::Keyboard::Keymod::NONE;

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

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/demo/infinite-monkeys", 640, 480, Sdlx::Window::Flags{},
                                              window_, renderer_)) {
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

        startTime_ = std::chrono::steady_clock::now();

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
        std::uint32_t next_char = 0, ch;
        float x, y;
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
            std::chrono::steady_clock::time_point now;
            if (progress_ == end_) {
                if (!endTime_) {
                    endTime_ = std::chrono::steady_clock::now();
                }
                now = *endTime_;
            } else {
                now = std::chrono::steady_clock::now();
            }
            const std::chrono::seconds elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime_);
            seconds = static_cast<int>(elapsed.count() % 60);
            minutes = static_cast<int>(std::chrono::duration_cast<std::chrono::minutes>(elapsed).count() % 60);
            hours = static_cast<int>(std::chrono::duration_cast<std::chrono::hours>(elapsed).count());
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

    void addMonkeyChar(int monkey, std::uint32_t ch) {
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

    std::uint32_t getNextChar() {
        std::uint32_t ch = 0;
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
    std::chrono::steady_clock::time_point startTime_;
    std::optional<std::chrono::steady_clock::time_point> endTime_;
    int row_ = 0;
    int rows_ = 0;
    int cols_ = 0;
    std::vector<Line> lines_;
    Line monkeyChars_;
    int monkeys_ = 100;
};

SDLX_APPLICATION_MAIN(InfiniteMonkeysApp)
