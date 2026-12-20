// Tests Clipboard; runs headless (dummy video driver where video is needed).
#include <Sdlx/Clipboard.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

using Sdlx::Clipboard;

static_assert(!std::is_default_constructible_v<Sdlx::Clipboard>);

namespace {

// Initializes the video subsystem with the dummy driver for each test
class ClipboardWithVideoTest : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        initialized_ = true;
        if (SDL_strcmp(SDL_GetCurrentVideoDriver(), "dummy") != 0) {
            GTEST_SKIP() << "would touch the real clipboard";
        }
        Clipboard::clear();
        Clipboard::setPrimarySelectionText("");
    }

    void TearDown() override {
        if (initialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

  private:
    bool initialized_ = false;
};

Clipboard::DataProvider makeProvider() {
    return [](std::string const &mime) {
        std::string s = mime == "text/plain;charset=utf-8" ? "hello" : "bytes";
        return std::vector<std::uint8_t>(s.begin(), s.end());
    };
}

} // namespace

TEST(ClipboardTest, WithoutVideo) {
    ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::setText("x"));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    SDL_ClearError();
    EXPECT_EQ(Clipboard::getText(), "");
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::setData(makeProvider(), {"text/plain"}));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
}

TEST_F(ClipboardWithVideoTest, TextRoundTrip) {
    EXPECT_TRUE(Clipboard::setText("hello"));
    EXPECT_EQ(Clipboard::getText(), "hello");
    EXPECT_TRUE(Clipboard::hasText());
    EXPECT_TRUE(Clipboard::setText(nullptr));
    EXPECT_FALSE(Clipboard::hasText());
    EXPECT_TRUE(Clipboard::setText("again"));
    EXPECT_TRUE(Clipboard::hasText());
    EXPECT_TRUE(Clipboard::setText(""));
    EXPECT_FALSE(Clipboard::hasText());
}

TEST_F(ClipboardWithVideoTest, PrimarySelection) {
    EXPECT_TRUE(Clipboard::setText("clip"));
    EXPECT_TRUE(Clipboard::setPrimarySelectionText("primary"));
    EXPECT_EQ(Clipboard::getPrimarySelectionText(), "primary");
    EXPECT_TRUE(Clipboard::hasPrimarySelectionText());
    EXPECT_EQ(Clipboard::getText(), "clip");
    EXPECT_TRUE(Clipboard::setPrimarySelectionText(""));
    EXPECT_FALSE(Clipboard::hasPrimarySelectionText());
    EXPECT_EQ(Clipboard::getText(), "clip");
}

TEST_F(ClipboardWithVideoTest, ProviderData) {
    ASSERT_TRUE(Clipboard::setData(makeProvider(), {"application/x-sdlx-test", "text/plain;charset=utf-8"}));
    auto types = Clipboard::getMimeTypes();
    std::sort(types.begin(), types.end());
    EXPECT_EQ(types, (std::vector<std::string>{"application/x-sdlx-test", "text/plain;charset=utf-8"}));
    EXPECT_TRUE(Clipboard::hasData("application/x-sdlx-test"));
    EXPECT_TRUE(Clipboard::hasData("text/plain;charset=utf-8"));
    EXPECT_FALSE(Clipboard::hasData("image/png"));

    std::size_t size = 99;
    auto data = Clipboard::getData("application/x-sdlx-test", size);
    ASSERT_TRUE(data);
    ASSERT_EQ(size, 5u);
    EXPECT_EQ(std::string(reinterpret_cast<char *>(data.get()), size), "bytes");
    for (std::size_t i = size; i < size + 4; ++i) {
        EXPECT_EQ(data[i], 0);
    }
    EXPECT_EQ(Clipboard::getText(), "hello");

    EXPECT_TRUE(Clipboard::clear());
    EXPECT_TRUE(Clipboard::getMimeTypes().empty());
    EXPECT_FALSE(Clipboard::hasData("application/x-sdlx-test"));
}

TEST_F(ClipboardWithVideoTest, EmptyProviderData) {
    ASSERT_TRUE(Clipboard::setData([](std::string const &) { return std::vector<std::uint8_t>(); },
                                   {"application/x-sdlx-test"}));
    std::size_t size = 99;
    auto data = Clipboard::getData("application/x-sdlx-test", size);
    EXPECT_EQ(size, 0u);
}

TEST_F(ClipboardWithVideoTest, Refusals) {
    std::size_t size = 99;
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::getData(nullptr, size));
    EXPECT_EQ(size, 0u);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mime_type' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::hasData(nullptr));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mime_type' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::setData(Clipboard::DataProvider(), {"text/plain"}));
    EXPECT_STREQ(SDL_GetError(), "Invalid parameters");
    SDL_ClearError();
    EXPECT_FALSE(Clipboard::setData(makeProvider(), {}));
    EXPECT_STREQ(SDL_GetError(), "Invalid parameters");
}
