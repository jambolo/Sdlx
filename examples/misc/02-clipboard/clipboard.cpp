/*
 * This example code lets the user copy and paste with the system clipboard.
 *
 * This only handles text, but SDL supports other data types, too.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/Memory.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Window.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

constexpr float CHAR_SIZE = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
constexpr char const *COPY_BUTTON_STR = "Click here to copy!";
constexpr char const *PASTE_BUTTON_STR = "Click here to paste!";

struct AppState
{
    Sdlx::Session session{SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    SDL_FRect currentTimeRect{};
    SDL_FRect copyButtonRect{};
    SDL_FRect pasteTextRect{};
    SDL_FRect pasteButtonRect{};
    bool copyPressed = false;
    bool pastePressed = false;
    char currentTime[64] = {};
    std::string pastedStr;
};

static void calculateCurrentTimeString(AppState &state)
{
    SDL_Time ticks = 0;
    SDL_DateTime dt;
    if (!SDL_GetCurrentTime(&ticks) || !SDL_TimeToDateTime(ticks, &dt, true)) {
        std::snprintf(state.currentTime, sizeof(state.currentTime), "(Don't know the current time, sorry.)");
    } else {
        static char const *month[12] = {"January", "February", "March",     "April",   "May",      "June",
                                        "July",    "August",   "September", "October", "November", "December"};
        static char const *day[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
        std::snprintf(state.currentTime, sizeof(state.currentTime), "%s, %s %d, %d   %02d:%02d:%02d",
                      day[dt.day_of_week], month[dt.month - 1], dt.day, dt.year, dt.hour, dt.minute, dt.second);
    }
}

/* This function runs once at startup. */
SDL_AppResult SDL_AppInit(void **appstate, int, char *[])
{
    Sdlx::Session::setAppMetadata("Example Misc Clipboard", "1.0", "com.example.misc-clipboard");

    auto state = std::make_unique<AppState>();
    if (!state->session) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }

    if (!Sdlx::Renderer::createWithWindow("examples/misc/clipboard", 640, 480, SDL_WINDOW_RESIZABLE, state->window,
                                          state->renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        return SDL_APP_FAILURE;
    }
    state->renderer.setLogicalPresentation(640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX);

    calculateCurrentTimeString(*state);

    /* set up the locations where we'll draw stuff. */
    state->currentTimeRect = {30, 10, 390, CHAR_SIZE + 10};

    state->copyButtonRect.x = state->currentTimeRect.x + state->currentTimeRect.w + 30;
    state->copyButtonRect.y = state->currentTimeRect.y;
    state->copyButtonRect.w = (CHAR_SIZE * static_cast<float>(std::strlen(COPY_BUTTON_STR))) + 10;
    state->copyButtonRect.h = state->currentTimeRect.h;

    state->pasteTextRect.x = 10;
    state->pasteTextRect.y = state->currentTimeRect.y + state->currentTimeRect.h + 10;
    state->pasteTextRect.w = 620;
    state->pasteTextRect.h = ((480 - state->pasteTextRect.y) - state->copyButtonRect.h) - 20;

    state->pasteButtonRect.w = (CHAR_SIZE * static_cast<float>(std::strlen(PASTE_BUTTON_STR))) + 10;
    state->pasteButtonRect.x = (640 - state->pasteButtonRect.w) / 2.0f;
    state->pasteButtonRect.y = state->pasteTextRect.y + state->pasteTextRect.h + 10;
    state->pasteButtonRect.h = state->copyButtonRect.h;

    *appstate = state.release();
    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs when a new event (mouse input, keypresses, etc) occurs. */
SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    auto &state = *static_cast<AppState *>(appstate);
    state.renderer.convertEventToRenderCoordinates(*event);
    if (event->type == SDL_EVENT_QUIT) {
        return SDL_APP_SUCCESS; /* end the program, reporting success to the OS. */
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (event->button.button == SDL_BUTTON_LEFT) {
            const SDL_FPoint p = {event->button.x, event->button.y};
            state.copyPressed = SDL_PointInRectFloat(&p, &state.copyButtonRect);
            state.pastePressed = SDL_PointInRectFloat(&p, &state.pasteButtonRect);
        }
    } else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        if (event->button.button == SDL_BUTTON_LEFT) {
            const SDL_FPoint p = {event->button.x, event->button.y};
            if (state.copyPressed && SDL_PointInRectFloat(&p, &state.copyButtonRect)) {
                SDL_SetClipboardText(state.currentTime);
            } else if (state.pastePressed && SDL_PointInRectFloat(&p, &state.pasteButtonRect)) {
                Sdlx::SdlPtr<char> text(SDL_GetClipboardText());
                state.pastedStr = text.get();
            }
            state.copyPressed = state.pastePressed = false;
        }
    }

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

