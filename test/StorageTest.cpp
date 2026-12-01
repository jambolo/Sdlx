// Tests for Storage and StorageInterface.

#include <Sdlx/Hints.h>
#include <Sdlx/Properties.h>
#include <Sdlx/Storage.h>

#include "StorageTestInterface.h"

#include <gtest/gtest.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <set>
#include <random>
#include <string>
#include <system_error>
#include <vector>

class StorageTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        std::random_device device;
        dir_ = std::filesystem::temp_directory_path() /
               ("SdlxStorageTest_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) +
                "_" + std::to_string(device()));
        std::filesystem::create_directories(dir_);
    }

    void TearDown() override
    {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    std::string path() const { return dir_.u8string(); }

    void writeText(std::string const &relative, std::string const &content) const
    {
        std::ofstream file(dir_ / relative, std::ios::binary);
        file << content;
    }

    std::filesystem::path dir_;
};

TEST_F(StorageTest, EmptyStorageFails)
{
    Sdlx::Storage s;
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.owns());
    EXPECT_EQ(s.get(), nullptr);
    SDL_ClearError();
    EXPECT_FALSE(s.isReady());
    EXPECT_STREQ(SDL_GetError(), "Invalid storage container");
    EXPECT_TRUE(s.close());
}

TEST_F(StorageTest, FileStorageRoundTrip)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.owns());
    EXPECT_TRUE(s.writeFile("a.bin", std::vector<Uint8>{1, 2, 3}));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "a.bin"));
    auto const data = s.readFile("a.bin");
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(*data, (std::vector<Uint8>{1, 2, 3}));
}

TEST_F(StorageTest, OpenNullInterfaceFails)
{
    SDL_ClearError();
    Sdlx::Storage s = Sdlx::Storage::open(nullptr);
    EXPECT_FALSE(s);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'iface' is invalid");
}

namespace
{
std::vector<Uint8> readDisk(std::filesystem::path const &p)
{
    std::ifstream f(p, std::ios::binary);
    return std::vector<Uint8>(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
}

Sdlx::Storage::EnumerateCallback collector(std::set<std::string> &out)
{
    return [&out](char const *, char const *fname) {
        out.insert(fname);
        return SDL_ENUM_CONTINUE;
    };
}

char const *const notSupported = "That operation is not supported";
std::vector<Uint8> const titleBytes = {116, 105, 116, 108, 101};
} // namespace

TEST_F(StorageTest, OpenFileOnTempDirectory)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.owns());
    EXPECT_TRUE(s.isReady());
    EXPECT_TRUE(s.waitUntilReady(0));
}

TEST_F(StorageTest, OpenFileMissingDirectory)
{
    Sdlx::Storage s = Sdlx::Storage::openFile((dir_ / "missing").u8string().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.readFile("a.bin").has_value());
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_FALSE(s.writeFile("a.bin", std::vector<Uint8>{1}));
}

TEST_F(StorageTest, OpenTitleOverDirectoryReads)
{
    writeText("t.txt", "title");
    Sdlx::Storage s = Sdlx::Storage::openTitle(path().c_str());
    ASSERT_TRUE(s);
    auto const data = s.readFile("t.txt");
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(*data, titleBytes);
    Uint64 length = 0;
    EXPECT_TRUE(s.getFileSize("t.txt", &length));
    EXPECT_EQ(length, 5u);
}

TEST_F(StorageTest, OpenTitleWithPropertiesReads)
{
    writeText("t.txt", "title");
    Sdlx::Storage s = Sdlx::Storage::openTitle(path().c_str(), Sdlx::Properties::create());
    ASSERT_TRUE(s);
    auto const data = s.readFile("t.txt");
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(*data, titleBytes);
    Uint64 length = 0;
    EXPECT_TRUE(s.getFileSize("t.txt", &length));
    EXPECT_EQ(length, 5u);
}

TEST_F(StorageTest, OpenTitleRefusesWrites)
{
    writeText("t.txt", "title");
    Sdlx::Storage s = Sdlx::Storage::openTitle(path().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.writeFile("w.bin", std::vector<Uint8>{1}));
    EXPECT_STREQ(SDL_GetError(), notSupported);
    SDL_ClearError();
    EXPECT_FALSE(s.createDirectory("d"));
    EXPECT_STREQ(SDL_GetError(), notSupported);
    SDL_ClearError();
    EXPECT_FALSE(s.removePath("t.txt"));
    EXPECT_STREQ(SDL_GetError(), notSupported);
    SDL_ClearError();
    EXPECT_FALSE(s.renamePath("t.txt", "u.txt"));
    EXPECT_STREQ(SDL_GetError(), notSupported);
    SDL_ClearError();
    EXPECT_FALSE(s.copyFile("t.txt", "u.txt"));
    EXPECT_STREQ(SDL_GetError(), notSupported);
    SDL_ClearError();
    EXPECT_EQ(s.getSpaceRemaining(), 0u);
    EXPECT_STREQ(SDL_GetError(), notSupported);
}

