/*
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Hints.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Window.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

constexpr int MAP_BOX_SCALE = 16;
constexpr int MAP_BOX_EDGES_LEN = 12 + MAP_BOX_SCALE * 2;
constexpr int MAX_PLAYER_COUNT = 4;
constexpr int CIRCLE_DRAW_SIDES = 32;
constexpr int CIRCLE_DRAW_SIDES_LEN = CIRCLE_DRAW_SIDES + 1;

struct Player {
    SDL_MouseID mouse;
    SDL_KeyboardID keyboard;
    double pos[3];
    double vel[3];
    unsigned int yaw;
    int pitch;
    float radius, height;
    unsigned char color[3];
    unsigned char wasd;
};

using Players = std::array<Player, MAX_PLAYER_COUNT>;
using Edges = std::array<std::array<float, 6>, MAP_BOX_EDGES_LEN>;

static const struct {
    const char *key;
    const char *value;
} extended_metadata[] = {{SDL_PROP_APP_METADATA_URL_STRING, "https://examples.libsdl.org/SDL3/demo/02-woodeneye-008/"},
                         {SDL_PROP_APP_METADATA_CREATOR_STRING, "SDL team"},
                         {SDL_PROP_APP_METADATA_COPYRIGHT_STRING, "Placed in the public domain"},
                         {SDL_PROP_APP_METADATA_TYPE_STRING, "game"}};

static int whoseMouse(SDL_MouseID mouse, const Players &players, int players_len) {
    for (int i = 0; i < players_len; i++) {
        if (players[i].mouse == mouse)
            return i;
    }
    return -1;
}

static int whoseKeyboard(SDL_KeyboardID keyboard, const Players &players, int players_len) {
    for (int i = 0; i < players_len; i++) {
        if (players[i].keyboard == keyboard)
            return i;
    }
    return -1;
}

static void shoot(int shooter, Players &players, int players_len) {
    double x0 = players[shooter].pos[0];
    double y0 = players[shooter].pos[1];
    double z0 = players[shooter].pos[2];
    double bin_rad = SDL_PI_D / 2147483648.0;
    double yaw_rad = bin_rad * players[shooter].yaw;
    double pitch_rad = bin_rad * players[shooter].pitch;
    double cos_yaw = std::cos(yaw_rad);
    double sin_yaw = std::sin(yaw_rad);
    double cos_pitch = std::cos(pitch_rad);
    double sin_pitch = std::sin(pitch_rad);
    double vx = -sin_yaw * cos_pitch;
    double vy = sin_pitch;
    double vz = -cos_yaw * cos_pitch;
    for (int i = 0; i < players_len; i++) {
        if (i == shooter)
            continue;
        Player *target = &(players[i]);
        int hit = 0;
        for (int j = 0; j < 2; j++) {
            double r = target->radius;
            double h = target->height;
            double dx = target->pos[0] - x0;
            double dy = target->pos[1] - y0 + (j == 0 ? 0 : r - h);
            double dz = target->pos[2] - z0;
            double vd = vx * dx + vy * dy + vz * dz;
            double dd = dx * dx + dy * dy + dz * dz;
            double vv = vx * vx + vy * vy + vz * vz;
            double rr = r * r;
            if (vd < 0)
                continue;
            if (vd * vd >= vv * (dd - rr))
                hit += 1;
        }
        if (hit) {
            target->pos[0] = static_cast<double>(MAP_BOX_SCALE * (SDL_rand(256) - 128)) / 256;
            target->pos[1] = static_cast<double>(MAP_BOX_SCALE * (SDL_rand(256) - 128)) / 256;
            target->pos[2] = static_cast<double>(MAP_BOX_SCALE * (SDL_rand(256) - 128)) / 256;
        }
    }
}

static void update(Players &players, int players_len, std::chrono::steady_clock::duration dt) {
    for (int i = 0; i < players_len; i++) {
        Player *player = &players[i];
        double rate = 6.0;
        double time = std::chrono::duration<double>(dt).count();
        double drag = std::exp(-time * rate);
        double diff = 1.0 - drag;
        double mult = 60.0;
        double grav = 25.0;
        double yaw = static_cast<double>(player->yaw);
        double rad = yaw * SDL_PI_D / 2147483648.0;
        double cos = std::cos(rad);
        double sin = std::sin(rad);
        unsigned char wasd = player->wasd;
        double dirX = (wasd & 8 ? 1.0 : 0.0) - (wasd & 2 ? 1.0 : 0.0);
        double dirZ = (wasd & 4 ? 1.0 : 0.0) - (wasd & 1 ? 1.0 : 0.0);
        double norm = dirX * dirX + dirZ * dirZ;
        double accX = mult * (norm == 0 ? 0 : (cos * dirX + sin * dirZ) / std::sqrt(norm));
        double accZ = mult * (norm == 0 ? 0 : (-sin * dirX + cos * dirZ) / std::sqrt(norm));
        double velX = player->vel[0];
        double velY = player->vel[1];
        double velZ = player->vel[2];
        player->vel[0] -= velX * diff;
        player->vel[1] -= grav * time;
        player->vel[2] -= velZ * diff;
        player->vel[0] += diff * accX / rate;
        player->vel[2] += diff * accZ / rate;
        player->pos[0] += (time - diff / rate) * accX / rate + diff * velX / rate;
        player->pos[1] += -0.5 * grav * time * time + velY * time;
        player->pos[2] += (time - diff / rate) * accZ / rate + diff * velZ / rate;
        double scale = static_cast<double>(MAP_BOX_SCALE);
        double bound = scale - player->radius;
        double posX = std::max(std::min(bound, player->pos[0]), -bound);
        double posY = std::max(std::min(bound, player->pos[1]), player->height - scale);
        double posZ = std::max(std::min(bound, player->pos[2]), -bound);
        if (player->pos[0] != posX)
            player->vel[0] = 0;
        if (player->pos[1] != posY)
            player->vel[1] = (wasd & 16) ? 8.4375 : 0;
        if (player->pos[2] != posZ)
            player->vel[2] = 0;
        player->pos[0] = posX;
        player->pos[1] = posY;
        player->pos[2] = posZ;
    }
}

static void drawCircle(Sdlx::Renderer &renderer, float r, float x, float y) {
    SDL_FPoint points[CIRCLE_DRAW_SIDES_LEN];
    for (int i = 0; i < CIRCLE_DRAW_SIDES_LEN; i++) {
        float ang = 2.0f * SDL_PI_F * static_cast<float>(i) / static_cast<float>(CIRCLE_DRAW_SIDES);
        points[i].x = x + r * std::cos(ang);
        points[i].y = y + r * std::sin(ang);
    }
    renderer.drawLines(points, CIRCLE_DRAW_SIDES_LEN);
}

static void drawClippedSegment(Sdlx::Renderer &renderer, float ax, float ay, float az, float bx, float by, float bz,
                               float x, float y, float z, float w) {
    if (az >= -w && bz >= -w)
        return;
    float dx = ax - bx;
    float dy = ay - by;
    if (az > -w) {
        float t = (-w - bz) / (az - bz);
        ax = bx + dx * t;
        ay = by + dy * t;
        az = -w;
    } else if (bz > -w) {
        float t = (-w - az) / (bz - az);
        bx = ax - dx * t;
        by = ay - dy * t;
        bz = -w;
    }
    ax = -z * ax / az;
    ay = -z * ay / az;
    bx = -z * bx / bz;
    by = -z * by / bz;
    renderer.drawLine(x + ax, y - ay, x + bx, y - by);
}

static void draw(Sdlx::Renderer &renderer, const Edges &edges, const Players &players, int players_len,
                 char const *debug_string) {
    int w, h;
    if (!renderer.getOutputSize(w, h)) {
        return;
    }
    renderer.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE);
    renderer.clear();
    if (players_len > 0) {
        float wf = static_cast<float>(w);
        float hf = static_cast<float>(h);
        int part_hor = players_len > 2 ? 2 : 1;
        int part_ver = players_len > 1 ? 2 : 1;
        float size_hor = wf / (static_cast<float>(part_hor));
        float size_ver = hf / (static_cast<float>(part_ver));
        for (int i = 0; i < players_len; i++) {
            const Player *player = &players[i];
            float mod_x = static_cast<float>(i % part_hor);
            float mod_y = static_cast<float>(i / part_hor);
            float hor_origin = (mod_x + 0.5f) * size_hor;
            float ver_origin = (mod_y + 0.5f) * size_ver;
            float cam_origin = static_cast<float>(0.5 * std::sqrt(size_hor * size_hor + size_ver * size_ver));
            float hor_offset = mod_x * size_hor;
            float ver_offset = mod_y * size_ver;
            SDL_Rect rect;
            rect.x = static_cast<int>(hor_offset);
            rect.y = static_cast<int>(ver_offset);
            rect.w = static_cast<int>(size_hor);
            rect.h = static_cast<int>(size_ver);
            Sdlx::Renderer::ClipRectGuard clip(renderer, &rect); /* clips this player's view until the next one */
            double x0 = player->pos[0];
            double y0 = player->pos[1];
            double z0 = player->pos[2];
            double bin_rad = SDL_PI_D / 2147483648.0;
            double yaw_rad = bin_rad * player->yaw;
            double pitch_rad = bin_rad * player->pitch;
            double cos_yaw = std::cos(yaw_rad);
            double sin_yaw = std::sin(yaw_rad);
            double cos_pitch = std::cos(pitch_rad);
            double sin_pitch = std::sin(pitch_rad);
            double mat[9] = {cos_yaw,
                             0,
                             -sin_yaw,
                             sin_yaw * sin_pitch,
                             cos_pitch,
                             cos_yaw * sin_pitch,
                             sin_yaw * cos_pitch,
                             -sin_pitch,
                             cos_yaw * cos_pitch};
            renderer.setDrawColor(64, 64, 64, 255);
            for (int k = 0; k < MAP_BOX_EDGES_LEN; k++) {
                const auto &line = edges[k];
                float ax =
                    static_cast<float>(mat[0] * (line[0] - x0) + mat[1] * (line[1] - y0) + mat[2] * (line[2] - z0));
                float ay =
                    static_cast<float>(mat[3] * (line[0] - x0) + mat[4] * (line[1] - y0) + mat[5] * (line[2] - z0));
                float az =
                    static_cast<float>(mat[6] * (line[0] - x0) + mat[7] * (line[1] - y0) + mat[8] * (line[2] - z0));
                float bx =
                    static_cast<float>(mat[0] * (line[3] - x0) + mat[1] * (line[4] - y0) + mat[2] * (line[5] - z0));
                float by =
                    static_cast<float>(mat[3] * (line[3] - x0) + mat[4] * (line[4] - y0) + mat[5] * (line[5] - z0));
                float bz =
                    static_cast<float>(mat[6] * (line[3] - x0) + mat[7] * (line[4] - y0) + mat[8] * (line[5] - z0));
                drawClippedSegment(renderer, ax, ay, az, bx, by, bz, hor_origin, ver_origin, cam_origin, 1);
            }
            for (int j = 0; j < players_len; j++) {
                if (i == j)
                    continue;
                const Player *target = &players[j];
                renderer.setDrawColor(target->color[0], target->color[1], target->color[2], 255);
                for (int k = 0; k < 2; k++) {
                    double rx = target->pos[0] - player->pos[0];
                    double ry =
                        target->pos[1] - player->pos[1] + (target->radius - target->height) * static_cast<float>(k);
                    double rz = target->pos[2] - player->pos[2];
                    double dx = mat[0] * rx + mat[1] * ry + mat[2] * rz;
                    double dy = mat[3] * rx + mat[4] * ry + mat[5] * rz;
                    double dz = mat[6] * rx + mat[7] * ry + mat[8] * rz;
                    double r_eff = target->radius * cam_origin / dz;
                    if (!(dz < 0))
                        continue;
                    drawCircle(renderer, static_cast<float>(r_eff),
                               static_cast<float>(hor_origin - cam_origin * dx / dz),
                               static_cast<float>(ver_origin + cam_origin * dy / dz));
                }
            }
            renderer.setDrawColor(255, 255, 255, 255);
            renderer.drawLine(hor_origin, ver_origin - 10, hor_origin, ver_origin + 10);
            renderer.drawLine(hor_origin - 10, ver_origin, hor_origin + 10, ver_origin);
        }
    }
    renderer.setDrawColor(255, 255, 255, 255);
    renderer.drawDebugText(0, 0, debug_string);
    renderer.present();
}

