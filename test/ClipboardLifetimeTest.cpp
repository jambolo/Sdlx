// Tests Clipboard provider lifetime and the SDL clipboard behavior it relies on; runs headless (dummy video driver).
#include <Sdlx/Clipboard.h>

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using Sdlx::Clipboard;

namespace {

int g_cleanups = 0;
void *g_lastCleanupUserdata = nullptr;
std::uint8_t const g_rawBytes[] = {1, 2, 3};
char const *const g_rawMime = "application/x-sdlx-raw";

void const *SDLCALL rawDataCallback(void *, char const *, std::size_t *size) {
    *size = sizeof(g_rawBytes);
    return g_rawBytes;
}

void SDLCALL rawCleanup(void *userdata) {
    ++g_cleanups;
    g_lastCleanupUserdata = userdata;
}

// Shared video handling; quits video at the end if a test left it initialized
class ClipboardLifetimeBase : public ::testing::Test {
  protected:
    // Returns false (with skipReason_ set) when the dummy driver is unavailable
    bool initVideo() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            skipReason_ = SDL_GetError();
            return false;
        }
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0) {
            skipReason_ = "would touch the real clipboard";
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return false;
        }
        Clipboard::clear();
        Clipboard::setPrimarySelectionText("");
        return true;
    }

    void SetUp() override {
        g_cleanups = 0;
        g_lastCleanupUserdata = nullptr;
    }

    void TearDown() override {
        if (SDL_WasInit(SDL_INIT_VIDEO) != 0) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    std::string skipReason_;
};

class ClipboardLifetime : public ClipboardLifetimeBase {
  protected:
    // Installs a provider for the raw MIME type whose destruction can be watched
    bool install(std::weak_ptr<int> &watch) {
        auto alive = std::make_shared<int>(0);
        watch = alive;
        return Clipboard::setData([alive](std::string const &) { return std::vector<std::uint8_t>{9, 8, 7}; },
                                  {g_rawMime});
    }
};

class ClipboardLifetimeSdlBehavior : public ClipboardLifetimeBase {};

TEST_F(ClipboardLifetime, AliveAfterSetData) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    EXPECT_FALSE(watch.expired());
    std::size_t size = 0;
    auto data = Clipboard::getData(g_rawMime, size);
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(size, 3u);
    EXPECT_FALSE(watch.expired());
}

TEST_F(ClipboardLifetime, FreedOnReplace) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> first;
    std::weak_ptr<int> second;
    ASSERT_TRUE(install(first));
    ASSERT_TRUE(install(second));
    EXPECT_TRUE(first.expired());
    EXPECT_FALSE(second.expired());
}

TEST_F(ClipboardLifetime, FreedBySetText) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    ASSERT_TRUE(Clipboard::setText("x"));
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, FreedBySetTextNull) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    Clipboard::setText(nullptr);
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, FreedByClear) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    Clipboard::clear();
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, FreedAtVideoQuit) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    EXPECT_FALSE(watch.expired());
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, FreedAtSdlQuit) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> watch;
    ASSERT_TRUE(install(watch));
    EXPECT_FALSE(watch.expired());
    SDL_Quit();
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, RefusedWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    std::weak_ptr<int> watch;
    EXPECT_FALSE(install(watch));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_TRUE(watch.expired());
}

TEST_F(ClipboardLifetime, RefusedWithBadArguments) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    std::weak_ptr<int> installed;
    ASSERT_TRUE(install(installed));

    auto alive = std::make_shared<int>(0);
    std::weak_ptr<int> watch = alive;
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::setData([alive](std::string const &) { return std::vector<std::uint8_t>{}; }, {}));
    alive.reset();
    EXPECT_STREQ(SDL_GetError(), "Invalid parameters");
    EXPECT_TRUE(watch.expired());
    EXPECT_FALSE(installed.expired());
}

TEST_F(ClipboardLifetimeSdlBehavior, CleanupOnReplaceAndClear) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    int first = 0;
    int second = 0;
    char const *types[] = {g_rawMime};
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &first, types, 1));
    EXPECT_EQ(g_cleanups, 0);
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &second, types, 1));
    EXPECT_EQ(g_cleanups, 1);
    EXPECT_EQ(g_lastCleanupUserdata, &first);
    ASSERT_TRUE(SDL_ClearClipboardData());
    EXPECT_EQ(g_cleanups, 2);
    EXPECT_EQ(g_lastCleanupUserdata, &second);
}

TEST_F(ClipboardLifetimeSdlBehavior, CleanupAtVideoQuit) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    char const *types[] = {g_rawMime};
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &g_cleanups, types, 1));
    EXPECT_EQ(g_cleanups, 0);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_EQ(g_cleanups, 1);
    EXPECT_EQ(g_lastCleanupUserdata, &g_cleanups);
}

TEST_F(ClipboardLifetimeSdlBehavior, CleanupAtSdlQuit) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    char const *types[] = {g_rawMime};
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &g_cleanups, types, 1));
    EXPECT_EQ(g_cleanups, 0);
    SDL_Quit();
    EXPECT_EQ(g_cleanups, 1);
    EXPECT_EQ(g_lastCleanupUserdata, &g_cleanups);
}

TEST_F(ClipboardLifetimeSdlBehavior, NoCleanupWithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    char const *types[] = {g_rawMime};
    EXPECT_FALSE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &g_cleanups, types, 1));
    EXPECT_EQ(g_cleanups, 0);
}

TEST_F(ClipboardLifetimeSdlBehavior, SetTextCallsCleanup) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    char const *types[] = {g_rawMime};
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &g_cleanups, types, 1));
    EXPECT_EQ(g_cleanups, 0);
    ASSERT_TRUE(SDL_SetClipboardText("x"));
    EXPECT_EQ(g_cleanups, 1);
}

TEST_F(ClipboardLifetimeSdlBehavior, DummyRoundTrip) {
    if (!initVideo())
        GTEST_SKIP() << skipReason_;
    char const *types[] = {g_rawMime};
    ASSERT_TRUE(SDL_SetClipboardData(rawDataCallback, rawCleanup, &g_cleanups, types, 1));
    std::size_t size = 0;
    void *result = SDL_GetClipboardData(g_rawMime, &size);
    ASSERT_NE(result, nullptr);
    auto const *bytes = static_cast<std::uint8_t const *>(result);
    EXPECT_EQ(size, 3u);
    EXPECT_EQ(bytes[0], 1);
    EXPECT_EQ(bytes[1], 2);
    EXPECT_EQ(bytes[2], 3);
    for (int i = 3; i < 7; ++i) {
        EXPECT_EQ(bytes[i], 0);
    }
    SDL_free(result);
}

} // namespace
