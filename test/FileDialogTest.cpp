// Tests FileDialog; runs headless and never shows a file dialog.
#include <Sdlx/FileDialog.h>

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::FileDialog;

static_assert(!std::is_default_constructible_v<Sdlx::FileDialog>);

namespace {

constexpr char const *INVALID_CHAR = "Invalid dialog file filters: Invalid character in pattern (Only "
                                     "[a-zA-Z0-9_.-] allowed, or a single *)";
constexpr char const *EMPTY_PATTERN = "Invalid dialog file filters: Empty pattern not allowed";

// Makes sure SDL can never show a real dialog: on Windows the backend then fails before any UI
void installSafetyNet() { SDL_SetHint(SDL_HINT_FILE_DIALOG_DRIVER, "sdlx-test-none"); }

// Tracks whether a callable was called or destroyed
struct Probe {
    std::shared_ptr<int> sentinel = std::make_shared<int>(0);
    int calls = 0;
    std::string error;
    FileDialog::Result result;

    FileDialog::Callback callable() {
        std::shared_ptr<int> keep = sentinel;
        return [this, keep](FileDialog::Result r) {
            ++calls;
            error = SDL_GetError();
            result = std::move(r);
        };
    }
};

// Initializes the video subsystem with the dummy driver for each test
class FileDialogWithVideoTest : public ::testing::Test {
  protected:
    void SetUp() override {
        installSafetyNet();
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        initialized_ = true;
    }