static void initPlayers(Players &players) {
    for (int i = 0; i < static_cast<int>(players.size()); i++) {
        players[i].pos[0] = 8.0 * (i & 1 ? -1.0 : 1.0);
        players[i].pos[1] = 0;
        players[i].pos[2] = 8.0 * (i & 1 ? -1.0 : 1.0) * (i & 2 ? -1.0 : 1.0);
        players[i].vel[0] = 0;
        players[i].vel[1] = 0;
        players[i].vel[2] = 0;
        players[i].yaw = 0x20000000 + (i & 1 ? 0x80000000 : 0) + (i & 2 ? 0x40000000 : 0);
        players[i].pitch = -0x08000000;
        players[i].radius = 0.5f;
        players[i].height = 1.5f;
        players[i].wasd = 0;
        players[i].mouse = 0;
        players[i].keyboard = 0;
        players[i].color[0] = (1 << (i / 2)) & 2 ? 0 : 0xff;
        players[i].color[1] = (1 << (i / 2)) & 1 ? 0 : 0xff;
        players[i].color[2] = (1 << (i / 2)) & 4 ? 0 : 0xff;
        for (auto &c : players[i].color) {
            c = (i & 1) ? c : static_cast<unsigned char>(~c);
        }
    }
}

static void initEdges(int scale, Edges &edges) {
    const float r = static_cast<float>(scale);
    const int map[24] = {0, 1, 1, 3, 3, 2, 2, 0, 7, 6, 6, 4, 4, 5, 5, 7, 6, 2, 3, 7, 0, 4, 5, 1};
    for (int i = 0; i < 12; i++) {
        for (int j = 0; j < 3; j++) {
            edges[i][j + 0] = (map[i * 2 + 0] & (1 << j) ? r : -r);
            edges[i][j + 3] = (map[i * 2 + 1] & (1 << j) ? r : -r);
        }
    }
    for (int i = 0; i < scale; i++) {
        float d = static_cast<float>(i * 2);
        for (int j = 0; j < 2; j++) {
            edges[i + 12][3 * j + 0] = j ? r : -r;
            edges[i + 12][3 * j + 1] = -r;
            edges[i + 12][3 * j + 2] = d - r;
            edges[i + 12 + scale][3 * j + 0] = d - r;
            edges[i + 12 + scale][3 * j + 1] = -r;
            edges[i + 12 + scale][3 * j + 2] = j ? r : -r;
        }
    }
}

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. */
class WoodeneyeApp : public Sdlx::Application {
  public:
    Result init(std::vector<std::string> const &) override {
        if (!Sdlx::Session::setAppMetadata("Example splitscreen shooter game", "1.0", "com.example.woodeneye-008")) {
            return Result::FAILURE;
        }
        for (auto const &metadata : extended_metadata) {
            if (!Sdlx::Session::setAppMetadataProperty(metadata.key, metadata.value)) {
                return Result::FAILURE;
            }
        }

        /* The hint must be set before video starts, because the Subsystem initializes it. */
        Sdlx::Hints::set(SDL_HINT_WINDOWS_RAW_KEYBOARD, "1", Sdlx::Hints::Priority::OVERRIDE);

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            return Result::FAILURE;
        }
        if (!Sdlx::Renderer::createWithWindow("examples/demo/woodeneye-008", 640, 480, Sdlx::Window::Flags::RESIZABLE,
                                              window_, renderer_)) {
            return Result::FAILURE;
        }