TEST_F(StorageTest, OpenTitleBasePath)
{
    Sdlx::Storage s = Sdlx::Storage::openTitle();
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.isReady());
    EXPECT_FALSE(s.globDirectory(nullptr, "Sdlx_StorageTest*").empty());
}

TEST_F(StorageTest, OpenTitleUnknownDriverFails)
{
    Sdlx::ScopedHint guard(SDL_HINT_STORAGE_TITLE_DRIVER, "sdlx-test-none");
    SDL_ClearError();
    Sdlx::Storage s = Sdlx::Storage::openTitle(path().c_str());
    EXPECT_FALSE(s);
    EXPECT_STREQ(SDL_GetError(), "sdlx-test-none not available");
}

TEST_F(StorageTest, OpenUserWithoutAppFails)
{
    SDL_ClearError();
    Sdlx::Storage a = Sdlx::Storage::openUser("SdlxTest", nullptr);
    EXPECT_FALSE(a);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'app' is invalid");
    SDL_ClearError();
    Sdlx::Storage b = Sdlx::Storage::openUser("SdlxTest", nullptr, Sdlx::Properties::create());
    EXPECT_FALSE(b);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'app' is invalid");
}

TEST_F(StorageTest, OpenUserUnknownDriverFails)
{
    Sdlx::ScopedHint guard(SDL_HINT_STORAGE_USER_DRIVER, "sdlx-test-none");
    SDL_ClearError();
    Sdlx::Storage a = Sdlx::Storage::openUser("SdlxTest", "StorageTest");
    EXPECT_FALSE(a);
    EXPECT_STREQ(SDL_GetError(), "sdlx-test-none not available");
    SDL_ClearError();
    Sdlx::Storage b = Sdlx::Storage::openUser("SdlxTest", "StorageTest", Sdlx::Properties::create());
    EXPECT_FALSE(b);
    EXPECT_STREQ(SDL_GetError(), "sdlx-test-none not available");
}

TEST_F(StorageTest, GetFileSizeAndPathInfo)
{
    writeText("f.bin", "12345");
    std::filesystem::create_directory(dir_ / "sub");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    Uint64 length = 99;
    EXPECT_TRUE(s.getFileSize("f.bin", &length));
    EXPECT_EQ(length, 5u);
    SDL_PathInfo info{};
    EXPECT_TRUE(s.getPathInfo("f.bin", &info));
    EXPECT_EQ(info.type, SDL_PATHTYPE_FILE);
    EXPECT_EQ(info.size, 5u);
    EXPECT_TRUE(s.getPathInfo("sub", &info));
    EXPECT_EQ(info.type, SDL_PATHTYPE_DIRECTORY);
    EXPECT_TRUE(s.getPathInfo("f.bin", nullptr));
    length = 99;
    EXPECT_FALSE(s.getFileSize("nope.bin", &length));
    EXPECT_EQ(length, 0u);
    EXPECT_FALSE(s.getPathInfo("nope.bin", &info));
    EXPECT_EQ(info.type, SDL_PATHTYPE_NONE);
}

TEST_F(StorageTest, ReadFileIntoBuffer)
{
    writeText("f.bin", "12345");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    char buf[8] = {};
    EXPECT_TRUE(s.readFile("f.bin", buf, 5));
    EXPECT_EQ(std::string(buf, 5), "12345");
    SDL_ClearError();
    EXPECT_FALSE(s.readFile("f.bin", buf, 6));
    EXPECT_STREQ(SDL_GetError(), "File length did not exactly match the destination length");
    char small[4] = {};
    EXPECT_TRUE(s.readFile("f.bin", small, 3));
    EXPECT_EQ(std::string(small, 3), "123");
}