static void renderPastedText(AppState &state)
{
    if (state.pastedStr.empty()) {
        return;
    }

    float const x = state.pasteTextRect.x + 5;
    float y = state.pasteTextRect.y + 5;
    float const w = state.pasteTextRect.w - 10;
    float const h = state.pasteTextRect.h;
    std::size_t const maxCharsPerLine = static_cast<std::size_t>(w / CHAR_SIZE);

    /* this doesn't wordwrap, or deal with Unicode....this is just a simple example app! */
    auto drawLine = [&](std::string line) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        line.resize(std::min(line.size(), maxCharsPerLine));
        state.renderer.drawDebugText(x, y, line.c_str());
    };

    std::string const &str = state.pastedStr;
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

/* This function runs once per frame, and is the heart of the program. */
SDL_AppResult SDL_AppIterate(void *appstate)
{
    auto &state = *static_cast<AppState *>(appstate);
    auto &renderer = state.renderer;

    calculateCurrentTimeString(state);

    renderer.setDrawColor(0, 0, 0, 255); /* black */
    renderer.clear();

    /* draw a frame around the current time. */
    renderer.setDrawColor(0, 0, 255, 255);
    renderer.fillRect(&state.currentTimeRect);
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawRect(&state.currentTimeRect);

    /* draw the current time inside the frame. */
    float const x = state.currentTimeRect.x +
                    ((state.currentTimeRect.w - (CHAR_SIZE * static_cast<float>(std::strlen(state.currentTime)))) / 2.0f);
    float const y = state.currentTimeRect.y + 5;
    renderer.setDrawColor(255, 255, 0, 255);
    renderer.drawDebugText(x, y, state.currentTime);

    /* draw a frame for the "copy the current time to the clipboard" button. */
    if (state.copyPressed) {
        renderer.setDrawColor(0, 255, 0, 255);
    } else {
        renderer.setDrawColor(255, 0, 0, 255);
    }
    renderer.fillRect(&state.copyButtonRect);
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawRect(&state.copyButtonRect);

    /* draw the "copy this text" button string. */
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawDebugText(state.copyButtonRect.x + 5, state.copyButtonRect.y + 5, COPY_BUTTON_STR);

    /* draw a frame for the pasted text area. */
    renderer.setDrawColor(0, 53, 25, 255);
    renderer.fillRect(&state.pasteTextRect);
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawRect(&state.pasteTextRect);

    /* draw pasted text. */
    renderer.setDrawColor(0, 219, 107, 255);
    renderPastedText(state);

    /* draw a frame for the "paste from the clipboard" button. */
    if (state.pastePressed) {
        renderer.setDrawColor(0, 255, 0, 255);
    } else {
        renderer.setDrawColor(255, 0, 0, 255);
    }
    renderer.fillRect(&state.pasteButtonRect);
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawRect(&state.pasteButtonRect);

    /* draw the "paste some text" button string. */
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawDebugText(state.pasteButtonRect.x + 5, state.pasteButtonRect.y + 5, PASTE_BUTTON_STR);

    /* put the new rendering on the screen. */
    renderer.present();

    return SDL_APP_CONTINUE; /* carry on with the program! */
}

/* This function runs once at shutdown. */
void SDL_AppQuit(void *appstate, SDL_AppResult)
{
    delete static_cast<AppState *>(appstate);
}