        playerCount_ = 1;
        initPlayers(players_);
        initEdges(MAP_BOX_SCALE, edges_);
        debugString_[0] = 0;

        renderer_.setVSync(Sdlx::Renderer::VSYNC_DISABLED);
        window_.setRelativeMouseMode(true);

        return Result::CONTINUE;
    }

    Result event(Sdlx::Event const &event) override {
        Players &players = players_;
        int player_count = playerCount_;
        switch (event.type()) {
        case SDL_EVENT_QUIT:
            return Result::SUCCESS;
        case SDL_EVENT_MOUSE_REMOVED:
            for (int i = 0; i < player_count; i++) {
                if (players[i].mouse == event->mdevice.which) {
                    players[i].mouse = 0;
                }
            }
            break;
        case SDL_EVENT_KEYBOARD_REMOVED:
            for (int i = 0; i < player_count; i++) {
                if (players[i].keyboard == event->kdevice.which) {
                    players[i].keyboard = 0;
                }
            }
            break;
        case SDL_EVENT_MOUSE_MOTION: {
            SDL_MouseID id = event->motion.which;
            int index = whoseMouse(id, players, player_count);
            if (index >= 0) {
                players[index].yaw -= static_cast<unsigned int>(static_cast<int>(event->motion.xrel) * 0x00080000);
                players[index].pitch =
                    std::max(-0x40000000, std::min(0x40000000, players[index].pitch -
                                                                   static_cast<int>(event->motion.yrel) * 0x00080000));
            } else if (id) {
                for (int i = 0; i < MAX_PLAYER_COUNT; i++) {
                    if (players[i].mouse == 0) {
                        players[i].mouse = id;
                        playerCount_ = std::max(playerCount_, i + 1);
                        break;
                    }
                }
            }
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN: {
            SDL_MouseID id = event->button.which;
            int index = whoseMouse(id, players, player_count);
            if (index >= 0) {
                shoot(index, players, player_count);
            }
            break;
        }
        case SDL_EVENT_KEY_DOWN: {
            SDL_Scancode scancode = event->key.scancode;
            SDL_KeyboardID id = event->key.which;
            int index = whoseKeyboard(id, players, player_count);
            if (index >= 0) {
                if (scancode == SDL_SCANCODE_W)
                    players[index].wasd |= 1;
                if (scancode == SDL_SCANCODE_A)
                    players[index].wasd |= 2;
                if (scancode == SDL_SCANCODE_S)
                    players[index].wasd |= 4;
                if (scancode == SDL_SCANCODE_D)
                    players[index].wasd |= 8;
                if (scancode == SDL_SCANCODE_SPACE)
                    players[index].wasd |= 16;
            } else if (id) {
                for (int i = 0; i < MAX_PLAYER_COUNT; i++) {
                    if (players[i].keyboard == 0) {
                        players[i].keyboard = id;
                        playerCount_ = std::max(playerCount_, i + 1);
                        break;
                    }
                }
            }
            break;
        }
        case SDL_EVENT_KEY_UP: {
            SDL_Scancode scancode = event->key.scancode;
            SDL_KeyboardID id = event->key.which;
#ifndef SDL_PLATFORM_EMSCRIPTEN
            if (scancode == SDL_SCANCODE_ESCAPE)
                return Result::SUCCESS;
#endif
            int index = whoseKeyboard(id, players, player_count);
            if (index >= 0) {
                if (scancode == SDL_SCANCODE_W)
                    players[index].wasd &= 30;
                if (scancode == SDL_SCANCODE_A)
                    players[index].wasd &= 29;
                if (scancode == SDL_SCANCODE_S)
                    players[index].wasd &= 27;
                if (scancode == SDL_SCANCODE_D)
                    players[index].wasd &= 23;
                if (scancode == SDL_SCANCODE_SPACE)
                    players[index].wasd &= 15;
            }
            break;
        }
        default:
            break;
        }
        return Result::CONTINUE;
    }

    Result iterate() override {
        const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
        update(players_, playerCount_, now - past_);
        draw(renderer_, edges_, players_, playerCount_, debugString_);
        if (now - last_ >= std::chrono::seconds{1}) {
            last_ = now;
            SDL_snprintf(debugString_, sizeof(debugString_), "%" SDL_PRIu64 " fps", accu_);
            accu_ = 0;
        }
        past_ = now;
        accu_ += 1;
        const std::chrono::steady_clock::duration elapsed = std::chrono::steady_clock::now() - now;
        if (elapsed < std::chrono::milliseconds{1}) {
            std::this_thread::sleep_for(std::chrono::milliseconds{1} - elapsed);
        }
        return Result::CONTINUE;
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    int playerCount_ = 0;
    Players players_{};
    Edges edges_{};
    char debugString_[32] = {};
    std::uint64_t accu_ = 0;
    std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point past_ = std::chrono::steady_clock::now();
};

SDLX_APPLICATION_MAIN(WoodeneyeApp)