TEST_F(StorageTest, ReadFileVector)
{
    std::vector<Uint8> bytes(300);
    for (size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = static_cast<Uint8>(i % 256);
    {
        std::ofstream f(dir_ / "big.bin", std::ios::binary);
        f.write(reinterpret_cast<char const *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    auto const data = s.readFile("big.bin");
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(*data, bytes);
}

TEST_F(StorageTest, ReadFileVectorEmptyFile)
{
    writeText("e.bin", "");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    auto const data = s.readFile("e.bin");
    ASSERT_TRUE(data.has_value());
    EXPECT_TRUE(data->empty());
}

TEST_F(StorageTest, ReadFileVectorMissingFile)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.readFile("nope.bin").has_value());
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(StorageTest, WriteFileOverloads)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    Uint8 const raw[4] = {9, 8, 7, 6};
    EXPECT_TRUE(s.writeFile("r.bin", raw, 4));
    EXPECT_EQ(readDisk(dir_ / "r.bin"), (std::vector<Uint8>{9, 8, 7, 6}));
    EXPECT_TRUE(s.writeFile("v.bin", std::vector<Uint8>{1, 2, 3}));
    EXPECT_EQ(readDisk(dir_ / "v.bin"), (std::vector<Uint8>{1, 2, 3}));
    EXPECT_TRUE(s.writeFile("z.bin", nullptr, 0));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "z.bin"));
    EXPECT_EQ(std::filesystem::file_size(dir_ / "z.bin"), 0u);
    EXPECT_TRUE(s.writeFile("v.bin", std::vector<Uint8>{5}));
    EXPECT_EQ(readDisk(dir_ / "v.bin"), (std::vector<Uint8>{5}));
}

TEST_F(StorageTest, WriteDoesNotCreateParents)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_FALSE(s.writeFile("nodir/a.bin", std::vector<Uint8>{1}));
}

TEST_F(StorageTest, DirectoryOperations)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.createDirectory("sub"));
    EXPECT_TRUE(std::filesystem::is_directory(dir_ / "sub"));
    EXPECT_TRUE(s.writeFile("sub/a.bin", std::vector<Uint8>{1, 2, 3}));
    EXPECT_TRUE(s.copyFile("sub/a.bin", "b.bin"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "sub" / "a.bin"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "b.bin"));
    EXPECT_EQ(readDisk(dir_ / "sub" / "a.bin"), readDisk(dir_ / "b.bin"));
    EXPECT_TRUE(s.renamePath("b.bin", "c.bin"));
    EXPECT_FALSE(std::filesystem::exists(dir_ / "b.bin"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "c.bin"));
    EXPECT_TRUE(s.removePath("c.bin"));
    EXPECT_FALSE(std::filesystem::exists(dir_ / "c.bin"));
    EXPECT_TRUE(s.removePath("sub/a.bin"));
    EXPECT_TRUE(s.removePath("sub"));
    EXPECT_FALSE(std::filesystem::exists(dir_ / "sub"));
}

TEST_F(StorageTest, EnumerateDirectory)
{
    writeText("a.txt", "a");
    writeText("b.txt", "b");
    std::filesystem::create_directory(dir_ / "sub");
    writeText("sub/d.txt", "d");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    std::set<std::string> const root{"a.txt", "b.txt", "sub"};
    std::set<std::string> names;
    EXPECT_TRUE(s.enumerateDirectory(nullptr, collector(names)));
    EXPECT_EQ(names, root);
    names.clear();
    EXPECT_TRUE(s.enumerateDirectory("", collector(names)));
    EXPECT_EQ(names, root);
    names.clear();
    EXPECT_TRUE(s.enumerateDirectory("sub", collector(names)));
    EXPECT_EQ(names, (std::set<std::string>{"d.txt"}));
}

TEST_F(StorageTest, EnumerateStopsEarly)
{
    writeText("a.txt", "a");
    writeText("b.txt", "b");
    writeText("c.txt", "c");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    int calls = 0;
    EXPECT_TRUE(s.enumerateDirectory(nullptr, [&calls](char const *, char const *) {
        ++calls;
        return SDL_ENUM_SUCCESS;
    }));
    EXPECT_EQ(calls, 1);
    calls = 0;
    EXPECT_FALSE(s.enumerateDirectory(nullptr, [&calls](char const *, char const *) {
        ++calls;
        return SDL_ENUM_FAILURE;
    }));
    EXPECT_EQ(calls, 1);
}

