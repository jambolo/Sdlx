// Tests Filesystem; headless, no subsystem is initialized.
#include <Sdlx/Filesystem.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <type_traits>
#include <vector>

using Sdlx::Filesystem;

static_assert(!std::is_default_constructible_v<Sdlx::Filesystem>);

namespace
{

std::string uniqueName(std::string const &suffix)
{
    return "SdlxTest-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + suffix;
}

// The directory SDL would create for an organization, predicted from the environment
std::filesystem::path predictOrgDir(std::string const &org)
{
    std::filesystem::path base;
#ifdef _WIN32
    char const *appData = std::getenv("APPDATA");
    if (appData != nullptr)
    {
        base = appData;
    }
#else
    char const *xdg = std::getenv("XDG_DATA_HOME");
    char const *home = std::getenv("HOME");
    if (xdg != nullptr && xdg[0] != '\0')
    {
        base = xdg;
    }
    else if (home != nullptr)
    {
        base = std::filesystem::path(home) / ".local" / "share";
    }
#endif
    return base / org;
}

// Removes a directory on destruction, only if its name equals the expected one
struct DirGuard
{
    std::filesystem::path dir;
    std::string name;

    ~DirGuard()
    {
        if (!dir.empty() && dir.filename() == name)
        {
            std::error_code ec;
            std::filesystem::remove_all(dir, ec);
        }
    }
};

struct GlobFixture
{
    std::filesystem::path dir;
    DirGuard guard;

    explicit GlobFixture(std::string const &suffix)
    {
        std::string name = uniqueName(suffix);
        dir = std::filesystem::temp_directory_path() / name;
        std::filesystem::create_directories(dir);
        guard.dir = dir;
        guard.name = name;
        for (char const *file : {"a.txt", "b.txt", "c.dat"})
        {
            std::ofstream out(dir / file);
            out << "x";
        }
    }
};

std::vector<std::string> sorted(std::vector<std::string> v)
{
    std::sort(v.begin(), v.end());
    return v;
}

} // namespace

TEST(FilesystemTest, BasePathEndsWithSeparator)
{
    std::string const path = Filesystem::getBasePath();
    ASSERT_FALSE(path.empty());
    EXPECT_TRUE(path.back() == '\\' || path.back() == '/');
}

TEST(FilesystemTest, UserFolderHomeIsNotEmpty)
{
    EXPECT_FALSE(Filesystem::getUserFolder(SDL_FOLDER_HOME).empty());
}

TEST(FilesystemTest, UserFolderInvalidIsRefused)
{
    SDL_ClearError();
    EXPECT_EQ(Filesystem::getUserFolder(SDL_FOLDER_COUNT), "");
    EXPECT_STREQ(SDL_GetError(), "Parameter 'folder' is invalid");
}

TEST(FilesystemTest, PrefPathNullAppIsRefused)
{
    SDL_ClearError();
    EXPECT_EQ(Filesystem::getPrefPath("SdlxTest-x", nullptr), "");
    EXPECT_STREQ(SDL_GetError(), "Parameter 'app' is invalid");
}

TEST(FilesystemTest, PrefPathCreatesDirectory)
{
    std::string const org = uniqueName("-a");
    std::filesystem::path const predicted = predictOrgDir(org);
    ASSERT_FALSE(std::filesystem::exists(predicted));
    DirGuard guard{predicted, org};

    std::string const result = Filesystem::getPrefPath(org.c_str(), "app");
    ASSERT_FALSE(result.empty());
    EXPECT_TRUE(std::filesystem::is_directory(result));
    EXPECT_EQ(std::filesystem::path(result).parent_path().parent_path().filename().string(), org);
    EXPECT_TRUE(result.back() == '\\' || result.back() == '/');
}

TEST(FilesystemTest, GlobDirectoryPattern)
{
    GlobFixture fx("-g1");
    auto const result = sorted(Filesystem::globDirectory(fx.dir.string().c_str(), "*.txt"));
    EXPECT_EQ(result, (std::vector<std::string>{"a.txt", "b.txt"}));
}

TEST(FilesystemTest, GlobDirectoryNullPatternMatchesAll)
{
    GlobFixture fx("-g2");
    auto const result = sorted(Filesystem::globDirectory(fx.dir.string().c_str()));
    EXPECT_EQ(result, (std::vector<std::string>{"a.txt", "b.txt", "c.dat"}));
}

TEST(FilesystemTest, GlobDirectoryCaseInsensitive)
{
    GlobFixture fx("-g3");
    auto const result = sorted(Filesystem::globDirectory(fx.dir.string().c_str(), "*.TXT", SDL_GLOB_CASEINSENSITIVE));
    EXPECT_EQ(result, (std::vector<std::string>{"a.txt", "b.txt"}));
}

TEST(FilesystemTest, GlobDirectoryMissingDirectory)
{
    std::filesystem::path const missing = std::filesystem::temp_directory_path() / uniqueName("-missing");
    SDL_ClearError();
    EXPECT_TRUE(Filesystem::globDirectory(missing.string().c_str(), "*").empty());
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST(FilesystemTest, GlobDirectoryNullPathIsRefused)
{
    SDL_ClearError();
    EXPECT_TRUE(Filesystem::globDirectory(nullptr).empty());
    EXPECT_STREQ(SDL_GetError(), "Parameter 'path' is invalid");
}

TEST(FilesystemSdlBehavior, GetPrefPathCreatesDirectory)
{
    std::string const org = uniqueName("-b");
    std::filesystem::path const predicted = predictOrgDir(org);
    ASSERT_FALSE(std::filesystem::exists(predicted));
    DirGuard guard{predicted, org};

    char *raw = SDL_GetPrefPath(org.c_str(), "app");
    ASSERT_NE(raw, nullptr);
    std::string const result = raw;
    SDL_free(raw);
    EXPECT_TRUE(std::filesystem::is_directory(result));
}

TEST(FilesystemSdlBehavior, BasePathCopySurvivesQuit)
{
    std::string const copy = Filesystem::getBasePath();
    ASSERT_FALSE(copy.empty());
    SDL_Quit();
    EXPECT_EQ(copy, Filesystem::getBasePath());
}
