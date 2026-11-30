// Lifetime tests for Storage across SDL sessions.

#include <Sdlx/Storage.h>

#include "StorageTestInterface.h"

#include <gtest/gtest.h>

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace
{

using StorageTestSupport::MemoryStorage;
using StorageTestSupport::StorageLog;

class LifetimeBase : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        std::random_device rd;
        dir_ = std::filesystem::temp_directory_path() /
               ("SdlxStorageTest_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) +
                "_" + std::to_string(rd()));
        std::filesystem::create_directories(dir_);
        SDL_ClearError();
    }

    void TearDown() override
    {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    std::string path() const
    {
        auto const u = dir_.u8string();
        return std::string(u.begin(), u.end());
    }

    std::filesystem::path dir_;
};

class StorageLifetime : public LifetimeBase
{
};

class StorageLifetimeSdlBehavior : public LifetimeBase
{
};

std::vector<Uint8> bytes(std::string const &s) { return std::vector<Uint8>(s.begin(), s.end()); }

bool SDLCALL failingClose(void *userdata)
{
    ++*static_cast<int *>(userdata);
    return false;
}

TEST_F(StorageLifetime, WorksWithSdlNeverInitialized)
{
    ASSERT_EQ(SDL_WasInit(0), 0u);
    {
        Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
        ASSERT_TRUE(s);
        EXPECT_TRUE(s.writeFile("f.bin", bytes("hello")));
        auto r = s.readFile("f.bin");
        ASSERT_TRUE(r.has_value());
        EXPECT_EQ(*r, bytes("hello"));
    }
    {
        auto log = std::make_shared<StorageLog>();
        Sdlx::Storage s = Sdlx::Storage::open(std::make_unique<MemoryStorage>(log));
        ASSERT_TRUE(s);
        EXPECT_TRUE(s.writeFile("m.bin", bytes("mem")));
        auto r = s.readFile("m.bin");
        ASSERT_TRUE(r.has_value());
        EXPECT_EQ(*r, bytes("mem"));
    }
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(StorageLifetime, FileStorageSurvivesQuit)
{
    ASSERT_TRUE(SDL_Init(0));
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.writeFile("a.bin", bytes("aaa")));
    SDL_Quit();
    EXPECT_TRUE(s.writeFile("b.bin", bytes("bbb")));
    auto a = s.readFile("a.bin");
    auto b = s.readFile("b.bin");
    ASSERT_TRUE(a.has_value());
    ASSERT_TRUE(b.has_value());
    EXPECT_EQ(*a, bytes("aaa"));
    EXPECT_EQ(*b, bytes("bbb"));
    EXPECT_TRUE(s.close());
}

TEST_F(StorageLifetime, CustomStorageSurvivesQuit)
{
    ASSERT_TRUE(SDL_Init(0));
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage s = Sdlx::Storage::open(std::make_unique<MemoryStorage>(log));
    ASSERT_TRUE(s);
    SDL_Quit();
    EXPECT_TRUE(s.writeFile("x.bin", bytes("xyz")));
    auto r = s.readFile("x.bin");
    ASSERT_TRUE(r.has_value());
    EXPECT_EQ(*r, bytes("xyz"));
    s.reset();
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST_F(StorageLifetime, DestroyAfterQuitCloses)
{
    ASSERT_TRUE(SDL_Init(0));
    auto log = std::make_shared<StorageLog>();
    {
        Sdlx::Storage s = Sdlx::Storage::open(std::make_unique<MemoryStorage>(log));
        ASSERT_TRUE(s);
        SDL_Quit();
    }
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST_F(StorageLifetimeSdlBehavior, OpenFileStorageWithoutInit)
{
    ASSERT_EQ(SDL_WasInit(0), 0u);
    SDL_Storage *s = SDL_OpenFileStorage(path().c_str());
    ASSERT_NE(s, nullptr);
    char const data[] = "abc";
    EXPECT_TRUE(SDL_WriteStorageFile(s, "f.bin", data, 3));
    char buf[3] = {};
    EXPECT_TRUE(SDL_ReadStorageFile(s, "f.bin", buf, 3));
    EXPECT_EQ(std::string(buf, 3), "abc");
    EXPECT_TRUE(SDL_CloseStorage(s));
}

TEST_F(StorageLifetimeSdlBehavior, StorageUsableAcrossQuit)
{
    ASSERT_TRUE(SDL_Init(0));
    SDL_Storage *s = SDL_OpenFileStorage(path().c_str());
    ASSERT_NE(s, nullptr);
    SDL_Quit();
    char const data[] = "abc";
    EXPECT_TRUE(SDL_WriteStorageFile(s, "f.bin", data, 3));
    char buf[3] = {};
    EXPECT_TRUE(SDL_ReadStorageFile(s, "f.bin", buf, 3));
    EXPECT_EQ(std::string(buf, 3), "abc");
    EXPECT_TRUE(SDL_CloseStorage(s));
}

TEST_F(StorageLifetimeSdlBehavior, CloseStorageReturnsCloseFailure)
{
    SDL_StorageInterface iface;
    SDL_INIT_INTERFACE(&iface);
    iface.close = failingClose;
    int count = 0;
    SDL_Storage *s = SDL_OpenStorage(&iface, &count);
    ASSERT_NE(s, nullptr);
    EXPECT_FALSE(SDL_CloseStorage(s));
    EXPECT_EQ(count, 1);
}

TEST_F(StorageLifetimeSdlBehavior, ReadLargerLengthFails)
{
    SDL_Storage *s = SDL_OpenFileStorage(path().c_str());
    ASSERT_NE(s, nullptr);
    char const data[] = "12345";
    ASSERT_TRUE(SDL_WriteStorageFile(s, "f.bin", data, 5));
    char buf[6] = {};
    SDL_ClearError();
    EXPECT_FALSE(SDL_ReadStorageFile(s, "f.bin", buf, 6));
    EXPECT_STREQ(SDL_GetError(), "File length did not exactly match the destination length");
    EXPECT_TRUE(SDL_CloseStorage(s));
}

TEST_F(StorageLifetimeSdlBehavior, TitleStorageRefusesWrites)
{
    SDL_Storage *s = SDL_OpenTitleStorage(path().c_str(), 0);
    ASSERT_NE(s, nullptr);
    char const data[] = "abc";
    SDL_ClearError();
    EXPECT_FALSE(SDL_WriteStorageFile(s, "f.bin", data, 3));
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    SDL_CloseStorage(s);
}

} // namespace
