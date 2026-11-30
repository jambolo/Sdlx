/*
 * An implementation of the BytePusher VM.
 *
 * For example programs and more information about BytePusher, see
 * https://esolangs.org/wiki/BytePusher
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#define SDL_MAIN_USE_CALLBACKS 1 /* use the callbacks instead of main() */
#include <SDL3/SDL_main.h>

#include <Sdlx/AudioStream.h>
#include <Sdlx/Display.h>
#include <Sdlx/IOStream.h>
#include <Sdlx/Palette.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <cstdarg>
#include <cstring>
#include <memory>
#include <vector>

constexpr int SCREEN_W = 256;
constexpr int SCREEN_H = 256;
constexpr Uint32 RAM_SIZE = 0x1000000;
constexpr int FRAMES_PER_SECOND = 60;
constexpr int SAMPLES_PER_FRAME = 256;
constexpr Uint64 NS_PER_SECOND = SDL_NS_PER_SECOND;
constexpr int MAX_AUDIO_LATENCY_FRAMES = 5;

constexpr Uint32 IO_KEYBOARD = 0;
constexpr Uint32 IO_PC = 2;
constexpr Uint32 IO_SCREEN_PAGE = 5;
constexpr Uint32 IO_AUDIO_BANK = 6;

/* The wrappers are declared in the order they must be created: the members are destroyed in reverse. */
struct BytePusher
{
    Sdlx::Session session{SDL_INIT_AUDIO | SDL_INIT_VIDEO};
    Sdlx::Window window;
    Sdlx::Renderer renderer;
    Sdlx::Palette palette;
    Sdlx::Texture texture;
    Sdlx::AudioStream audiostream;
    std::vector<Uint8> ram = std::vector<Uint8>(RAM_SIZE + 8);
    Uint64 last_tick = 0;
    Uint64 tick_acc = 0;
    char status[SCREEN_W / 8] = {};
    int status_ticks = 0;
    Uint16 keystate = 0;
    bool display_help = true;
    bool positional_input = false;
};

static const struct
{
    const char *key;
    const char *value;
} extended_metadata[] = {{SDL_PROP_APP_METADATA_URL_STRING, "https://examples.libsdl.org/SDL3/demo/04-bytepusher/"},
                         {SDL_PROP_APP_METADATA_CREATOR_STRING, "SDL team"},
                         {SDL_PROP_APP_METADATA_COPYRIGHT_STRING, "Placed in the public domain"},
                         {SDL_PROP_APP_METADATA_TYPE_STRING, "game"}};

static inline Uint16 read_u16(const BytePusher *vm, Uint32 addr)
{
    const Uint8 *ptr = &vm->ram[addr];
    return static_cast<Uint16>((ptr[0] << 8) | ptr[1]);
}

static inline Uint32 read_u24(const BytePusher *vm, Uint32 addr)
{
    const Uint8 *ptr = &vm->ram[addr];
    return (static_cast<Uint32>(ptr[0]) << 16) | (static_cast<Uint32>(ptr[1]) << 8) | static_cast<Uint32>(ptr[2]);
}

static void set_status(BytePusher *vm, const char *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);
static void set_status(BytePusher *vm, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    SDL_vsnprintf(vm->status, sizeof(vm->status), fmt, args);
    va_end(args);
    vm->status[sizeof(vm->status) - 1] = 0;
    vm->status_ticks = FRAMES_PER_SECOND * 3;
}

static bool load(BytePusher *vm, Sdlx::IOStream &&stream)
{
    size_t bytes_read = 0;
    bool ok = true;

    vm->display_help = true; // will set to false if load succeeds.

    std::fill(vm->ram.begin(), vm->ram.begin() + RAM_SIZE, 0);

    if (!stream) {
        return false;
    }

    while (bytes_read < RAM_SIZE) {
        size_t read = stream.read(&vm->ram[bytes_read], RAM_SIZE - bytes_read);
        bytes_read += read;
        if (read == 0) {
            ok = stream.getStatus() == SDL_IO_STATUS_EOF;
            break;
        }
    }
    stream.close();

    vm->audiostream.clear();

    vm->display_help = !ok;
    return ok;
}

static const char *filename(const char *path)
{
    size_t i = std::strlen(path) + 1;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            return path + i + 1;
        }
    }
    return path;
}

static bool load_file(BytePusher *vm, const char *path)
{
    if (load(vm, Sdlx::IOStream::fromFile(path, "rb"))) {
        set_status(vm, "loaded %s", filename(path));
        return true;
    } else {
        set_status(vm, "load failed: %s", filename(path));
        return false;
    }
}

