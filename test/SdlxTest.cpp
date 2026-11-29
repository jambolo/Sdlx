// Tests for the helpers in Sdlx.h. These run headless:
// they use in-memory surfaces and the SDL event queue, and never create a
// window.

#include <Sdlx/Sdlx.h>
#include <Sdlx/Surface.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace
{

struct Pixel
{
    Uint8 r, g, b;
    bool operator==(Pixel const &o) const
    {
        return r == o.r && g == o.g && b == o.b;
    }
};

std::ostream &operator<<(std::ostream &os, Pixel const &p)
{
    return os << "(" << int(p.r) << "," << int(p.g) << "," << int(p.b) << ")";
}

constexpr Pixel BLACK = {0, 0, 0};
constexpr Pixel RED = {255, 0, 0};
constexpr Pixel GREEN = {0, 255, 0};
constexpr Pixel BLUE = {0, 0, 255};
constexpr Pixel MAGENTA = {255, 0, 255};

SDL_Surface *newSurface(int w, int h, Pixel fill)
{
    SDL_Surface *s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (s != nullptr)
    {
        SDL_FillSurfaceRect(s, nullptr, SDL_MapSurfaceRGB(s, fill.r, fill.g, fill.b));
    }
    return s;
}

void fill(SDL_Surface *s, SDL_Rect rect, Pixel p)
{
    SDL_FillSurfaceRect(s, &rect, SDL_MapSurfaceRGB(s, p.r, p.g, p.b));
}

Pixel at(SDL_Surface *s, int x, int y)
{
    Pixel p = {0, 0, 0};
    Uint8 a;
    EXPECT_TRUE(SDL_ReadSurfacePixel(s, x, y, &p.r, &p.g, &p.b, &a)) << SDL_GetError();
    return p;
}

// Owns a surface for the duration of a test
struct SurfacePtr
{
    explicit SurfacePtr(SDL_Surface *s = nullptr) : surface(s)
    {
    }
    ~SurfacePtr()
    {
        SDL_DestroySurface(surface);
    }
    SurfacePtr(SurfacePtr const &) = delete;
    SurfacePtr &operator=(SurfacePtr const &) = delete;
    SDL_Surface *get() const
    {
        return surface;
    }
    SDL_Surface *surface;
};

// A temporary file path that is removed when the object goes out of scope
struct TempFile
{
    explicit TempFile(std::string const &name) : path((std::filesystem::temp_directory_path() / name).string())
    {
    }
    ~TempFile()
    {
        std::remove(path.c_str());
    }
    std::string path;
};

// A 3x3 blue 8-bit RGB PNG file. It is embedded so that the tests need no PNG
// writer (SDL_SavePNG requires SDL 3.4).
unsigned char const BLUE_3X3_PNG[] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
    0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x08, 0x02, 0x00, 0x00, 0x00, 0xd9, 0x4a, 0x22, 0xe8, 0x00, 0x00, 0x00,
    0x0f, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0x63, 0x60, 0x60, 0xf8, 0x0f, 0x43, 0x98, 0x2c, 0x00, 0x7d, 0xa0,
    0x08, 0xf8, 0xa6, 0x20, 0x7f, 0x64, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82,
};

bool writeFile(std::string const &path, unsigned char const *data, size_t size)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<char const *>(data), std::streamsize(size));
    return file.good();
}

// Saves an 8-bit paletted BMP that is one pixel high and has one pixel for each
// palette entry: pixel i has the color palette[i].
bool savePalettedBmp(std::string const &path, std::vector<SDL_Color> const &palette)
{
    SurfacePtr surface(SDL_CreateSurface(int(palette.size()), 1, SDL_PIXELFORMAT_INDEX8));
    if (surface.get() == nullptr)
    {
        return false;
    }

    SDL_Palette *p = SDL_CreateSurfacePalette(surface.get());
    if (p == nullptr || !SDL_SetPaletteColors(p, palette.data(), 0, int(palette.size())))
    {
        return false;
    }

    Uint8 *pixels = static_cast<Uint8 *>(surface.get()->pixels);
    for (size_t i = 0; i < palette.size(); ++i)
    {
        pixels[i] = Uint8(i);
    }

    return SDL_SaveBMP(surface.get(), path.c_str());
}

} // anonymous namespace

static_assert(std::is_same_v<decltype(Sdlx::loadSurface("")), Sdlx::Surface>);
static_assert(std::is_same_v<decltype(Sdlx::loadColorKeyedSurface("", SDL_Color{0, 0, 0, 255})), Sdlx::Surface>);