TEST_F(StorageTest, GlobDirectory)
{
    writeText("a.txt", "a");
    writeText("B.TXT", "b");
    writeText("c.bin", "c");
    std::filesystem::create_directory(dir_ / "sub");
    writeText("sub/d.txt", "d");
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    using V = std::vector<std::string>;
    EXPECT_EQ(s.globDirectory(nullptr, "*.txt"), V{"a.txt"});
    V r = s.globDirectory(nullptr, "*.txt", SDL_GLOB_CASEINSENSITIVE);
    std::sort(r.begin(), r.end());
    EXPECT_EQ(r, (V{"B.TXT", "a.txt"}));
    EXPECT_EQ(s.globDirectory("sub", "*.txt"), V{"d.txt"});
    r = s.globDirectory();
    std::sort(r.begin(), r.end());
    EXPECT_EQ(r, (V{"B.TXT", "a.txt", "c.bin", "sub", "sub/d.txt"}));
}

TEST_F(StorageTest, GetSpaceRemaining)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_EQ(s.getSpaceRemaining(), SDL_MAX_UINT64);
}

namespace
{
char const *const backslashMessage = "Windows-style path separators ('\\') not permitted, use '/' instead.";
char const *const relativeMessage = "Relative paths not permitted";
char const *const invalidStorage = "Invalid storage container";
} // namespace

TEST_F(StorageTest, EmptyStorageOperationsFail)
{
    Sdlx::Storage s;
    auto const expectInvalid = [] {
        EXPECT_STREQ(SDL_GetError(), invalidStorage);
        SDL_ClearError();
    };
    SDL_ClearError();
    EXPECT_FALSE(s.isReady());
    expectInvalid();
    EXPECT_FALSE(s.waitUntilReady(0));
    expectInvalid();
    Uint64 length = 7;
    EXPECT_FALSE(s.getFileSize("a", &length));
    EXPECT_EQ(length, 0u);
    expectInvalid();
    SDL_PathInfo info{};
    info.type = SDL_PATHTYPE_FILE;
    info.size = 7;
    EXPECT_FALSE(s.getPathInfo("a", &info));
    EXPECT_EQ(info.type, SDL_PATHTYPE_NONE);
    EXPECT_EQ(info.size, 0u);
    EXPECT_EQ(info.create_time, 0);
    EXPECT_EQ(info.modify_time, 0);
    EXPECT_EQ(info.access_time, 0);
    expectInvalid();
    char buf[4] = {};
    EXPECT_FALSE(s.readFile("a", buf, 4));
    expectInvalid();
    EXPECT_FALSE(s.readFile("a").has_value());
    expectInvalid();
    EXPECT_FALSE(s.writeFile("a", buf, 4));
    expectInvalid();
    EXPECT_FALSE(s.writeFile("a", std::vector<Uint8>{1}));
    expectInvalid();
    EXPECT_FALSE(s.createDirectory("a"));
    expectInvalid();
    EXPECT_FALSE(s.removePath("a"));
    expectInvalid();
    EXPECT_FALSE(s.renamePath("a", "b"));
    expectInvalid();
    EXPECT_FALSE(s.copyFile("a", "b"));
    expectInvalid();
    int calls = 0;
    EXPECT_FALSE(s.enumerateDirectory(nullptr, [&calls](char const *, char const *) {
        ++calls;
        return SDL_ENUM_CONTINUE;
    }));
    EXPECT_EQ(calls, 0);
    expectInvalid();
    EXPECT_EQ(s.getSpaceRemaining(), 0u);
    expectInvalid();
    EXPECT_TRUE(s.globDirectory().empty());
    expectInvalid();
}

TEST_F(StorageTest, NullPathsFail)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    char const *const message = "Parameter 'path' is invalid";
    Uint64 length = 7;
    SDL_ClearError();
    EXPECT_FALSE(s.getFileSize(nullptr, &length));
    EXPECT_EQ(length, 0u);
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.getPathInfo(nullptr));
    EXPECT_STREQ(SDL_GetError(), message);
    char buf[2] = {};
    SDL_ClearError();
    EXPECT_FALSE(s.readFile(nullptr, buf, 2));
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.readFile(nullptr).has_value());
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.writeFile(nullptr, buf, 2));
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.writeFile(nullptr, std::vector<Uint8>{1}));
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.createDirectory(nullptr));
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.removePath(nullptr));
    EXPECT_STREQ(SDL_GetError(), message);
    SDL_ClearError();
    EXPECT_FALSE(s.renamePath(nullptr, "b"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'oldpath' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(s.copyFile(nullptr, "b"));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'oldpath' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(s.renamePath("a", nullptr));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'newpath' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(s.copyFile("a", nullptr));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'newpath' is invalid");
}

TEST_F(StorageTest, BackslashPathsFail)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.getPathInfo("a\\b"));
    EXPECT_STREQ(SDL_GetError(), backslashMessage);
    SDL_ClearError();
    EXPECT_FALSE(s.writeFile("a\\b", std::vector<Uint8>{1}));
    EXPECT_STREQ(SDL_GetError(), backslashMessage);
    SDL_ClearError();
    EXPECT_FALSE(s.renamePath("a", "b\\c"));
    EXPECT_STREQ(SDL_GetError(), backslashMessage);
    int calls = 0;
    SDL_ClearError();
    EXPECT_FALSE(s.enumerateDirectory("a\\b", [&calls](char const *, char const *) {
        ++calls;
        return SDL_ENUM_CONTINUE;
    }));
    EXPECT_EQ(calls, 0);
    EXPECT_STREQ(SDL_GetError(), backslashMessage);
    SDL_ClearError();
    EXPECT_TRUE(s.globDirectory("a\\b").empty());
    EXPECT_STREQ(SDL_GetError(), backslashMessage);
    EXPECT_TRUE(std::filesystem::is_empty(dir_));
}