static void print(BytePusher *vm, int x, int y, const char *str)
{
    vm->renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    vm->renderer.drawDebugText(static_cast<float>(x + 1), static_cast<float>(y + 1), str);
    vm->renderer.setDrawColor(0xff, 0xff, 0xff, SDL_ALPHA_OPAQUE);
    vm->renderer.drawDebugText(static_cast<float>(x), static_cast<float>(y), str);
    vm->renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
}

SDL_AppResult SDL_AppInit(void **appstate, int argc, char *argv[])
{
    SDL_Rect usable_bounds;
    SDL_AudioSpec audiospec = {SDL_AUDIO_S8, 1, SAMPLES_PER_FRAME * FRAMES_PER_SECOND};
    int zoom = 2;

    if (!Sdlx::Session::setAppMetadata("SDL 3 BytePusher", "1.0", "com.example.SDL3BytePusher")) {
        return SDL_APP_FAILURE;
    }

    for (auto const &metadata : extended_metadata) {
        if (!Sdlx::Session::setAppMetadataProperty(metadata.key, metadata.value)) {
            return SDL_APP_FAILURE;
        }
    }

    auto vm = std::make_unique<BytePusher>();
    if (!vm->session) {
        return SDL_APP_FAILURE;
    }

    if (Sdlx::Display::getPrimary().getUsableBounds(usable_bounds)) {
        int zoom_w = (usable_bounds.w - usable_bounds.x) * 2 / 3 / SCREEN_W;
        int zoom_h = (usable_bounds.h - usable_bounds.y) * 2 / 3 / SCREEN_H;
        zoom = zoom_w < zoom_h ? zoom_w : zoom_h;
        if (zoom < 1) {
            zoom = 1;
        }
    }

    if (!Sdlx::Renderer::createWithWindow("SDL 3 BytePusher", SCREEN_W * zoom, SCREEN_H * zoom, SDL_WINDOW_RESIZABLE,
                                          vm->window, vm->renderer)) {
        return SDL_APP_FAILURE;
    }

    if (!vm->renderer.setLogicalPresentation(SCREEN_W, SCREEN_H, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE)) {
        return SDL_APP_FAILURE;
    }

    std::array<SDL_Color, 256> colors{};
    size_t i = 0;
    for (int r = 0; r < 6; ++r) {
        for (int g = 0; g < 6; ++g) {
            for (int b = 0; b < 6; ++b, ++i) {
                colors[i] = {static_cast<Uint8>(r * 0x33), static_cast<Uint8>(g * 0x33), static_cast<Uint8>(b * 0x33),
                             SDL_ALPHA_OPAQUE};
            }
        }
    }
    for (; i < colors.size(); ++i) {
        colors[i] = {0, 0, 0, SDL_ALPHA_OPAQUE};
    }
    vm->palette = Sdlx::Palette(colors.data(), static_cast<int>(colors.size()));
    if (!vm->palette) {
        return SDL_APP_FAILURE;
    }

    vm->texture = Sdlx::Texture(vm->renderer, SDL_PIXELFORMAT_INDEX8, SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
    if (!vm->texture) {
        return SDL_APP_FAILURE;
    }
    vm->texture.setPalette(vm->palette);
    vm->texture.setScaleMode(SDL_SCALEMODE_NEAREST);

    vm->audiostream = Sdlx::AudioStream::openDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &audiospec);
    if (!vm->audiostream) {
        return SDL_APP_FAILURE;
    }
    vm->audiostream.setGain(0.1f); /* examples are loud! */
    vm->audiostream.resumeDevice();

    set_status(vm.get(), "renderer: %s", vm->renderer.getName());

    vm->last_tick = SDL_GetTicksNS();
    vm->tick_acc = NS_PER_SECOND;

    if (argc > 1) {
        load_file(vm.get(), argv[1]);
    }

    *appstate = vm.release();
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate)
{
    BytePusher *vm = static_cast<BytePusher *>(appstate);

    Uint64 tick = SDL_GetTicksNS();
    Uint64 delta = tick - vm->last_tick;
    bool updated, skip_audio;

    vm->last_tick = tick;

    vm->tick_acc += delta * FRAMES_PER_SECOND;
    updated = vm->tick_acc >= NS_PER_SECOND;
    skip_audio = vm->tick_acc >= MAX_AUDIO_LATENCY_FRAMES * NS_PER_SECOND;

    if (skip_audio) {
        // don't let audio fall too far behind
        vm->audiostream.clear();
    }

    while (vm->tick_acc >= NS_PER_SECOND) {
        vm->tick_acc -= NS_PER_SECOND;

        vm->ram[IO_KEYBOARD] = static_cast<Uint8>(vm->keystate >> 8);
        vm->ram[IO_KEYBOARD + 1] = static_cast<Uint8>(vm->keystate);

        Uint32 pc = read_u24(vm, IO_PC);
        for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
            Uint32 src = read_u24(vm, pc);
            Uint32 dst = read_u24(vm, pc + 3);
            vm->ram[dst] = vm->ram[src];
            pc = read_u24(vm, pc + 6);
        }

        if (!skip_audio || vm->tick_acc < NS_PER_SECOND) {
            vm->audiostream.putData(&vm->ram[static_cast<Uint32>(read_u16(vm, IO_AUDIO_BANK)) << 8],
                                    SAMPLES_PER_FRAME);
        }
    }

    if (updated) {
        const void *pixels = &vm->ram[static_cast<Uint32>(vm->ram[IO_SCREEN_PAGE]) << 16];
        vm->texture.update(nullptr, pixels, SCREEN_W);
    }

    vm->renderer.clear();

    if (vm->display_help) {
        print(vm, 4, 4, "Drop a BytePusher file in this");
        print(vm, 8, 12, "window to load and run it!");
        print(vm, 4, 28, "Press ENTER to switch between");
        print(vm, 8, 36, "positional and symbolic input.");
    } else {
        vm->renderer.drawTexture(vm->texture, nullptr, nullptr);
    }

    if (vm->status_ticks > 0) {
        if (updated) {
            vm->status_ticks--;
        }
        print(vm, 4, SCREEN_H - 12, vm->status);
    }

    vm->renderer.present();

    return SDL_APP_CONTINUE;
}