    void TearDown() override {
        if (initialized_) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

  private:
    bool initialized_ = false;
};

// Runs a refused call and checks the callable's fate and the error
template <typename Fn> void expectRefused(Fn call, char const *error) {
    Probe probe;
    SDL_ClearError();
    EXPECT_FALSE(call(probe.callable()));
    EXPECT_STREQ(SDL_GetError(), error);
    EXPECT_EQ(probe.calls, 0);
    EXPECT_EQ(probe.sentinel.use_count(), 1);
}

std::vector<FileDialog::Filter> filtersWith(std::string pattern) { return {{"Bad", std::move(pattern)}}; }

} // namespace

TEST(FileDialogTest, EmptyCallbackIsRefusedByAllFunctions) {
    installSafetyNet();
    Sdlx::Window empty;
    char const *msg = "Parameter 'callback' is invalid";
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::openFile(FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::openFile(empty, FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::saveFile(FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::saveFile(empty, FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::openFolder(FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::openFolder(empty, FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::show(Sdlx::FileDialog::Type::OPEN_FILE, FileDialog::Callback{}, {}));
    EXPECT_STREQ(SDL_GetError(), msg);
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::show(Sdlx::FileDialog::Type::OPEN_FILE, empty, FileDialog::Callback{}, {}));
    EXPECT_STREQ(SDL_GetError(), msg);
}

TEST(FileDialogTest, EmptyWindowIsRefusedByParentOverloads) {
    installSafetyNet();
    Sdlx::Window empty;
    char const *msg = "Parameter 'window' is invalid";
    expectRefused([&](FileDialog::Callback cb) { return FileDialog::openFile(empty, std::move(cb)); }, msg);
    expectRefused([&](FileDialog::Callback cb) { return FileDialog::saveFile(empty, std::move(cb)); }, msg);
    expectRefused([&](FileDialog::Callback cb) { return FileDialog::openFolder(empty, std::move(cb)); }, msg);
    expectRefused(
        [&](FileDialog::Callback cb) {
            return FileDialog::show(Sdlx::FileDialog::Type::SAVE_FILE, empty, std::move(cb), {});
        },
        msg);
}

TEST_F(FileDialogWithVideoTest, EmptyWindowFromDestroyedWindowIsRefused) {
    Sdlx::Window window("FileDialogTest", 64, 64);
    ASSERT_TRUE(window);
    SDL_DestroyWindow(window.get());
    ASSERT_FALSE(window);
    expectRefused([&](FileDialog::Callback cb) { return FileDialog::openFile(window, std::move(cb)); },
                  "Parameter 'window' is invalid");
}

TEST(FileDialogTest, EmptyCallbackWinsOverEmptyWindow) {
    installSafetyNet();
    Sdlx::Window empty;
    SDL_ClearError();
    EXPECT_FALSE(FileDialog::openFile(empty, FileDialog::Callback{}));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'callback' is invalid");
}

TEST(FileDialogTest, UnsupportedTypeIsRefused) {
    installSafetyNet();
    expectRefused(
        [](FileDialog::Callback cb) {
            return FileDialog::show(static_cast<Sdlx::FileDialog::Type>(7), std::move(cb), {});
        },
        "Unsupported file dialog type: 7");
}

TEST(FileDialogTest, EmptyPatternsAreRefused) {
    installSafetyNet();
    for (char const *pattern : {"", ";png", "png;", "png;;jpg"}) {
        expectRefused(
            [&](FileDialog::Callback cb) { return FileDialog::openFile(std::move(cb), filtersWith(pattern)); },
            EMPTY_PATTERN);
    }
}

TEST(FileDialogTest, InvalidCharactersAreRefused) {
    installSafetyNet();
    for (std::string pattern :
         {std::string("*.png"), std::string("png jpg"), std::string("**"), std::string("png\0x", 5)}) {
        expectRefused(
            [&](FileDialog::Callback cb) { return FileDialog::saveFile(std::move(cb), filtersWith(pattern)); },
            INVALID_CHAR);
    }
}

TEST(FileDialogTest, ShowValidatesFiltersForOpenFolder) {
    installSafetyNet();
    FileDialog::Options options;
    options.filters = filtersWith("*.png");
    expectRefused(
        [&](FileDialog::Callback cb) {
            return FileDialog::show(Sdlx::FileDialog::Type::OPEN_FOLDER, std::move(cb), options);
        },
        INVALID_CHAR);
}

TEST(FileDialogTest, FirstBadFilterIsReported) {
    installSafetyNet();
    std::vector<FileDialog::Filter> filters = {{"Ok", "png;jpg"}, {"One", ";x"}, {"Two", "a b"}};
    expectRefused([&](FileDialog::Callback cb) { return FileDialog::openFile(std::move(cb), filters); }, EMPTY_PATTERN);
}

TEST_F(FileDialogWithVideoTest, ParentOverloadsValidateFilters) {
    Sdlx::Window window("FileDialogTest", 64, 64);
    ASSERT_TRUE(window);
    expectRefused(
        [&](FileDialog::Callback cb) { return FileDialog::openFile(window, std::move(cb), filtersWith("*.x")); },
        INVALID_CHAR);
    expectRefused(
        [&](FileDialog::Callback cb) { return FileDialog::saveFile(window, std::move(cb), filtersWith("a;;b")); },
        EMPTY_PATTERN);
    expectRefused(
        [&](FileDialog::Callback cb) {
            return FileDialog::show(Sdlx::FileDialog::Type::OPEN_FILE, window, std::move(cb),
                                    FileDialog::Options{filtersWith("**"), {}, false, {}, {}, {}});
        },
        INVALID_CHAR);
}

namespace {

struct RawCall {
    int calls = 0;
    bool nullList = false;
    int filter = 0;
    std::string error;
};

void SDLCALL rawCallback(void *userdata, const char *const *filelist, int filter) {
    auto *call = static_cast<RawCall *>(userdata);
    ++call->calls;
    call->nullList = filelist == nullptr;
    call->filter = filter;
    call->error = SDL_GetError();
}

} // namespace

TEST(FileDialogSdlBehavior, InvalidPatternFailsSynchronously) {
    installSafetyNet();
    SDL_DialogFileFilter filter = {"Images", "*.png"};
    RawCall call;
    SDL_ClearError();
    SDL_ShowOpenFileDialog(rawCallback, &call, nullptr, &filter, 1, nullptr, false);
    EXPECT_EQ(call.calls, 1);
    EXPECT_TRUE(call.nullList);
    EXPECT_EQ(call.filter, -1);
    EXPECT_EQ(call.error, INVALID_CHAR);
}

TEST(FileDialogSdlBehavior, UnsupportedTypeFailsSynchronously) {
    installSafetyNet();
    RawCall call;
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_ClearError();
    SDL_ShowFileDialogWithProperties(static_cast<SDL_FileDialogType>(7), rawCallback, &call, props);
    SDL_DestroyProperties(props);
    EXPECT_EQ(call.calls, 1);
    EXPECT_TRUE(call.nullList);
    EXPECT_EQ(call.filter, -1);
    EXPECT_EQ(call.error, "Unsupported file dialog type: 7");
}

TEST(FileDialogSdlBehavior, FiltersWithoutCountFailSynchronously) {
    installSafetyNet();
    SDL_DialogFileFilter filter = {"Images", "png"};
    RawCall call;
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_SetPointerProperty(props, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, &filter);
    SDL_ClearError();
    SDL_ShowFileDialogWithProperties(SDL_FILEDIALOG_OPENFILE, rawCallback, &call, props);
    SDL_DestroyProperties(props);
    EXPECT_EQ(call.calls, 1);
    EXPECT_TRUE(call.nullList);
    EXPECT_EQ(call.filter, -1);
    EXPECT_EQ(call.error,
              "Set filter pointers, but didn't set number of filters (SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER)");
}

#ifdef _WIN32

namespace {

// Checks one accepted request: the Windows backend fails synchronously with the driver hint set
template <typename Fn> void expectAccepted(Fn call) {
    Probe probe;
    SDL_ClearError();
    EXPECT_TRUE(call(probe.callable()));
    EXPECT_EQ(probe.calls, 1);
    EXPECT_EQ(probe.result.status, FileDialog::Status::FAILED);
    EXPECT_TRUE(probe.result.paths.empty());
    EXPECT_EQ(probe.result.filter, -1);
    EXPECT_EQ(probe.error, "File dialog driver unsupported");
    EXPECT_EQ(probe.sentinel.use_count(), 1);
}

std::vector<FileDialog::Filter> goodFilters() { return {{"Images", "png;jpg"}, {"All", "*"}}; }

FileDialog::Options goodOptions() {
    FileDialog::Options options;
    options.filters = goodFilters();
    options.defaultLocation = "C:\\";
    options.allowMany = true;
    options.title = "Title";
    options.accept = "Accept";
    options.cancel = "Cancel";
    return options;
}

} // namespace

TEST(FileDialogSdlBehavior, WindowsAcceptedRequestsFailBeforeAnyUi) {
    installSafetyNet();
    expectAccepted(
        [](FileDialog::Callback cb) { return FileDialog::openFile(std::move(cb), goodFilters(), "C:\\", true); });
    expectAccepted([](FileDialog::Callback cb) { return FileDialog::saveFile(std::move(cb), goodFilters(), "C:\\"); });
    expectAccepted([](FileDialog::Callback cb) { return FileDialog::openFolder(std::move(cb), "C:\\", true); });
    expectAccepted([](FileDialog::Callback cb) {
        return FileDialog::show(Sdlx::FileDialog::Type::OPEN_FILE, std::move(cb), goodOptions());
    });
}

TEST_F(FileDialogWithVideoTest, WindowsAcceptedParentRequestsFailBeforeAnyUi) {
    Sdlx::Window window("FileDialogTest", 64, 64);
    ASSERT_TRUE(window);
    expectAccepted([&](FileDialog::Callback cb) {
        return FileDialog::openFile(window, std::move(cb), goodFilters(), "C:\\", true);
    });
    expectAccepted(
        [&](FileDialog::Callback cb) { return FileDialog::saveFile(window, std::move(cb), goodFilters(), "C:\\"); });
    expectAccepted(
        [&](FileDialog::Callback cb) { return FileDialog::openFolder(window, std::move(cb), "C:\\", true); });
    expectAccepted([&](FileDialog::Callback cb) {
        return FileDialog::show(Sdlx::FileDialog::Type::SAVE_FILE, window, std::move(cb), goodOptions());
    });
}

#else

TEST(FileDialogSdlBehavior, AcceptedRequestsAreWindowsOnly) {
    GTEST_SKIP() << "Accepted requests would open a real dialog on this platform; only Windows fails before any UI.";
}

#endif