TEST_F(StorageTest, RelativePathsFail)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    for (char const *p : {"./a", "../a", "a/./b", "a/../b", ".", "..", "a/.", "a/.."})
    {
        SCOPED_TRACE(p);
        SDL_ClearError();
        EXPECT_FALSE(s.getPathInfo(p));
        EXPECT_STREQ(SDL_GetError(), relativeMessage);
        SDL_ClearError();
        EXPECT_FALSE(s.writeFile(p, std::vector<Uint8>{1}));
        EXPECT_STREQ(SDL_GetError(), relativeMessage);
    }
    SDL_ClearError();
    EXPECT_FALSE(s.copyFile("x", "../y"));
    EXPECT_STREQ(SDL_GetError(), relativeMessage);
}

TEST_F(StorageTest, DotNamesAreValid)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.writeFile(".hidden", std::vector<Uint8>{1}));
    EXPECT_TRUE(s.writeFile("a..b", std::vector<Uint8>{1}));
    EXPECT_TRUE(std::filesystem::exists(dir_ / ".hidden"));
    EXPECT_TRUE(std::filesystem::exists(dir_ / "a..b"));
}

TEST_F(StorageTest, NullBuffersFail)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.readFile("a.bin", nullptr, 1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'destination' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(s.writeFile("a.bin", nullptr, 1));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'source' is invalid");
    EXPECT_FALSE(std::filesystem::exists(dir_ / "a.bin"));
    writeText("e.bin", "");
    EXPECT_TRUE(s.readFile("e.bin", nullptr, 0));
}

TEST_F(StorageTest, EnumerateEmptyCallbackFails)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    SDL_ClearError();
    EXPECT_FALSE(s.enumerateDirectory(nullptr, Sdlx::Storage::EnumerateCallback{}));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'callback' is invalid");
}

TEST_F(StorageTest, MoveConstructAndAssign)
{
    Sdlx::Storage a = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(a);
    SDL_Storage *const pa = a.get();
    Sdlx::Storage b(std::move(a));
    EXPECT_EQ(b.get(), pa);
    EXPECT_TRUE(b.owns());
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_FALSE(a.owns());

    Sdlx::Storage c = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(c);
    SDL_Storage *const pc = c.get();
    b = std::move(c);
    EXPECT_EQ(b.get(), pc);
    EXPECT_TRUE(b.owns());
    EXPECT_EQ(c.get(), nullptr);
    EXPECT_FALSE(c.owns());
    EXPECT_TRUE(b.writeFile("m.bin", std::vector<Uint8>{1}));

    Sdlx::Storage &ref = b;
    b = std::move(ref);
    ASSERT_TRUE(b);
    EXPECT_TRUE(b.writeFile("m2.bin", std::vector<Uint8>{2}));
}

TEST_F(StorageTest, BorrowNeverCloses)
{
    Sdlx::Storage owner = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(owner);
    {
        auto b = Sdlx::Storage::borrow(owner.get());
        EXPECT_FALSE(b.owns());
        EXPECT_EQ(b.get(), owner.get());
        EXPECT_TRUE(b.writeFile("b.bin", std::vector<Uint8>{4, 5}));
    }
    auto const data = owner.readFile("b.bin");
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(*data, (std::vector<Uint8>{4, 5}));
    auto b2 = Sdlx::Storage::borrow(owner.get());
    EXPECT_TRUE(b2.close());
    EXPECT_FALSE(b2);
    EXPECT_TRUE(owner.readFile("b.bin").has_value());
}

