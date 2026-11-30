/*
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/IOStream.h>
#include <Sdlx/Keyboard.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

/* The highest and lowest scancodes a monkey can hit */
constexpr SDL_Scancode MIN_MONKEY_SCANCODE = SDL_SCANCODE_A;
constexpr SDL_Scancode MAX_MONKEY_SCANCODE = SDL_SCANCODE_SLASH;

static char const *const DEFAULT_TEXT =
"Jabberwocky, by Lewis Carroll\n"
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

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    /* We will use this renderer to draw into this window every frame. */
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    std::string text;
    char const *end = nullptr;
    char const *progress = nullptr;
    SDL_Time start_time = 0;
    SDL_Time end_time = 0;
    int row = 0;
    int rows = 0;
    int cols = 0;
    std::vector<Line> lines;
    Line monkey_chars;
    int monkeys = 100;
};

static void OnWindowSizeChanged(AppState &as)
{
    int w, h;

    if (!as.renderer.getCurrentOutputSize(w, h)) {
        return;
    }

    as.lines.clear();
    as.monkey_chars.clear();

    as.row = 0;
    as.rows = (h / SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE) - 4;
    as.cols = (w / SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    if (as.rows > 0 && as.cols > 0) {
        as.lines.assign(static_cast<size_t>(as.rows), Line());
        for (Line &line : as.lines) {
            line.reserve(static_cast<size_t>(as.cols));
        }
        as.monkey_chars.assign(static_cast<size_t>(as.cols), ' ');
    }
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *argv[])
{
    int arg = 1;

    Sdlx::Session::setAppMetadata("Infinite Monkeys", "1.0", "com.example.infinite-monkeys");

    auto as = std::make_unique<AppState>();
    if (!as->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/demo/infinite-monkeys", 640, 480, 0, as->window, as->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    as->renderer.setVSync(1);

    if (argv[arg] && std::strcmp(argv[arg], "--monkeys") == 0) {
        ++arg;
        if (argv[arg]) {
            as->monkeys = SDL_atoi(argv[arg]);
            ++arg;
        } else {
            SDL_Log("Usage: %s [--monkeys N] [file.txt]", argv[0]);
            return SDL_APP_FAILURE;
        }
    }

    if (argv[arg]) {
        const char *file = argv[arg];
        size_t size;
        auto data = Sdlx::IOStream::loadFile(file, size);
        if (!data) {
            SDL_Log("Couldn't open %s: %s", file, SDL_GetError());
            return SDL_APP_FAILURE;
        }
        as->text.assign(reinterpret_cast<char const *>(data.get()), size);
    } else {
        as->text = DEFAULT_TEXT;
    }
    as->end = as->text.c_str() + as->text.size();
    as->progress = as->text.c_str();

    SDL_GetCurrentTime(&as->start_time);

    OnWindowSizeChanged(*as);

    *appstate = as.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        OnWindowSizeChanged(*static_cast<AppState *>(appstate));
        break;
    case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    default:
        break;
    }
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

static void DisplayLine(Sdlx::Renderer &renderer, float x, float y, Line const &line)
{
    /* Allocate maximum space potentially needed for this line */
    std::string utf8(line.size() * 4 + 1, '\0');
    char *spot = utf8.data();

    for (Uint32 ch : line) {
        spot = SDL_UCS4ToUTF8(ch, spot);
    }
    *spot = '\0';

    renderer.drawDebugText(x, y, utf8.c_str());
}

static bool CanMonkeyType(Uint32 ch)
{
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

static void AdvanceRow(AppState &as)
{
    ++as.row;
    as.lines[static_cast<size_t>(as.row % as.rows)].clear();
}

static void AddMonkeyChar(AppState &as, int monkey, Uint32 ch)
{
    if (monkey >= 0 && !as.monkey_chars.empty()) {
        as.monkey_chars[static_cast<size_t>(monkey % as.cols)] = ch;
    }

    if (!as.lines.empty()) {
        if (ch == '\n') {
            AdvanceRow(as);
        } else {
            Line &line = as.lines[static_cast<size_t>(as.row % as.rows)];
            line.push_back(ch);
            if (static_cast<int>(line.size()) == as.cols) {
                AdvanceRow(as);
            }
        }
    }

    SDL_StepUTF8(&as.progress, nullptr);
}

static Uint32 GetNextChar(AppState &as)
{
    Uint32 ch = 0;
    while (as.progress < as.end) {
        const char *spot = as.progress;
        ch = SDL_StepUTF8(&spot, nullptr);
        if (CanMonkeyType(ch)) {
            break;
        } else {
            /* This is a freebie, monkeys can't type this */
            AddMonkeyChar(as, -1, ch);
        }
    }
    return ch;
}

static Uint32 MonkeyPlay()
{
    int count = (MAX_MONKEY_SCANCODE - MIN_MONKEY_SCANCODE + 1);
    SDL_Scancode scancode = static_cast<SDL_Scancode>(MIN_MONKEY_SCANCODE + SDL_rand(count));
    SDL_Keymod modstate = (SDL_rand(2) ? SDL_KMOD_SHIFT : 0);

    return Sdlx::Keyboard::getKeyFromScancode(scancode, modstate, false);
}

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    AppState &as = *static_cast<AppState *>(appstate);
    Sdlx::Renderer &renderer = as.renderer;
    Uint32 next_char = 0, ch;
    float x, y;
    SDL_Time now, elapsed;
    int hours, minutes, seconds;
    SDL_FRect rect;

    for (int monkey = 0; monkey < as.monkeys; ++monkey) {
        if (next_char == 0) {
            next_char = GetNextChar(as);
            if (!next_char) {
                /* All done! */
                break;
            }
        }

        ch = MonkeyPlay();
        if (ch == next_char) {
            AddMonkeyChar(as, monkey, ch);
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
    if (!as.lines.empty()) {
        int row_offset = as.row - as.rows + 1;
        if (row_offset < 0) {
            row_offset = 0;
        }
        for (int i = 0; i < as.rows; ++i) {
            DisplayLine(renderer, x, y, as.lines[static_cast<size_t>((row_offset + i) % as.rows)]);
            y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
        }

        /* Show the caption */
        y = static_cast<float>((as.rows + 1) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
        if (as.progress == as.end) {
            if (!as.end_time) {
                SDL_GetCurrentTime(&as.end_time);
            }
            now = as.end_time;
        } else {
            SDL_GetCurrentTime(&now);
        }
        elapsed = (now - as.start_time);
        elapsed /= SDL_NS_PER_SECOND;
        seconds = static_cast<int>(elapsed % 60);
        elapsed /= 60;
        minutes = static_cast<int>(elapsed % 60);
        elapsed /= 60;
        hours = static_cast<int>(elapsed);
        renderer.drawDebugTextFormat(x, y, "Monkeys: %d - %dH:%dM:%dS", as.monkeys, hours, minutes, seconds);
        y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

        /* Show the characters currently typed */
        DisplayLine(renderer, x, y, as.monkey_chars);
        y += SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    }

    /* Show the current progress */
    renderer.setDrawColor(0, 255, 0, SDL_ALPHA_OPAQUE);
    rect.x = x;
    rect.y = y;
    rect.w = (static_cast<float>(as.progress - as.text.c_str()) / static_cast<float>(as.end - as.text.c_str())) *
             static_cast<float>(as.cols * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    rect.h = static_cast<float>(SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE);
    renderer.fillRect(&rect);

    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
