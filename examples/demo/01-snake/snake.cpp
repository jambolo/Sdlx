/*
 * Logic implementation of the Snake game. It is designed to efficiently
 * represent the state of the game in memory.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Joystick.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

constexpr std::chrono::milliseconds STEP_RATE{125};
constexpr int SNAKE_BLOCK_SIZE_IN_PIXELS = 24;

constexpr unsigned SNAKE_GAME_WIDTH = 24U;
constexpr unsigned SNAKE_GAME_HEIGHT = 18U;
constexpr unsigned SNAKE_MATRIX_SIZE = SNAKE_GAME_WIDTH * SNAKE_GAME_HEIGHT;

constexpr int SDL_WINDOW_WIDTH = SNAKE_BLOCK_SIZE_IN_PIXELS * SNAKE_GAME_WIDTH;
constexpr int SDL_WINDOW_HEIGHT = SNAKE_BLOCK_SIZE_IN_PIXELS * SNAKE_GAME_HEIGHT;

constexpr unsigned SNAKE_CELL_MAX_BITS = 3U; /* floor(log2(SNAKE_CELL_FOOD)) + 1 */
constexpr unsigned SNAKE_CELL_SET_BITS = ~(~0u << SNAKE_CELL_MAX_BITS);

constexpr int shift(int x, int y) {
    return (x + (y * static_cast<int>(SNAKE_GAME_WIDTH))) * static_cast<int>(SNAKE_CELL_MAX_BITS);
}

enum SnakeCell : unsigned {
    SNAKE_CELL_NOTHING = 0U,
    SNAKE_CELL_SRIGHT = 1U,
    SNAKE_CELL_SUP = 2U,
    SNAKE_CELL_SLEFT = 3U,
    SNAKE_CELL_SDOWN = 4U,
    SNAKE_CELL_FOOD = 5U
};

enum SnakeDirection { SNAKE_DIR_RIGHT, SNAKE_DIR_UP, SNAKE_DIR_LEFT, SNAKE_DIR_DOWN };

struct SnakeContext {
    std::array<unsigned char, (SNAKE_MATRIX_SIZE * SNAKE_CELL_MAX_BITS) / 8U> cells;
    char head_xpos;
    char head_ypos;
    char tail_xpos;
    char tail_ypos;
    char next_dir;
    char inhibit_tail_step;
    unsigned occupied_cells;
};

SnakeCell snake_cell_at(const SnakeContext *ctx, char x, char y) {
    const int s = shift(x, y);
    unsigned short range;
    std::memcpy(&range, ctx->cells.data() + (s / 8), sizeof(range));
    return static_cast<SnakeCell>((range >> (s % 8)) & SNAKE_CELL_SET_BITS);
}

static void set_rect_xy_(SDL_FRect *r, short x, short y) {
    r->x = static_cast<float>(x * SNAKE_BLOCK_SIZE_IN_PIXELS);
    r->y = static_cast<float>(y * SNAKE_BLOCK_SIZE_IN_PIXELS);
}

static void put_cell_at_(SnakeContext *ctx, char x, char y, SnakeCell ct) {
    const int s = shift(x, y);
    const int adjust = s % 8;
    unsigned char *const pos = ctx->cells.data() + (s / 8);
    unsigned short range;
    std::memcpy(&range, pos, sizeof(range));
    range = static_cast<unsigned short>(range & ~(SNAKE_CELL_SET_BITS << adjust)); /* clear bits */
    range = static_cast<unsigned short>(range | ((ct & SNAKE_CELL_SET_BITS) << adjust));
    std::memcpy(pos, &range, sizeof(range));
}

static bool are_cells_full_(SnakeContext *ctx) { return ctx->occupied_cells == SNAKE_GAME_WIDTH * SNAKE_GAME_HEIGHT; }

static void new_food_pos_(SnakeContext *ctx) {
    while (true) {
        const char x = static_cast<char>(SDL_rand(SNAKE_GAME_WIDTH));
        const char y = static_cast<char>(SDL_rand(SNAKE_GAME_HEIGHT));
        if (snake_cell_at(ctx, x, y) == SNAKE_CELL_NOTHING) {
            put_cell_at_(ctx, x, y, SNAKE_CELL_FOOD);
            break;
        }
    }
}

void snake_initialize(SnakeContext *ctx) {
    ctx->cells.fill(0);
    ctx->head_xpos = ctx->tail_xpos = SNAKE_GAME_WIDTH / 2;
    ctx->head_ypos = ctx->tail_ypos = SNAKE_GAME_HEIGHT / 2;
    ctx->next_dir = SNAKE_DIR_RIGHT;
    ctx->inhibit_tail_step = 4;
    ctx->occupied_cells = 3;
    put_cell_at_(ctx, ctx->tail_xpos, ctx->tail_ypos, SNAKE_CELL_SRIGHT);
    for (int i = 0; i < 4; i++) {
        new_food_pos_(ctx);
        ++ctx->occupied_cells;
    }
}