TEST_F(StorageTest, ReleaseThenCloseRaw)
{
    Sdlx::Storage owner = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(owner);
    SDL_Storage *raw = owner.release();
    EXPECT_NE(raw, nullptr);
    EXPECT_FALSE(owner);
    EXPECT_FALSE(owner.owns());
    EXPECT_TRUE(SDL_CloseStorage(raw));
}

TEST_F(StorageTest, ResetAdopts)
{
    Sdlx::Storage s;
    SDL_Storage *raw = SDL_OpenFileStorage(path().c_str());
    ASSERT_NE(raw, nullptr);
    s.reset(raw);
    EXPECT_EQ(s.get(), raw);
    EXPECT_TRUE(s.owns());
    EXPECT_TRUE(s.writeFile("r.bin", std::vector<Uint8>{1}));
    s.reset();
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.owns());
}

TEST_F(StorageTest, CloseEmpties)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.close());
    EXPECT_FALSE(s);
    EXPECT_FALSE(s.owns());
    EXPECT_TRUE(s.close());
}

TEST_F(StorageTest, Swap)
{
    std::filesystem::create_directory(dir_ / "one");
    std::filesystem::create_directory(dir_ / "two");
    Sdlx::Storage a = Sdlx::Storage::openFile((dir_ / "one").u8string().c_str());
    Sdlx::Storage b = Sdlx::Storage::openFile((dir_ / "two").u8string().c_str());
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_Storage *const pa = a.get();
    SDL_Storage *const pb = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), pb);
    EXPECT_EQ(b.get(), pa);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), pa);
    EXPECT_EQ(b.get(), pb);
}

TEST_F(StorageTest, WaitUntilReadyOnFileStorage)
{
    Sdlx::Storage s = Sdlx::Storage::openFile(path().c_str());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s.waitUntilReady(0));
    EXPECT_TRUE(s.waitUntilReady(10));
    EXPECT_TRUE(s.waitUntilReady(-1));
}

namespace
{

using StorageTestSupport::DefaultStorage;
using StorageTestSupport::MemoryStorage;
using StorageTestSupport::StorageLog;

constexpr char const *kUnsupported = "That operation is not supported";

Sdlx::Storage openMemory(std::shared_ptr<StorageLog> const &log)
{
    return Sdlx::Storage::open(std::make_unique<MemoryStorage>(log));
}

} // namespace

TEST(StorageInterfaceTest, ForwardsEveryOperation)
{
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);

    EXPECT_TRUE(storage.isReady());

    std::vector<Uint8> const bytes{1, 2, 3};
    EXPECT_TRUE(storage.writeFile("a.bin", bytes));
    EXPECT_EQ(log->files["a.bin"], bytes);

    Uint64 size = 0;
    EXPECT_TRUE(storage.getFileSize("a.bin", &size));
    EXPECT_EQ(size, 3u);

    SDL_PathInfo info{};
    EXPECT_TRUE(storage.getPathInfo("a.bin", &info));
    EXPECT_EQ(info.type, SDL_PATHTYPE_FILE);
    EXPECT_EQ(info.size, 3u);

    auto const read = storage.readFile("a.bin");
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(*read, bytes);

    Uint8 buffer[3] = {};
    EXPECT_TRUE(storage.readFile("a.bin", buffer, 3));
    EXPECT_EQ(buffer[0], 1);
    EXPECT_EQ(buffer[2], 3);

    EXPECT_TRUE(storage.createDirectory("dir"));
    EXPECT_TRUE(storage.writeFile("dir/b.bin", std::vector<Uint8>{4}));

    std::set<std::string> names;
    EXPECT_TRUE(storage.enumerateDirectory("", [&names](char const *, char const *fname) {
        names.insert(fname);
        return SDL_ENUM_CONTINUE;
    }));
    EXPECT_EQ(names, (std::set<std::string>{"a.bin", "dir"}));

    EXPECT_EQ(storage.globDirectory(nullptr, "*.bin"), (std::vector<std::string>{"a.bin"}));
    auto all = storage.globDirectory();
    std::sort(all.begin(), all.end());
    EXPECT_EQ(all, (std::vector<std::string>{"a.bin", "dir", "dir/b.bin"}));

    EXPECT_TRUE(storage.copyFile("a.bin", "c.bin"));
    EXPECT_EQ(log->files["c.bin"], bytes);
    EXPECT_TRUE(storage.renamePath("c.bin", "d.bin"));
    EXPECT_EQ(log->files.count("c.bin"), 0u);
    EXPECT_EQ(log->files["d.bin"], bytes);
    EXPECT_TRUE(storage.removePath("d.bin"));
    EXPECT_EQ(log->files.count("d.bin"), 0u);
    EXPECT_EQ(log->files.size(), 2u);

    EXPECT_EQ(storage.getSpaceRemaining(), 1000000u);

    for (char const *name : {"enumerateDirectory", "getPathInfo", "readFile", "writeFile", "createDirectory",
                             "removePath", "renamePath", "copyFile", "getSpaceRemaining"})
        EXPECT_NE(std::find(log->calls.begin(), log->calls.end(), name), log->calls.end()) << name;
}

