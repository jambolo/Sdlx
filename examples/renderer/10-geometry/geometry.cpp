/*
 * This example creates a window and a renderer, and then draws some geometry
 * (arbitrary polygons) to it every frame.
 *
 * This code is public domain. Feel free to use it for any purpose!
 */

#include <Sdlx/ApplicationMain.h> /* provides main() and runs the application */
#include <Sdlx/Renderer.h>
#include <Sdlx/Sdlx.h>
#include <Sdlx/Session.h>
#include <Sdlx/Subsystem.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 640;
constexpr int WINDOW_HEIGHT = 480;

/* Everything the program needs lives in the application, which is created at startup and destroyed at shutdown. The
   members are declared in the order they must be created: they are destroyed in reverse. When the window is closed,
   Application's default event handler ends the program. */
class GeometryApp : public Sdlx::Application {
  public:
    /* This function runs once at startup. */
    Result init(std::vector<std::string> const &) override {
        Sdlx::Session::setAppMetadata("Example Renderer Geometry", "1.0", "com.example.renderer-geometry");

        video_ = Sdlx::Subsystem(Sdlx::InitFlags::VIDEO);
        if (!video_) {
            SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
            return Result::FAILURE;
        }

        if (!Sdlx::Renderer::createWithWindow("examples/renderer/geometry", WINDOW_WIDTH, WINDOW_HEIGHT,
                                              Sdlx::Window::Flags::RESIZABLE, window_, renderer_)) {
            SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
            return Result::FAILURE;
        }
        renderer_.setLogicalPresentation(WINDOW_WIDTH, WINDOW_HEIGHT, Sdlx::Renderer::LogicalPresentation::LETTERBOX);

        /* Textures are pixel data that we upload to the video hardware for fast drawing. Lots of 2D
           engines refer to these as "sprites." We'll do a static texture (upload once, draw many
           times) with data from a bitmap file. */
        std::string const pngPath = std::string(SDL_GetBasePath() ? SDL_GetBasePath() : "") + "sample.png";
        texture_ = Sdlx::loadTexture(renderer_, pngPath.c_str());
        if (!texture_) {
            SDL_Log("Couldn't load texture: %s", SDL_GetError());
            return Result::FAILURE;
        }

        return Result::CONTINUE; /* carry on with the program! */
    }

    /* This function runs once per frame, and is the heart of the program. */
    Result iterate() override {
        const std::int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start_)
                .count(); /* milliseconds since the program started. */

        /* we'll have the triangle grow and shrink over a few seconds. */
        const float direction = ((now % 2000) >= 1000) ? 1.0f : -1.0f;
        const float scale = (static_cast<float>(static_cast<int>(now % 1000) - 500) / 500.0f) * direction;
        const float size = 200.0f + (200.0f * scale);

        std::array<SDL_Vertex, 4> vertices{};

        /* as you can see from this, rendering draws over whatever was drawn before it. */
        renderer_.setDrawColor(0, 0, 0, SDL_ALPHA_OPAQUE); /* black, full alpha */
        renderer_.clear();                                 /* start with a blank canvas. */

        /* Draw a single triangle with a different color at each vertex. Center this one and make it grow and shrink. */
        /* You always draw triangles with this, but you can string triangles together to form polygons. */
        vertices[0].position.x = static_cast<float>(WINDOW_WIDTH) / 2.0f;
        vertices[0].position.y = (static_cast<float>(WINDOW_HEIGHT) - size) / 2.0f;
        vertices[0].color.r = 1.0f;
        vertices[0].color.a = 1.0f;
        vertices[1].position.x = (static_cast<float>(WINDOW_WIDTH) + size) / 2.0f;
        vertices[1].position.y = (static_cast<float>(WINDOW_HEIGHT) + size) / 2.0f;
        vertices[1].color.g = 1.0f;
        vertices[1].color.a = 1.0f;
        vertices[2].position.x = (static_cast<float>(WINDOW_WIDTH) - size) / 2.0f;
        vertices[2].position.y = (static_cast<float>(WINDOW_HEIGHT) + size) / 2.0f;
        vertices[2].color.b = 1.0f;
        vertices[2].color.a = 1.0f;

        renderer_.drawGeometry(Sdlx::Texture(), vertices.data(), 3, nullptr, 0);

        /* you can also map a texture to the geometry! Texture coordinates go from 0.0f to 1.0f. That will be the
           location in the texture bound to this vertex. */
        vertices = {};
        vertices[0].position.x = 10.0f;
        vertices[0].position.y = 10.0f;
        vertices[0].color.r = vertices[0].color.g = vertices[0].color.b = vertices[0].color.a = 1.0f;
        vertices[0].tex_coord.x = 0.0f;
        vertices[0].tex_coord.y = 0.0f;
        vertices[1].position.x = 150.0f;
        vertices[1].position.y = 10.0f;
        vertices[1].color.r = vertices[1].color.g = vertices[1].color.b = vertices[1].color.a = 1.0f;
        vertices[1].tex_coord.x = 1.0f;
        vertices[1].tex_coord.y = 0.0f;
        vertices[2].position.x = 10.0f;
        vertices[2].position.y = 150.0f;
        vertices[2].color.r = vertices[2].color.g = vertices[2].color.b = vertices[2].color.a = 1.0f;
        vertices[2].tex_coord.x = 0.0f;
        vertices[2].tex_coord.y = 1.0f;

        renderer_.drawGeometry(texture_, vertices.data(), 3, nullptr, 0);

        /* Did that only draw half of the texture? You can do multiple triangles sharing some vertices,
           using indices, to get the whole thing on the screen: */

        /* Let's just move this over so it doesn't overlap... */
        for (int i = 0; i < 3; i++) {
            vertices[i].position.x += 450;
        }

        /* we need one more vertex, since the two triangles can share two of them. */
        vertices[3].position.x = 600.0f;
        vertices[3].position.y = 150.0f;
        vertices[3].color.r = vertices[3].color.g = vertices[3].color.b = vertices[3].color.a = 1.0f;
        vertices[3].tex_coord.x = 1.0f;
        vertices[3].tex_coord.y = 1.0f;

        /* And an index to tell it to reuse some of the vertices between triangles... */
        /* 4 vertices, but 6 actual places they used. Indices need less bandwidth to transfer and can reorder vertices
         * easily! */
        static constexpr std::array<int, 6> indices{0, 1, 2, 1, 2, 3};
        renderer_.drawGeometry(texture_, vertices.data(), 4, indices.data(), static_cast<int>(indices.size()));

        renderer_.present(); /* put it all on the screen! */

        return Result::CONTINUE; /* carry on with the program! */
    }

  private:
    Sdlx::Subsystem video_;
    Sdlx::Window window_;
    Sdlx::Renderer renderer_;
    Sdlx::Texture texture_;
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now(); /* when the program started. */
};

SDLX_APPLICATION_MAIN(GeometryApp)