static Uint16 keycode_mask(SDL_Keycode key) {
    int index;
    if (key >= SDLK_0 && key <= SDLK_9) {
        index = static_cast<int>(key - SDLK_0);
    } else if (key >= SDLK_KP_1 && key <= SDLK_KP_9) {
        index = static_cast<int>(key - SDLK_KP_1) + 1;
    } else if (key == SDLK_KP_0) {
        index = 0;
    } else if (key >= SDLK_A && key <= SDLK_F) {
        index = static_cast<int>(key - SDLK_A) + 10;
    } else {
        return 0;
    }
    return static_cast<Uint16>(1 << index);
}

static Uint16 scancode_mask(SDL_Scancode scancode) {
    int index;
    switch (scancode) {
        case SDL_SCANCODE_1: index = 0x1; break;
        case SDL_SCANCODE_2: index = 0x2; break;
        case SDL_SCANCODE_3: index = 0x3; break;
        case SDL_SCANCODE_4: index = 0xc; break;
        case SDL_SCANCODE_Q: index = 0x4; break;
        case SDL_SCANCODE_W: index = 0x5; break;
        case SDL_SCANCODE_E: index = 0x6; break;
        case SDL_SCANCODE_R: index = 0xd; break;
        case SDL_SCANCODE_A: index = 0x7; break;
        case SDL_SCANCODE_S: index = 0x8; break;
        case SDL_SCANCODE_D: index = 0x9; break;
        case SDL_SCANCODE_F: index = 0xe; break;
        case SDL_SCANCODE_Z: index = 0xa; break;
        case SDL_SCANCODE_X: index = 0x0; break;
        case SDL_SCANCODE_C: index = 0xb; break;
        case SDL_SCANCODE_V: index = 0xf; break;
        default: return 0;
    }
    return static_cast<Uint16>(1 << index);
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *event)
{
    BytePusher *vm = static_cast<BytePusher *>(appstate);

    switch (event->type) {
    case SDL_EVENT_QUIT:
        return SDL_APP_SUCCESS;

    case SDL_EVENT_DROP_FILE:
        load_file(vm, event->drop.data);
        break;

    case SDL_EVENT_KEY_DOWN:
#ifndef SDL_PLATFORM_EMSCRIPTEN
        if (event->key.key == SDLK_ESCAPE) {
            return SDL_APP_SUCCESS;
        }
#endif
        if (event->key.key == SDLK_RETURN) {
            vm->positional_input = !vm->positional_input;
            vm->keystate = 0;
            if (vm->positional_input) {
                set_status(vm, "switched to positional input");
            } else {
                set_status(vm, "switched to symbolic input");
            }
        }
        if (vm->positional_input) {
            vm->keystate |= scancode_mask(event->key.scancode);
        } else {
            vm->keystate |= keycode_mask(event->key.key);
        }
        break;

    case SDL_EVENT_KEY_UP:
        if (vm->positional_input) {
            vm->keystate &= static_cast<Uint16>(~scancode_mask(event->key.scancode));
        } else {
            vm->keystate &= static_cast<Uint16>(~keycode_mask(event->key.key));
        }
        break;

    default:
        break;
    }

    return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result)
{
    if (result == SDL_APP_FAILURE) {
        SDL_Log("Error: %s", SDL_GetError());
    }
    delete static_cast<BytePusher *>(appstate);
}