TEST(StorageInterfaceTest, DefaultsAreUnsupported)
{
    auto log = std::make_shared<StorageLog>();
    {
        Sdlx::Storage storage = Sdlx::Storage::open(std::make_unique<DefaultStorage>(log));
        ASSERT_TRUE(storage);

        Uint64 size = 0;
        Uint8 buffer[1] = {};
        std::vector<Uint8> const data{1};

        SDL_ClearError();
        EXPECT_FALSE(storage.getFileSize("a", &size));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.getPathInfo("a", nullptr));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.readFile("a", buffer, 1));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.readFile("a").has_value());
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.writeFile("a", buffer, 1));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.writeFile("a", data));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.createDirectory("a"));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.removePath("a"));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.renamePath("a", "b"));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.copyFile("a", "b"));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);
        SDL_ClearError();
        EXPECT_FALSE(storage.enumerateDirectory("", [](char const *, char const *) { return SDL_ENUM_CONTINUE; }));
        EXPECT_STREQ(SDL_GetError(), kUnsupported);

        EXPECT_TRUE(storage.globDirectory().empty());

        SDL_ClearError();
        EXPECT_EQ(storage.getSpaceRemaining(), 0u);
        EXPECT_STREQ(SDL_GetError(), kUnsupported);

        EXPECT_TRUE(storage.isReady());
        EXPECT_TRUE(storage.close());
    }
    EXPECT_EQ(log->destroys, 1);
}

TEST(StorageInterfaceTest, InvalidArgumentsNeverReachInterface)
{
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);

    Uint64 size = 0;
    Uint8 buffer[1] = {};
    EXPECT_FALSE(storage.getFileSize(nullptr, &size));
    EXPECT_FALSE(storage.getFileSize("a\\b", &size));
    EXPECT_FALSE(storage.getFileSize("../a", &size));
    EXPECT_FALSE(storage.getPathInfo(nullptr, nullptr));
    EXPECT_FALSE(storage.getPathInfo("a\\b", nullptr));
    EXPECT_FALSE(storage.getPathInfo("../a", nullptr));
    EXPECT_FALSE(storage.readFile(nullptr, buffer, 1));
    EXPECT_FALSE(storage.readFile("a\\b", buffer, 1));
    EXPECT_FALSE(storage.readFile("../a", buffer, 1));
    EXPECT_FALSE(storage.readFile("a", nullptr, 1));
    EXPECT_FALSE(storage.writeFile(nullptr, buffer, 1));
    EXPECT_FALSE(storage.writeFile("a\\b", buffer, 1));
    EXPECT_FALSE(storage.writeFile("../a", buffer, 1));
    EXPECT_FALSE(storage.writeFile("a", nullptr, 1));
    EXPECT_FALSE(storage.createDirectory(nullptr));
    EXPECT_FALSE(storage.createDirectory("a\\b"));
    EXPECT_FALSE(storage.createDirectory("../a"));
    EXPECT_FALSE(storage.removePath(nullptr));
    EXPECT_FALSE(storage.removePath("a\\b"));
    EXPECT_FALSE(storage.removePath("../a"));
    EXPECT_FALSE(storage.renamePath(nullptr, "b"));
    EXPECT_FALSE(storage.renamePath("a", nullptr));
    EXPECT_FALSE(storage.renamePath("a\\b", "b"));
    EXPECT_FALSE(storage.renamePath("a", "../b"));
    EXPECT_FALSE(storage.copyFile(nullptr, "b"));
    EXPECT_FALSE(storage.copyFile("a", nullptr));
    EXPECT_FALSE(storage.copyFile("a\\b", "b"));
    EXPECT_FALSE(storage.copyFile("a", "../b"));
    EXPECT_FALSE(storage.enumerateDirectory("a\\b", [](char const *, char const *) { return SDL_ENUM_CONTINUE; }));
    EXPECT_FALSE(storage.enumerateDirectory("../a", [](char const *, char const *) { return SDL_ENUM_CONTINUE; }));
    EXPECT_FALSE(storage.enumerateDirectory("", Sdlx::Storage::EnumerateCallback{}));

    EXPECT_TRUE(log->calls.empty());
}