void snake_redir(SnakeContext *ctx, SnakeDirection dir) {
    SnakeCell ct = snake_cell_at(ctx, ctx->head_xpos, ctx->head_ypos);
    if ((dir == SNAKE_DIR_RIGHT && ct != SNAKE_CELL_SLEFT) || (dir == SNAKE_DIR_UP && ct != SNAKE_CELL_SDOWN) ||
        (dir == SNAKE_DIR_LEFT && ct != SNAKE_CELL_SRIGHT) || (dir == SNAKE_DIR_DOWN && ct != SNAKE_CELL_SUP)) {
        ctx->next_dir = static_cast<char>(dir);
    }
}

static void wrap_around_(char *val, char max) {
    if (*val < 0) {
        *val = static_cast<char>(max - 1);
    } else if (*val > max - 1) {
        *val = 0;
    }
}

void snake_step(SnakeContext *ctx) {
    const SnakeCell dir_as_cell = static_cast<SnakeCell>(ctx->next_dir + 1);
    SnakeCell ct;
    char prev_xpos;
    char prev_ypos;
    /* Move tail forward */
    if (--ctx->inhibit_tail_step == 0) {
        ++ctx->inhibit_tail_step;
        ct = snake_cell_at(ctx, ctx->tail_xpos, ctx->tail_ypos);
        put_cell_at_(ctx, ctx->tail_xpos, ctx->tail_ypos, SNAKE_CELL_NOTHING);
        switch (ct) {
        case SNAKE_CELL_SRIGHT:
            ctx->tail_xpos++;
            break;
        case SNAKE_CELL_SUP:
            ctx->tail_ypos--;
            break;
        case SNAKE_CELL_SLEFT:
            ctx->tail_xpos--;
            break;
        case SNAKE_CELL_SDOWN:
            ctx->tail_ypos++;
            break;
        default:
            break;
        }
        wrap_around_(&ctx->tail_xpos, SNAKE_GAME_WIDTH);
        wrap_around_(&ctx->tail_ypos, SNAKE_GAME_HEIGHT);
    }
    /* Move head forward */
    prev_xpos = ctx->head_xpos;
    prev_ypos = ctx->head_ypos;
    switch (ctx->next_dir) {
    case SNAKE_DIR_RIGHT:
        ++ctx->head_xpos;
        break;
    case SNAKE_DIR_UP:
        --ctx->head_ypos;
        break;
    case SNAKE_DIR_LEFT:
        --ctx->head_xpos;
        break;
    case SNAKE_DIR_DOWN:
        ++ctx->head_ypos;
        break;
    default:
        break;
    }
    wrap_around_(&ctx->head_xpos, SNAKE_GAME_WIDTH);
    wrap_around_(&ctx->head_ypos, SNAKE_GAME_HEIGHT);
    /* Collisions */
    ct = snake_cell_at(ctx, ctx->head_xpos, ctx->head_ypos);
    if (ct != SNAKE_CELL_NOTHING && ct != SNAKE_CELL_FOOD) {
        snake_initialize(ctx);
        return;
    }
    put_cell_at_(ctx, prev_xpos, prev_ypos, dir_as_cell);
    put_cell_at_(ctx, ctx->head_xpos, ctx->head_ypos, dir_as_cell);
    if (ct == SNAKE_CELL_FOOD) {
        if (are_cells_full_(ctx)) {
            snake_initialize(ctx);
            return;
        }
        new_food_pos_(ctx);
        ++ctx->inhibit_tail_step;
        ++ctx->occupied_cells;
    }
}

static Sdlx::Application::Result handle_key_event_(SnakeContext *ctx, SDL_Keycode key_code) {
    switch (key_code) {
#ifndef SDL_PLATFORM_EMSCRIPTEN
    /* Quit. */
    case SDLK_ESCAPE:
    case SDLK_Q:
        return Sdlx::Application::Result::SUCCESS;
#endif
    /* Restart the game as if the program was launched. */
    case SDLK_R:
        snake_initialize(ctx);
        break;
    /* Decide new direction of the snake. */
    case SDLK_RIGHT:
        snake_redir(ctx, SNAKE_DIR_RIGHT);
        break;
    case SDLK_UP:
        snake_redir(ctx, SNAKE_DIR_UP);
        break;
    case SDLK_LEFT:
        snake_redir(ctx, SNAKE_DIR_LEFT);
        break;
    case SDLK_DOWN:
        snake_redir(ctx, SNAKE_DIR_DOWN);
        break;
    default:
        break;
    }
    return Sdlx::Application::Result::CONTINUE;
}