/********************************************************************************************************************/
/* Image loading */
/********************************************************************************************************************/

TEST(LoadSurfaceTest, LoadsBmp)
{
    SurfacePtr source(newSurface(4, 2, RED));
    fill(source.get(), SDL_Rect{2, 0, 2, 2}, GREEN);
    TempFile file("sdlx_test_load.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_EQ(image.get()->w, 4);
    EXPECT_EQ(image.get()->h, 2);
    EXPECT_EQ(at(image.get(), 0, 0), RED);
    EXPECT_EQ(at(image.get(), 3, 1), GREEN);
}

TEST(LoadSurfaceTest, LoadsPng)
{
    TempFile file("sdlx_test_load.png");
    ASSERT_TRUE(writeFile(file.path, BLUE_3X3_PNG, sizeof(BLUE_3X3_PNG)));

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_EQ(image.get()->w, 3);
    EXPECT_EQ(image.get()->h, 3);
    EXPECT_EQ(at(image.get(), 1, 1), BLUE);
}

TEST(LoadSurfaceTest, MissingFileReturnsNull)
{
    SDL_ClearError();
    Sdlx::Surface image = Sdlx::loadSurface("this/file/does/not/exist.png");

    EXPECT_FALSE(image);
    EXPECT_EQ(image.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadSurfaceTest, ReturnsAnOwner)
{
    SurfacePtr source(newSurface(2, 1, RED));
    TempFile file("sdlx_test_load_owner.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadSurface(file.path.c_str());

    ASSERT_TRUE(image) << SDL_GetError();
    EXPECT_TRUE(image.owns());
    EXPECT_EQ(image->refcount, 1);
}

TEST(LoadColorKeyedSurfaceTest, SetsColorKey)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    TempFile file("sdlx_test_key.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_TRUE(SDL_SurfaceHasColorKey(image.get()));

    Uint32 key = 0;
    ASSERT_TRUE(SDL_GetSurfaceColorKey(image.get(), &key));
    EXPECT_EQ(key, SDL_MapSurfaceRGB(image.get(), 255, 0, 255));
}

TEST(LoadColorKeyedSurfaceTest, KeyedPixelsAreNotBlitted)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    fill(source.get(), SDL_Rect{1, 0, 1, 1}, RED);
    TempFile file("sdlx_test_keyblit.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(2, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), BLUE); // the key color is transparent
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
}

TEST(LoadColorKeyedSurfaceTest, PalettedImageIsConvertedToTrueColor)
{
    TempFile file("sdlx_test_palette.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path, {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}})) << SDL_GetError();

    // Check that the file really is loaded as a paletted surface, or the other
    // paletted tests would prove nothing.
    Sdlx::Surface plain = Sdlx::loadSurface(file.path.c_str());
    ASSERT_NE(plain.get(), nullptr) << SDL_GetError();
    ASSERT_TRUE(SDL_ISPIXELFORMAT_INDEXED(plain.get()->format));

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_NE(image.get(), nullptr) << SDL_GetError();
    EXPECT_FALSE(SDL_ISPIXELFORMAT_INDEXED(image.get()->format));
    EXPECT_TRUE(SDL_SurfaceHasColorKey(image.get()));
    EXPECT_EQ(image.get()->w, 2);
    EXPECT_EQ(image.get()->h, 1);
}

TEST(LoadColorKeyedSurfaceTest, PalettedImageWithoutTheKeyColorHasNoTransparentPixels)
{
    // Pink is the palette entry nearest to the magenta key, but it is not the key
    constexpr Pixel PINK = {255, 0, 200};
    TempFile file("sdlx_test_palette_nokey.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path, {SDL_Color{255, 0, 200, 255}, SDL_Color{255, 0, 0, 255}})) << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(2, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), PINK);
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
}

TEST(LoadColorKeyedSurfaceTest, EveryPaletteEntryOfTheKeyColorIsTransparent)
{
    TempFile file("sdlx_test_palette_twice.bmp");
    ASSERT_TRUE(savePalettedBmp(file.path,
                                {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}, SDL_Color{255, 0, 255, 255}}))
        << SDL_GetError();

    Sdlx::Surface image = Sdlx::loadColorKeyedSurface(file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(image.get(), nullptr) << SDL_GetError();

    SurfacePtr dst(newSurface(3, 1, BLUE));
    ASSERT_TRUE(SDL_BlitSurface(image.get(), nullptr, dst.get(), nullptr)) << SDL_GetError();

    EXPECT_EQ(at(dst.get(), 0, 0), BLUE);
    EXPECT_EQ(at(dst.get(), 1, 0), RED);
    EXPECT_EQ(at(dst.get(), 2, 0), BLUE);
}

TEST(LoadColorKeyedSurfaceTest, MissingFileReturnsNull)
{
    SDL_ClearError();
    Sdlx::Surface image = Sdlx::loadColorKeyedSurface("this/file/does/not/exist.png", SDL_Color{0, 0, 0, 255});

    EXPECT_FALSE(image);
    EXPECT_EQ(image.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadColorKeyedSurfaceTest, ReturnsAnOwner)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    TempFile trueColorFile("sdlx_test_key_owner.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), trueColorFile.path.c_str())) << SDL_GetError();
    TempFile palettedFile("sdlx_test_key_owner_palette.bmp");
    ASSERT_TRUE(savePalettedBmp(palettedFile.path, {SDL_Color{255, 0, 255, 255}, SDL_Color{255, 0, 0, 255}}))
        << SDL_GetError();

    Sdlx::Surface trueColor = Sdlx::loadColorKeyedSurface(trueColorFile.path.c_str(), SDL_Color{255, 0, 255, 255});
    Sdlx::Surface paletted = Sdlx::loadColorKeyedSurface(palettedFile.path.c_str(), SDL_Color{255, 0, 255, 255});

    ASSERT_TRUE(trueColor) << SDL_GetError();
    EXPECT_TRUE(trueColor.owns());
    EXPECT_EQ(trueColor->refcount, 1);
    EXPECT_TRUE(trueColor.hasColorKey());

    ASSERT_TRUE(paletted) << SDL_GetError();
    EXPECT_TRUE(paletted.owns());
    EXPECT_EQ(paletted->refcount, 1);
    EXPECT_TRUE(paletted.hasColorKey());
}

/********************************************************************************************************************/
/* Texture loading */
/********************************************************************************************************************/

namespace
{

// Clears the target to opaque black, draws the whole texture at (0, 0) as 4x2 pixels, and flushes
void drawOnBlack(Sdlx::Renderer &renderer, Sdlx::Texture const &texture)
{
    ASSERT_TRUE(renderer.setDrawColor(BLACK.r, BLACK.g, BLACK.b, 255)) << SDL_GetError();
    ASSERT_TRUE(renderer.clear()) << SDL_GetError();
    SDL_FRect dst = {0.0f, 0.0f, 4.0f, 2.0f};
    ASSERT_TRUE(renderer.drawTexture(texture, nullptr, &dst)) << SDL_GetError();
    ASSERT_TRUE(renderer.flush()) << SDL_GetError();
}

} // anonymous namespace

TEST(LoadTextureTest, LoadsBmp)
{
    SurfacePtr source(newSurface(4, 2, RED));
    fill(source.get(), SDL_Rect{2, 0, 2, 2}, GREEN);
    TempFile file("sdlx_test_load_texture.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer renderer(target);
    ASSERT_NE(renderer.get(), nullptr) << SDL_GetError();

    Sdlx::Texture texture = Sdlx::loadTexture(renderer, file.path.c_str());
    ASSERT_NE(texture.get(), nullptr) << SDL_GetError();
    drawOnBlack(renderer, texture);

    EXPECT_EQ(at(target.get(), 0, 0), RED);
    EXPECT_EQ(at(target.get(), 1, 1), RED);
    EXPECT_EQ(at(target.get(), 2, 0), GREEN);
    EXPECT_EQ(at(target.get(), 3, 1), GREEN);
    EXPECT_EQ(at(target.get(), 5, 5), BLACK);
}

TEST(LoadTextureTest, MissingFileReturnsEmptyTexture)
{
    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer renderer(target);
    ASSERT_NE(renderer.get(), nullptr) << SDL_GetError();

    SDL_ClearError();
    Sdlx::Texture texture = Sdlx::loadTexture(renderer, "this/file/does/not/exist.png");

    EXPECT_EQ(texture.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadTextureTest, EmptyRendererReturnsEmptyTexture)
{
    SurfacePtr source(newSurface(2, 1, RED));
    TempFile file("sdlx_test_load_texture_norenderer.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Renderer renderer;
    SDL_ClearError();
    Sdlx::Texture texture = Sdlx::loadTexture(renderer, file.path.c_str());

    EXPECT_EQ(texture.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
}

TEST(LoadTextureTest, TextureBelongsToTheRenderer)
{
    SurfacePtr source(newSurface(2, 1, RED));
    TempFile file("sdlx_test_load_texture_owner.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer renderer(target);
    ASSERT_NE(renderer.get(), nullptr) << SDL_GetError();

    Sdlx::Texture texture = Sdlx::loadTexture(renderer, file.path.c_str());

    ASSERT_NE(texture.get(), nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_GetRendererFromTexture(texture.get()), renderer.get());
    EXPECT_EQ(texture.get()->refcount, 1);
}

TEST(LoadTextureColorKeyedTest, KeyedPixelsAreTransparent)
{
    SurfacePtr source(newSurface(4, 2, MAGENTA));
    fill(source.get(), SDL_Rect{2, 0, 2, 2}, RED);
    TempFile file("sdlx_test_load_texture_key.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer renderer(target);
    ASSERT_NE(renderer.get(), nullptr) << SDL_GetError();

    Sdlx::Texture texture = Sdlx::loadColorKeyedTexture(renderer, file.path.c_str(), SDL_Color{255, 0, 255, 255});
    ASSERT_NE(texture.get(), nullptr) << SDL_GetError();

    SDL_BlendMode mode = SDL_BLENDMODE_NONE;
    ASSERT_TRUE(SDL_GetTextureBlendMode(texture.get(), &mode)) << SDL_GetError();
    EXPECT_EQ(mode, SDL_BLENDMODE_BLEND);

    drawOnBlack(renderer, texture);

    EXPECT_EQ(at(target.get(), 0, 0), BLACK);
    EXPECT_EQ(at(target.get(), 1, 1), BLACK);
    EXPECT_EQ(at(target.get(), 2, 0), RED);
    EXPECT_EQ(at(target.get(), 3, 1), RED);
}

TEST(LoadTextureColorKeyedTest, MissingFileReturnsEmptyTexture)
{
    Sdlx::Surface target(8, 8, SDL_PIXELFORMAT_RGBA32);
    Sdlx::Renderer renderer(target);
    ASSERT_NE(renderer.get(), nullptr) << SDL_GetError();

    SDL_ClearError();
    Sdlx::Texture texture =
        Sdlx::loadColorKeyedTexture(renderer, "this/file/does/not/exist.png", SDL_Color{255, 0, 255, 255});

    EXPECT_EQ(texture.get(), nullptr);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(LoadTextureColorKeyedTest, EmptyRendererReturnsEmptyTexture)
{
    SurfacePtr source(newSurface(2, 1, MAGENTA));
    TempFile file("sdlx_test_load_texture_key_norenderer.bmp");
    ASSERT_TRUE(SDL_SaveBMP(source.get(), file.path.c_str())) << SDL_GetError();

    Sdlx::Renderer renderer;
    SDL_ClearError();
    Sdlx::Texture texture = Sdlx::loadColorKeyedTexture(renderer, file.path.c_str(), SDL_Color{255, 0, 255, 255});

    EXPECT_EQ(texture.get(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
}

/********************************************************************************************************************/
/* eventLoop */
/********************************************************************************************************************/

namespace
{

int g_events;
int g_idleCalls;
int g_stopAfter; // handler returns false after this many events (0 = until
                 // quit)

void pushEvent(Uint32 type)
{
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    ASSERT_TRUE(SDL_PushEvent(&e)) << SDL_GetError();
}

bool countingHandler(Sdlx::Event const &event)
{
    ++g_events;
    if (g_stopAfter > 0 && g_events >= g_stopAfter)
    {
        return false;
    }
    return event.type() != SDL_EVENT_QUIT;
}

bool idleThenQuit()
{
    ++g_idleCalls;
    if (g_idleCalls == 3)
    {
        pushEvent(SDL_EVENT_QUIT);
    }
    return true;
}

std::thread g_pusher; // pushes an event from another thread, after a delay

// Always asks not to be called again until after the next event. The first call
// arranges for an event to arrive later, and the first call after that event
// has been handled ends the loop.
bool idleUntilAnEventIsHandled()
{
    ++g_idleCalls;
    if (g_idleCalls == 1)
    {
        g_pusher = std::thread([] {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            SDL_Event e;
            SDL_zero(e);
            e.type = SDL_EVENT_USER;
            SDL_PushEvent(&e);
        });
    }
    if (g_events > 0)
    {
        pushEvent(SDL_EVENT_QUIT);
    }
    return false;
}

class EventLoopTest : public ::testing::Test
{
  protected:
    static void SetUpTestSuite()
    {
        ASSERT_TRUE(SDL_Init(SDL_INIT_EVENTS)) << SDL_GetError();
    }
    static void TearDownTestSuite()
    {
        SDL_Quit();
    }

    void SetUp() override
    {
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        g_events = 0;
        g_idleCalls = 0;
        g_stopAfter = 0;
    }
};

} // anonymous namespace

TEST_F(EventLoopTest, DefaultHandlerReturnsOnQuit)
{
    pushEvent(SDL_EVENT_QUIT);

    // This would hang if the quit event were not recognized
    EXPECT_TRUE(Sdlx::eventLoop());
}

// This test is not in the EventLoopTest suite, because it needs the SDL events
// subsystem to be shut down.
TEST(EventLoopWithoutEventsTest, ReturnsFalseWhenWaitingFails)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    // Waiting for an event fails when the events subsystem is not initialized.
    // The loop must report that instead of waiting forever.
    EXPECT_FALSE(Sdlx::eventLoop());
}

TEST(EventLoopWithoutEventsTest, ReturnsFalseWithAnIdleCallbackThatAlwaysWantsToBeCalled)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);

    // With an idle callback, the loop polls instead of waiting. No event can
    // arrive, so it must return instead of calling the callback forever.
    g_idleCalls = 0;
    EXPECT_FALSE(Sdlx::eventLoop(nullptr, [] {
        ++g_idleCalls;
        return true;
    }));
    EXPECT_EQ(g_idleCalls, 0);
}

TEST_F(EventLoopTest, HandlerSeesEveryEventUntilQuit)
{
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_QUIT);

    Sdlx::eventLoop(countingHandler);

    EXPECT_EQ(g_events, 4);
}

TEST_F(EventLoopTest, HandlerReturningFalseStopsTheLoop)
{
    g_stopAfter = 2;
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);

    Sdlx::eventLoop(countingHandler);

    EXPECT_EQ(g_events, 2);
}

TEST_F(EventLoopTest, IdleCallbackRunsWhenThereAreNoEvents)
{
    Sdlx::eventLoop(nullptr, idleThenQuit);

    EXPECT_EQ(g_idleCalls, 3);
}

TEST_F(EventLoopTest, IdleCallbackReturningFalseIsNotCalledAgainUntilNextEvent)
{
    // After the first idle call returns false, the loop must block until the
    // event from the other thread arrives. If it kept calling the idle callback
    // instead, the callback would be called many times during the delay.
    Sdlx::eventLoop(countingHandler, idleUntilAnEventIsHandled);
    g_pusher.join();

    EXPECT_EQ(g_idleCalls, 2);
    EXPECT_EQ(g_events, 2); // the delayed event and the quit event
}

static_assert(std::is_same_v<Sdlx::EventLoopEventHandler, std::function<bool(Sdlx::Event const &)>>);
static_assert(std::is_same_v<Sdlx::EventLoopIdleCallback, std::function<bool()>>);

TEST_F(EventLoopTest, HandlerCanBeACapturingLambda)
{
    int handled = 0;
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_USER);
    pushEvent(SDL_EVENT_QUIT);

    EXPECT_TRUE(Sdlx::eventLoop([&handled](Sdlx::Event const &event) {
        ++handled;
        return event.type() != SDL_EVENT_QUIT;
    }));

    EXPECT_EQ(handled, 3);
}

TEST_F(EventLoopTest, IdleCallbackCanBeACapturingLambda)
{
    int idleCalls = 0;

    EXPECT_TRUE(Sdlx::eventLoop({}, [&idleCalls] {
        if (++idleCalls == 2)
        {
            pushEvent(SDL_EVENT_QUIT);
        }
        return true;
    }));

    EXPECT_EQ(idleCalls, 2);
}

TEST_F(EventLoopTest, EmptyFunctionsUseTheDefaults)
{
    Sdlx::EventLoopEventHandler handler;
    Sdlx::EventLoopIdleCallback idle;
    pushEvent(SDL_EVENT_QUIT);

    EXPECT_TRUE(Sdlx::eventLoop(handler, idle));
}

TEST(EventLoopWithoutEventsTest, ReturnsFalseWithCapturingCallbacks)
{
    ASSERT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    int calls = 0;

    EXPECT_FALSE(Sdlx::eventLoop([&calls](Sdlx::Event const &) {
        ++calls;
        return true;
    }, [&calls] {
        ++calls;
        return true;
    }));

    EXPECT_EQ(calls, 0);
}