TEST(StorageInterfaceTest, CloseOnceOnDestruction)
{
    auto log = std::make_shared<StorageLog>();
    {
        Sdlx::Storage storage = openMemory(log);
        ASSERT_TRUE(storage);
        EXPECT_EQ(log->closes, 0);
        EXPECT_EQ(log->destroys, 0);
    }
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST(StorageInterfaceTest, ResetToOwnStorageKeepsIt)
{
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    SDL_Storage *raw = storage.get();

    storage.reset(raw);
    EXPECT_EQ(storage.get(), raw);
    EXPECT_TRUE(storage.owns());
    EXPECT_EQ(log->closes, 0);
    EXPECT_EQ(log->destroys, 0);

    storage.reset();
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST(StorageInterfaceTest, CloseOnceOnReset)
{
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    storage.reset();
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
    EXPECT_FALSE(storage);
}

TEST(StorageInterfaceTest, CloseOnceOnClose)
{
    auto log = std::make_shared<StorageLog>();
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    EXPECT_TRUE(storage.close());
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
    EXPECT_TRUE(storage.close());
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST(StorageInterfaceTest, CloseOnceOnMoveAssignment)
{
    auto log = std::make_shared<StorageLog>();
    auto log2 = std::make_shared<StorageLog>();
    {
        Sdlx::Storage storage = openMemory(log);
        ASSERT_TRUE(storage);
        storage = openMemory(log2);
        EXPECT_EQ(log->closes, 1);
        EXPECT_EQ(log->destroys, 1);
        EXPECT_EQ(log2->closes, 0);
        EXPECT_EQ(log2->destroys, 0);
    }
    EXPECT_EQ(log2->closes, 1);
    EXPECT_EQ(log2->destroys, 1);
}

TEST(StorageInterfaceTest, CloseFailureIsReturned)
{
    auto log = std::make_shared<StorageLog>();
    log->closeResult = false;
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    EXPECT_FALSE(storage.close());
    EXPECT_FALSE(storage);
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

TEST(StorageInterfaceTest, OpenNullDeletesNothing)
{
    SDL_ClearError();
    Sdlx::Storage storage = Sdlx::Storage::open(std::unique_ptr<Sdlx::StorageInterface>{});
    EXPECT_FALSE(storage);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'iface' is invalid");
}

TEST(StorageInterfaceTest, WaitUntilReadyAfterPolls)
{
    auto log = std::make_shared<StorageLog>();
    log->readyAfter = 3;
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    EXPECT_TRUE(storage.waitUntilReady(5000));
    EXPECT_EQ(log->readyCalls, 3);

    auto log2 = std::make_shared<StorageLog>();
    log2->readyAfter = 2;
    Sdlx::Storage storage2 = openMemory(log2);
    ASSERT_TRUE(storage2);
    EXPECT_TRUE(storage2.waitUntilReady(-1));
}

TEST(StorageInterfaceTest, WaitUntilReadyTimesOut)
{
    auto log = std::make_shared<StorageLog>();
    log->readyAfter = -1;
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    SDL_ClearError();
    auto const start = std::chrono::steady_clock::now();
    EXPECT_FALSE(storage.waitUntilReady(20));
    auto const elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_STREQ(SDL_GetError(), "The storage is not ready");
    EXPECT_GE(elapsed, std::chrono::milliseconds(20));
    EXPECT_GE(log->readyCalls, 2);
}

TEST(StorageInterfaceTest, WaitUntilReadyZeroTimeoutChecksOnce)
{
    auto log = std::make_shared<StorageLog>();
    log->readyAfter = -1;
    Sdlx::Storage storage = openMemory(log);
    ASSERT_TRUE(storage);
    EXPECT_FALSE(storage.waitUntilReady(0));
    EXPECT_EQ(log->readyCalls, 1);

    auto log2 = std::make_shared<StorageLog>();
    log2->readyAfter = 0;
    Sdlx::Storage storage2 = openMemory(log2);
    ASSERT_TRUE(storage2);
    EXPECT_TRUE(storage2.waitUntilReady(0));
}