static Sdlx::Application::Result handle_hat_event_(SnakeContext *ctx, std::uint8_t hat) {
    switch (hat) {
    case SDL_HAT_RIGHT:
        snake_redir(ctx, SNAKE_DIR_RIGHT);
        break;
    case SDL_HAT_UP:
        snake_redir(ctx, SNAKE_DIR_UP);
        break;
    case SDL_HAT_LEFT:
        snake_redir(ctx, SNAKE_DIR_LEFT);
        break;
    case SDL_HAT_DOWN:
        snake_redir(ctx, SNAKE_DIR_DOWN);
        break;
    default:
        break;
    }
    return Sdlx::Application::Result::CONTINUE;
}

static const struct {
    const char *key;
    const char *value;
} extended_metadata[] = {{SDL_PROP_APP_METADATA_URL_STRING, "https://examples.libsdl.org/SDL3/demo/01-snake/"},
                         {SDL_PROP_APP_METADATA_CREATOR_STRING, "SDL team"},
                         {SDL_PROP_APP_METADATA_COPYRIGHT_STRING, "Placed in the public domain"},
                         {SDL_PROP_APP_METADATA_TYPE_STRING, "game"}};

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class SnakeApp : public Sdlx::Application {
  public:
    Result iterate() override {
        SnakeContext *ctx = &snakeCtx_;
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        SDL_FRect r;

        // run game logic if we're at or past the time to run it.
        // if we're _really_ behind the time to run it, run it
        // several times.
        while ((now - lastStep_) >= STEP_RATE) {
            snake_step(ctx);
            lastStep_ += STEP_RATE;
        }

        r.w = r.h = SNAKE_BLOCK_SIZE_IN_PIXELS;
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.clear();
        for (unsigned i = 0; i < SNAKE_GAME_WIDTH; i++) {
            for (unsigned j = 0; j < SNAKE_GAME_HEIGHT; j++) {
                int ct = snake_cell_at(ctx, static_cast<char>(i), static_cast<char>(j));
                if (ct == SNAKE_CELL_NOTHING)
                    continue;
                set_rect_xy_(&r, static_cast<short>(i), static_cast<short>(j));
                if (ct == SNAKE_CELL_FOOD)
                    renderer_.setDrawColor(80, 80, 255, SDL_ALPHA_OPAQUE);
                else /* body */
                    renderer_.setDrawColor(0, 128, 0, SDL_ALPHA_OPAQUE);
                renderer_.fillRect(&r);
            }
        }
        renderer_.setDrawColor(255, 255, 0, SDL_ALPHA_OPAQUE); /*head*/
        set_rect_xy_(&r, ctx->head_xpos, ctx->head_ypos);
        renderer_.fillRect(&r);
        renderer_.present();
        return Result::CONTINUE;
    }

    Result init(std::vector<std::string> const &) override {
        if (!Sdlx::Session::setAppMetadata("Example Snake game", "1.0", "com.example.Snake")) {
            return Result::FAILURE;
        }

        for (auto const &metadata : extended_metadata) {
            if (!Sdlx::Session::setAppMetadataProperty(metadata.key, metadata.value)) {
                return Result::FAILURE;
            }
        }

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO | Sdlx::InitFlags::JOYSTICK);
        if (!subsystems_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/demo/snake", SDL_WINDOW_WIDTH, SDL_WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(SDL_WINDOW_WIDTH, SDL_WINDOW_HEIGHT,
                                         Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        snake_initialize(&snakeCtx_);

        lastStep_ = std::chrono::steady_clock::now();

        return Result::CONTINUE;
    }

    Result event(Sdlx::Event const &event) override {
        SnakeContext *ctx = &snakeCtx_;
        switch (event.type()) {
        case SDL_EVENT_QUIT:
            return Result::SUCCESS;
        case SDL_EVENT_JOYSTICK_ADDED:
            if (!joystick_) {
                joystick_ = Sdlx::Joystick::open(event->jdevice.which);
                if (!joystick_) {
                    SDL_Log("Failed to open joystick ID %u: %s", static_cast<unsigned int>(event->jdevice.which),
                            SDL_GetError());
                }
            }
            break;
        case SDL_EVENT_JOYSTICK_REMOVED:
            if (joystick_ && (joystick_.getID() == event->jdevice.which)) {
                joystick_ = Sdlx::Joystick();
            }
            break;
        case SDL_EVENT_JOYSTICK_HAT_MOTION:
            return handle_hat_event_(ctx, event->jhat.value);
        case SDL_EVENT_KEY_DOWN:
            return handle_key_event_(ctx, event->key.key);
        default:
            break;
        }
        return Result::CONTINUE;
    }

  private:
    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Joystick joystick_;
    SnakeContext snakeCtx_{};
    std::chrono::steady_clock::time_point lastStep_;
};

SDLX_APPLICATION_MAIN(SnakeApp)
