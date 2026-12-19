/*
 * An implementation of the BytePusher VM.
 *
 * For example programs and more information about BytePusher, see
 * https://esolangs.org/wiki/BytePusher
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/AudioDevice.h>
#include <Sdlx/AudioStream.h>
#include <Sdlx/Display.h>
#include <Sdlx/Palette.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <istream>
#include <string>
#include <vector>

constexpr int SCREEN_W = 256;
constexpr int SCREEN_H = 256;
constexpr std::uint32_t RAM_SIZE = 0x1000000;
constexpr int FRAMES_PER_SECOND = 60;
constexpr int SAMPLES_PER_FRAME = 256;
constexpr std::chrono::seconds ONE_SECOND{1};
constexpr int MAX_AUDIO_LATENCY_FRAMES = 5;

constexpr std::uint32_t IO_KEYBOARD = 0;
constexpr std::uint32_t IO_PC = 2;
constexpr std::uint32_t IO_SCREEN_PAGE = 5;
constexpr std::uint32_t IO_AUDIO_BANK = 6;

static const struct {
    const char *key;
    const char *value;
} extended_metadata[] = {{SDL_PROP_APP_METADATA_URL_STRING, "https://examples.libsdl.org/SDL3/demo/04-bytepusher/"},
                         {SDL_PROP_APP_METADATA_CREATOR_STRING, "SDL team"},
                         {SDL_PROP_APP_METADATA_COPYRIGHT_STRING, "Placed in the public domain"},
                         {SDL_PROP_APP_METADATA_TYPE_STRING, "game"}};

static const char *filename(const char *path) {
    size_t i = std::strlen(path) + 1;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' || path[i] == '\\') {
            return path + i + 1;
        }
    }
    return path;
}

static std::uint16_t keycode_mask(SDL_Keycode key) {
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
    return static_cast<std::uint16_t>(1 << index);
}

static std::uint16_t scancode_mask(SDL_Scancode scancode) {
    int index;
    switch (scancode) {
    case SDL_SCANCODE_1:
        index = 0x1;
        break;
    case SDL_SCANCODE_2:
        index = 0x2;
        break;
    case SDL_SCANCODE_3:
        index = 0x3;
        break;
    case SDL_SCANCODE_4:
        index = 0xc;
        break;
    case SDL_SCANCODE_Q:
        index = 0x4;
        break;
    case SDL_SCANCODE_W:
        index = 0x5;
        break;
    case SDL_SCANCODE_E:
        index = 0x6;
        break;
    case SDL_SCANCODE_R:
        index = 0xd;
        break;
    case SDL_SCANCODE_A:
        index = 0x7;
        break;
    case SDL_SCANCODE_S:
        index = 0x8;
        break;
    case SDL_SCANCODE_D:
        index = 0x9;
        break;
    case SDL_SCANCODE_F:
        index = 0xe;
        break;
    case SDL_SCANCODE_Z:
        index = 0xa;
        break;
    case SDL_SCANCODE_X:
        index = 0x0;
        break;
    case SDL_SCANCODE_C:
        index = 0xb;
        break;
    case SDL_SCANCODE_V:
        index = 0xf;
        break;
    default:
        return 0;
    }
    return static_cast<std::uint16_t>(1 << index);
}

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class BytePusherApp : public Sdlx::Application {
  public:
    Result init(std::vector<std::string> const &args) override {
        SDL_Rect usable_bounds;
        SDL_AudioSpec audiospec = {SDL_AUDIO_S8, 1, SAMPLES_PER_FRAME * FRAMES_PER_SECOND};
        int zoom = 2;

        if (!Sdlx::Session::setAppMetadata("SDL 3 BytePusher", "1.0", "com.example.SDL3BytePusher")) {
            return Result::FAILURE;
        }

        for (auto const &metadata : extended_metadata) {
            if (!Sdlx::Session::setAppMetadataProperty(metadata.key, metadata.value)) {
                return Result::FAILURE;
            }
        }

        subsystems_ = Sdlx::Subsystem(Sdlx::InitFlags::AUDIO | Sdlx::InitFlags::VIDEO);
        if (!subsystems_) {
            return Result::FAILURE;
        }

        if (Sdlx::Display::getPrimary().getUsableBounds(usable_bounds)) {
            int zoom_w = (usable_bounds.w - usable_bounds.x) * 2 / 3 / SCREEN_W;
            int zoom_h = (usable_bounds.h - usable_bounds.y) * 2 / 3 / SCREEN_H;
            zoom = zoom_w < zoom_h ? zoom_w : zoom_h;
            if (zoom < 1) {
                zoom = 1;
            }
        }

        if (!Sdlx::Renderer::createWithWindow("SDL 3 BytePusher", SCREEN_W * zoom, SCREEN_H * zoom,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            return Result::FAILURE;
        }

        if (!renderer_.setLogicalPresentation(SCREEN_W, SCREEN_H, Sdlx::Renderer::LogicalPresentation::INTEGER_SCALE)) {
            return Result::FAILURE;
        }

        std::array<SDL_Color, 256> colors{};
        size_t i = 0;
        for (int r = 0; r < 6; ++r) {
            for (int g = 0; g < 6; ++g) {
                for (int b = 0; b < 6; ++b, ++i) {
                    colors[i] = {static_cast<std::uint8_t>(r * 0x33), static_cast<std::uint8_t>(g * 0x33),
                                 static_cast<std::uint8_t>(b * 0x33), SDL_ALPHA_OPAQUE};
                }
            }
        }
        for (; i < colors.size(); ++i) {
            colors[i] = {0, 0, 0, SDL_ALPHA_OPAQUE};
        }
        palette_ = Sdlx::Palette(colors.data(), static_cast<int>(colors.size()));
        if (!palette_) {
            return Result::FAILURE;
        }

        texture_ =
            Sdlx::Texture(renderer_, SDL_PIXELFORMAT_INDEX8, Sdlx::Texture::Access::STREAMING, SCREEN_W, SCREEN_H);
        if (!texture_) {
            return Result::FAILURE;
        }
        texture_.setPalette(palette_);
        texture_.setScaleMode(Sdlx::ScaleMode::NEAREST);

        audiostream_ = Sdlx::AudioStream::openDevice(Sdlx::AudioDevice::DEFAULT_PLAYBACK, &audiospec);
        if (!audiostream_) {
            return Result::FAILURE;
        }
        audiostream_.setGain(0.1f); /* examples are loud! */
        audiostream_.resumeDevice();

        setStatus("renderer: %s", renderer_.getName());

        lastTick_ = std::chrono::steady_clock::now();
        tickAcc_ = ONE_SECOND;

        if (args.size() > 1) {
            loadFile(args[1].c_str());
        }

        return Result::CONTINUE;
    }

    Result iterate() override {
        const std::chrono::steady_clock::time_point tick = std::chrono::steady_clock::now();
        const std::chrono::steady_clock::duration delta = tick - lastTick_;
        bool updated, skip_audio;

        lastTick_ = tick;

        tickAcc_ += delta * FRAMES_PER_SECOND;
        updated = tickAcc_ >= ONE_SECOND;
        skip_audio = tickAcc_ >= MAX_AUDIO_LATENCY_FRAMES * ONE_SECOND;

        if (skip_audio) {
            // don't let audio fall too far behind
            audiostream_.clear();
        }

        while (tickAcc_ >= ONE_SECOND) {
            tickAcc_ -= ONE_SECOND;

            ram_[IO_KEYBOARD] = static_cast<std::uint8_t>(keystate_ >> 8);
            ram_[IO_KEYBOARD + 1] = static_cast<std::uint8_t>(keystate_);

            std::uint32_t pc = readU24(IO_PC);
            for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
                std::uint32_t src = readU24(pc);
                std::uint32_t dst = readU24(pc + 3);
                ram_[dst] = ram_[src];
                pc = readU24(pc + 6);
            }

            if (!skip_audio || tickAcc_ < ONE_SECOND) {
                audiostream_.putData(&ram_[static_cast<std::uint32_t>(readU16(IO_AUDIO_BANK)) << 8], SAMPLES_PER_FRAME);
            }
        }

        if (updated) {
            const void *pixels = &ram_[static_cast<std::uint32_t>(ram_[IO_SCREEN_PAGE]) << 16];
            texture_.update(nullptr, pixels, SCREEN_W);
        }

        renderer_.clear();

        if (displayHelp_) {
            print(4, 4, "Drop a BytePusher file in this");
            print(8, 12, "window to load and run it!");
            print(4, 28, "Press ENTER to switch between");
            print(8, 36, "positional and symbolic input.");
        } else {
            renderer_.drawTexture(texture_, nullptr, nullptr);
        }

        if (statusTicks_ > 0) {
            if (updated) {
                statusTicks_--;
            }
            print(4, SCREEN_H - 12, status_);
        }

        renderer_.present();

        return Result::CONTINUE;
    }

    Result event(Sdlx::Event const &event) override {
        switch (event.type()) {
        case SDL_EVENT_QUIT:
            return Result::SUCCESS;

        case SDL_EVENT_DROP_FILE:
            loadFile(event->drop.data);
            break;

        case SDL_EVENT_KEY_DOWN:
#ifndef SDL_PLATFORM_EMSCRIPTEN
            if (event->key.key == SDLK_ESCAPE) {
                return Result::SUCCESS;
            }
#endif
            if (event->key.key == SDLK_RETURN) {
                positionalInput_ = !positionalInput_;
                keystate_ = 0;
                if (positionalInput_) {
                    setStatus("switched to positional input");
                } else {
                    setStatus("switched to symbolic input");
                }
            }
            if (positionalInput_) {
                keystate_ |= scancode_mask(event->key.scancode);
            } else {
                keystate_ |= keycode_mask(event->key.key);
            }
            break;

        case SDL_EVENT_KEY_UP:
            if (positionalInput_) {
                keystate_ &= static_cast<std::uint16_t>(~scancode_mask(event->key.scancode));
            } else {
                keystate_ &= static_cast<std::uint16_t>(~keycode_mask(event->key.key));
            }
            break;

        default:
            break;
        }

        return Result::CONTINUE;
    }

    void quit(Result result) override {
        if (result == Result::FAILURE) {
            SDL_Log("Error: %s", SDL_GetError());
        }
    }

  private:
    std::uint16_t readU16(std::uint32_t addr) const {
        const std::uint8_t *ptr = &ram_[addr];
        return static_cast<std::uint16_t>((ptr[0] << 8) | ptr[1]);
    }

    std::uint32_t readU24(std::uint32_t addr) const {
        const std::uint8_t *ptr = &ram_[addr];
        return (static_cast<std::uint32_t>(ptr[0]) << 16) | (static_cast<std::uint32_t>(ptr[1]) << 8) |
               static_cast<std::uint32_t>(ptr[2]);
    }

    /* The format attribute leads because GCC rejects one after the declarator of a definition. this is argument 1. */
    SDL_PRINTF_VARARG_FUNC(2) void setStatus(const char *fmt, ...) {
        va_list args;
        va_start(args, fmt);
        SDL_vsnprintf(status_, sizeof(status_), fmt, args);
        va_end(args);
        status_[sizeof(status_) - 1] = 0;
        statusTicks_ = FRAMES_PER_SECOND * 3;
    }

    bool load(std::istream &stream) {
        displayHelp_ = true; // will set to false if load succeeds.

        std::fill(ram_.begin(), ram_.begin() + RAM_SIZE, 0);

        if (!stream) {
            return false;
        }

        // A file shorter than the RAM is fine: the read stops at the end of the file, which sets eofbit and failbit.
        stream.read(reinterpret_cast<char *>(ram_.data()), RAM_SIZE);
        bool const ok = !stream.bad();

        audiostream_.clear();

        displayHelp_ = !ok;
        return ok;
    }

    bool loadFile(const char *path) {
        std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
        if (load(file)) {
            setStatus("loaded %s", filename(path));
            return true;
        } else {
            setStatus("load failed: %s", filename(path));
            return false;
        }
    }

    void print(int x, int y, const char *str) {
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
        renderer_.drawDebugText(static_cast<float>(x + 1), static_cast<float>(y + 1), str);
        renderer_.setDrawColor(0xff, 0xff, 0xff, SDL_ALPHA_OPAQUE);
        renderer_.drawDebugText(static_cast<float>(x), static_cast<float>(y), str);
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    }

    Sdlx::Subsystem subsystems_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Palette palette_;
    Sdlx::Texture texture_;
    Sdlx::AudioStream audiostream_;
    std::vector<std::uint8_t> ram_ = std::vector<std::uint8_t>(RAM_SIZE + 8);
    std::chrono::steady_clock::time_point lastTick_;
    std::chrono::steady_clock::duration tickAcc_{};
    char status_[SCREEN_W / 8] = {};
    int statusTicks_ = 0;
    std::uint16_t keystate_ = 0;
    bool displayHelp_ = true;
    bool positionalInput_ = false;
};

SDLX_APPLICATION_MAIN(BytePusherApp)
