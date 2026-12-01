// Tests for IOStream.

#include <Sdlx/IOStream.h>

#include "IOStreamTestInterface.h"

#include <gtest/gtest.h>

#include <cstdarg>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

using Sdlx::IOStream;
using Sdlx::IOStreamInterface;
using namespace IOStreamTestSupport;

static_assert(!std::is_copy_constructible_v<IOStream>);
static_assert(!std::is_copy_assignable_v<IOStream>);
static_assert(std::is_nothrow_move_constructible_v<IOStream>);
static_assert(std::is_nothrow_move_assignable_v<IOStream>);
static_assert(std::is_nothrow_swappable_v<IOStream>);
static_assert(!std::is_convertible_v<SDL_IOStream *, IOStream>);
static_assert(!std::is_convertible_v<IOStream, bool>);
static_assert(std::is_abstract_v<IOStreamInterface>);
static_assert(std::has_virtual_destructor_v<IOStreamInterface>);

namespace
{

// A path in the temporary directory that is deleted, if the file exists, when the TempFile is created and destroyed
class TempFile
{
  public:
    explicit TempFile(char const *name)
        : path_(std::filesystem::temp_directory_path() / (std::string("SdlxIOStreamTest_") + name + ".bin")),
          string_(path_.string())
    {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    ~TempFile()
    {
        std::error_code ignored;
        std::filesystem::remove(path_, ignored);
    }
    TempFile(TempFile const &) = delete;
    TempFile &operator=(TempFile const &) = delete;

    char const *c_str() const { return string_.c_str(); }

  private:
    std::filesystem::path path_;
    std::string string_;
};

// Calls IOStream::vprintf with a variable argument list
std::size_t callVprintf(IOStream &stream, char const *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    std::size_t const written = stream.vprintf(fmt, args);
    va_end(args);
    return written;
}

// Returns the bytes as a string
std::string toString(Uint8 const *bytes, std::size_t size)
{
    return std::string(reinterpret_cast<char const *>(bytes), size);
}

std::string toString(std::vector<Uint8> const &bytes)
{
    return toString(bytes.data(), bytes.size());
}

// Returns the data pointer of a dynamic stream
Uint8 const *dynamicData(IOStream const &stream)
{
    return static_cast<Uint8 const *>(stream.getProperties().getPointer(SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER));
}

// A stream that supports nothing but close
class ReadOnlyInterface final : public IOStreamInterface
{
  public:
    explicit ReadOnlyInterface(std::shared_ptr<int> closes) : closes_(std::move(closes)) {}

    bool close() override
    {
        ++*closes_;
        return true;
    }

  private:
    std::shared_ptr<int> closes_;
};

} // namespace

// A default-constructed IOStream is empty
TEST(IOStreamTest, DefaultIsEmpty)
{
    IOStream s;
    EXPECT_FALSE(static_cast<bool>(s));
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(s.owns());
}

// Every operation on an empty IOStream fails
TEST(IOStreamTest, EmptyStreamFails)
{
    IOStream s;
    char buf[2] = {};
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_ERROR);
    EXPECT_EQ(s.getSize(), -1);
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), -1);
    EXPECT_EQ(s.tell(), -1);
    EXPECT_EQ(s.read(buf, 1), std::size_t{0});
    EXPECT_EQ(s.write(buf, 1), std::size_t{0});
    EXPECT_FALSE(s.flush());
    Uint8 v = 0;
    EXPECT_FALSE(s.readU8(v));
    EXPECT_FALSE(s.writeU8(1));
    EXPECT_EQ(s.print("x"), std::size_t{0});
    EXPECT_EQ(s.printf("%d", 1), std::size_t{0});
    EXPECT_FALSE(static_cast<bool>(s.getProperties()));
    EXPECT_TRUE(s.close());
}

// A dynamic stream reads back what was written
TEST(IOStreamTest, DynamicStreamWritesAndReadsBack)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.write("hello", 5), std::size_t{5});
    EXPECT_EQ(s.tell(), 5);
    EXPECT_EQ(s.getSize(), 5);
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    char buf[5] = {};
    EXPECT_EQ(s.read(buf, 5), std::size_t{5});
    EXPECT_EQ(std::string(buf, 5), "hello");
    EXPECT_EQ(s.read(buf, 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_EOF);
}

// A dynamic stream's data is at its properties
TEST(IOStreamTest, DynamicStreamKeepsItsDataInItsProperties)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.write("abc", 3), std::size_t{3});
    Uint8 const *data = dynamicData(s);
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(toString(data, 3), "abc");
}

// A memory stream uses the caller's memory
TEST(IOStreamTest, FromMemoryUsesCallerMemory)
{
    char buffer[4] = {'a', 'b', 'c', 'd'};
    IOStream s = IOStream::fromMemory(buffer, 4);
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.write("xy", 2), std::size_t{2});
    EXPECT_EQ(std::string(buffer, 2), "xy");
    char rest[2] = {};
    EXPECT_EQ(s.read(rest, 2), std::size_t{2});
    EXPECT_EQ(std::string(rest, 2), "cd");
}

// A memory stream clamps seeks and stops writing at the end
TEST(IOStreamTest, FromMemoryStopsAtTheEnd)
{
    char buffer[4] = {'a', 'b', 'c', 'd'};
    IOStream s = IOStream::fromMemory(buffer, 4);
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.seek(10, SDL_IO_SEEK_SET), 4);
    SDL_ClearError();
    EXPECT_EQ(s.write("z", 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_ERROR);
    EXPECT_STREQ(SDL_GetError(), "Memory buffer is full");
    EXPECT_EQ(s.seek(2, SDL_IO_SEEK_SET), 2);
    char big[4] = {};
    EXPECT_EQ(s.read(big, 4), std::size_t{2});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_EOF);
}

// A const memory stream reads but does not write
TEST(IOStreamTest, FromConstMemoryIsReadOnly)
{
    static char const data[] = "abc";
    IOStream s = IOStream::fromConstMemory(data, 3);
    ASSERT_TRUE(static_cast<bool>(s));
    char buf[3] = {};
    EXPECT_EQ(s.read(buf, 3), std::size_t{3});
    EXPECT_EQ(std::string(buf, 3), "abc");
    EXPECT_EQ(s.write("x", 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_READONLY);

    SDL_ClearError();
    IOStream bad = IOStream::fromConstMemory(nullptr, 1);
    EXPECT_FALSE(static_cast<bool>(bad));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mem' is invalid");
}

// A buffer stream owns its data
TEST(IOStreamTest, FromBufferOwnsItsData)
{
    IOStream s;
    {
        std::vector<Uint8> v{1, 2, 3, 4};
        s = IOStream::fromBuffer(v);
        v.assign(4, 0);
    }
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.getSize(), 4);
    Uint8 buf[4] = {};
    EXPECT_EQ(s.read(buf, 4), std::size_t{4});
    EXPECT_EQ(buf[0], 1);
    EXPECT_EQ(buf[1], 2);
    EXPECT_EQ(buf[2], 3);
    EXPECT_EQ(buf[3], 4);
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    EXPECT_TRUE(s.writeU8(9));
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    Uint8 first = 0;
    EXPECT_TRUE(s.readU8(first));
    EXPECT_EQ(first, 9);
}

// A buffer stream is fixed in size
TEST(IOStreamTest, FromBufferStopsAtTheEnd)
{
    IOStream s = IOStream::fromBuffer(std::vector<Uint8>{1, 2});
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.seek(10, SDL_IO_SEEK_SET), 2);
    EXPECT_EQ(s.seek(-5, SDL_IO_SEEK_CUR), 0);
    SDL_ClearError();
    EXPECT_EQ(s.seek(0, static_cast<SDL_IOWhence>(7)), -1);
    EXPECT_STREQ(SDL_GetError(), "Unknown value for 'whence'");
    EXPECT_EQ(s.seek(1, SDL_IO_SEEK_SET), 1);
    char buf[4] = {};
    EXPECT_EQ(s.read(buf, 4), std::size_t{1});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_EOF);
    SDL_ClearError();
    EXPECT_EQ(s.write("z", 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_ERROR);
    EXPECT_STREQ(SDL_GetError(), "Memory buffer is full");

    IOStream empty = IOStream::fromBuffer(std::vector<Uint8>{});
    EXPECT_TRUE(static_cast<bool>(empty));
    EXPECT_EQ(empty.getSize(), 0);
}

// A file stream writes and reads a file
TEST(IOStreamTest, FileStreamRoundTrip)
{
    TempFile file("RoundTrip");
    {
        IOStream w = IOStream::fromFile(file.c_str(), "wb");
        ASSERT_TRUE(static_cast<bool>(w));
        EXPECT_EQ(w.write("hello", 5), std::size_t{5});
        EXPECT_TRUE(w.close());
    }
    IOStream r = IOStream::fromFile(file.c_str(), "rb");
    ASSERT_TRUE(static_cast<bool>(r));
    EXPECT_EQ(r.getSize(), 5);
    char buf[5] = {};
    EXPECT_EQ(r.read(buf, 5), std::size_t{5});
    EXPECT_EQ(std::string(buf, 5), "hello");
}

// Opening fails for a missing file or a null argument
TEST(IOStreamTest, OpeningAMissingFileFails)
{
    TempFile file("Missing");
    SDL_ClearError();
    IOStream missing = IOStream::fromFile(file.c_str(), "rb");
    EXPECT_FALSE(static_cast<bool>(missing));
    EXPECT_STRNE(SDL_GetError(), "");

    SDL_ClearError();
    IOStream noFile = IOStream::fromFile(nullptr, "rb");
    EXPECT_FALSE(static_cast<bool>(noFile));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'file' is invalid");

    SDL_ClearError();
    IOStream noMode = IOStream::fromFile(file.c_str(), nullptr);
    EXPECT_FALSE(static_cast<bool>(noMode));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'mode' is invalid");
}

// Typed values use the byte order they name
TEST(IOStreamTest, TypedReadsAndWritesUseTheirByteOrder)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_TRUE(s.writeU8(0xAB));
    EXPECT_TRUE(s.writeS8(-2));
    EXPECT_TRUE(s.writeU16LE(0x1234));
    EXPECT_TRUE(s.writeU16BE(0x1234));
    EXPECT_TRUE(s.writeS16LE(-2));
    EXPECT_TRUE(s.writeS16BE(-2));
    EXPECT_TRUE(s.writeU32LE(0x12345678));
    EXPECT_TRUE(s.writeU32BE(0x12345678));
    EXPECT_TRUE(s.writeS32LE(-2));
    EXPECT_TRUE(s.writeS32BE(-2));
    EXPECT_TRUE(s.writeU64LE(0x0102030405060708));
    EXPECT_TRUE(s.writeU64BE(0x0102030405060708));
    EXPECT_TRUE(s.writeS64LE(-2));
    EXPECT_TRUE(s.writeS64BE(-2));

    Uint8 const *d = dynamicData(s);
    ASSERT_NE(d, nullptr);
    Uint8 const expected16[] = {0x34, 0x12, 0x12, 0x34};
    EXPECT_EQ(std::memcmp(d + 2, expected16, 4), 0);
    Uint8 const expected32[] = {0x78, 0x56, 0x34, 0x12, 0x12, 0x34, 0x56, 0x78};
    EXPECT_EQ(std::memcmp(d + 10, expected32, 8), 0);
    Uint8 const expected64[] = {0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01,
                                0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    EXPECT_EQ(std::memcmp(d + 26, expected64, 16), 0);

    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    Uint8 u8 = 0;
    Sint8 s8 = 0;
    Uint16 u16le = 0, u16be = 0;
    Sint16 s16le = 0, s16be = 0;
    Uint32 u32le = 0, u32be = 0;
    Sint32 s32le = 0, s32be = 0;
    Uint64 u64le = 0, u64be = 0;
    Sint64 s64le = 0, s64be = 0;
    EXPECT_TRUE(s.readU8(u8));
    EXPECT_TRUE(s.readS8(s8));
    EXPECT_TRUE(s.readU16LE(u16le));
    EXPECT_TRUE(s.readU16BE(u16be));
    EXPECT_TRUE(s.readS16LE(s16le));
    EXPECT_TRUE(s.readS16BE(s16be));
    EXPECT_TRUE(s.readU32LE(u32le));
    EXPECT_TRUE(s.readU32BE(u32be));
    EXPECT_TRUE(s.readS32LE(s32le));
    EXPECT_TRUE(s.readS32BE(s32be));
    EXPECT_TRUE(s.readU64LE(u64le));
    EXPECT_TRUE(s.readU64BE(u64be));
    EXPECT_TRUE(s.readS64LE(s64le));
    EXPECT_TRUE(s.readS64BE(s64be));
    EXPECT_EQ(u8, 0xAB);
    EXPECT_EQ(s8, -2);
    EXPECT_EQ(u16le, 0x1234);
    EXPECT_EQ(u16be, 0x1234);
    EXPECT_EQ(s16le, -2);
    EXPECT_EQ(s16be, -2);
    EXPECT_EQ(u32le, Uint32{0x12345678});
    EXPECT_EQ(u32be, Uint32{0x12345678});
    EXPECT_EQ(s32le, -2);
    EXPECT_EQ(s32be, -2);
    EXPECT_EQ(u64le, Uint64{0x0102030405060708});
    EXPECT_EQ(u64be, Uint64{0x0102030405060708});
    EXPECT_EQ(s64le, -2);
    EXPECT_EQ(s64be, -2);
}

// A typed read past the end fails
TEST(IOStreamTest, TypedReadPastTheEndFails)
{
    IOStream s = IOStream::fromBuffer(std::vector<Uint8>{1, 2});
    ASSERT_TRUE(static_cast<bool>(s));
    Uint32 v = 0;
    EXPECT_FALSE(s.readU32LE(v));
    EXPECT_EQ(s.tell(), 2);
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    Uint16 w = 0;
    EXPECT_TRUE(s.readU16BE(w));
    EXPECT_EQ(w, 0x0102);
}

// print, printf and vprintf write formatted text
TEST(IOStreamTest, PrintWritesFormattedText)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.printf("%d-%s", 42, "ab"), std::size_t{5});
    EXPECT_EQ(s.print("xyz"), std::size_t{3});
    EXPECT_EQ(callVprintf(s, "<%c>", 'q'), std::size_t{3});
    EXPECT_EQ(s.getSize(), 11);
    Uint8 const *data = dynamicData(s);
    ASSERT_NE(data, nullptr);
    EXPECT_EQ(toString(data, 11), "42-abxyz<q>");

    SDL_ClearError();
    EXPECT_EQ(s.print(nullptr), std::size_t{0});
    EXPECT_STREQ(SDL_GetError(), "Parameter 'text' is invalid");
}

// Flushing a dynamic stream succeeds
TEST(IOStreamTest, FlushSucceeds)
{
    IOStream s = IOStream::dynamic();
    EXPECT_TRUE(s.flush());
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_READY);
}

// A null buffer is refused
TEST(IOStreamTest, ReadAndWriteRefuseANullBuffer)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    SDL_ClearError();
    EXPECT_EQ(s.read(nullptr, 4), std::size_t{0});
    EXPECT_STREQ(SDL_GetError(), "Parameter 'buffer' is invalid");
    SDL_ClearError();
    EXPECT_EQ(s.write(nullptr, 4), std::size_t{0});
    EXPECT_STREQ(SDL_GetError(), "Parameter 'data' is invalid");
    EXPECT_EQ(s.write(nullptr, 0), std::size_t{0});
}

// Move construction transfers ownership
TEST(IOStreamTest, MoveConstructionTransfersOwnership)
{
    IOStream a = IOStream::dynamic();
    SDL_IOStream *raw = a.get();
    ASSERT_NE(raw, nullptr);
    IOStream b(std::move(a));
    EXPECT_EQ(b.get(), raw);
    EXPECT_FALSE(static_cast<bool>(a)); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
}

// Move assignment closes the stream that was owned
TEST(IOStreamTest, MoveAssignmentClosesTheOldStream)
{
    auto log = std::make_shared<StreamLog>();
    IOStream a = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(a));
    a = IOStream::dynamic();
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
    EXPECT_TRUE(static_cast<bool>(a));
}

// Assigning a stream to itself keeps it
TEST(IOStreamTest, SelfMoveAssignmentKeepsTheStream)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    SDL_IOStream *raw = s.get();
    IOStream &alias = s;
    s = std::move(alias);
    EXPECT_EQ(s.get(), raw);
    EXPECT_EQ(log->closes, 0);
}

// release gives the stream to the caller
TEST(IOStreamTest, ReleaseGivesUpOwnership)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    SDL_IOStream *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(static_cast<bool>(s));
    EXPECT_EQ(log->closes, 0);
    EXPECT_TRUE(SDL_CloseIO(raw));
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

// reset closes the old stream and adopts the new one
TEST(IOStreamTest, ResetClosesTheOldStreamAndAdoptsTheNewOne)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    SDL_IOStream *raw = SDL_IOFromDynamicMem();
    ASSERT_NE(raw, nullptr);
    s.reset(raw);
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(s.get(), raw);
    EXPECT_TRUE(s.owns());
    s.reset(raw);
    EXPECT_EQ(s.get(), raw);
    s.reset();
    EXPECT_FALSE(static_cast<bool>(s));
}

// swap exchanges the streams
TEST(IOStreamTest, SwapExchangesStreams)
{
    IOStream a = IOStream::dynamic();
    IOStream b = IOStream::dynamic();
    SDL_IOStream *rawA = a.get();
    SDL_IOStream *rawB = b.get();
    a.swap(b);
    EXPECT_EQ(a.get(), rawB);
    EXPECT_EQ(b.get(), rawA);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), rawA);
    EXPECT_EQ(b.get(), rawB);
}

// close returns the result of closing the stream and empties the IOStream
TEST(IOStreamTest, CloseReportsTheResultAndEmpties)
{
    auto log = std::make_shared<StreamLog>();
    log->closeResult = false;
    IOStream s = IOStream::open(makeRecording(log));
    EXPECT_FALSE(s.close());
    EXPECT_FALSE(static_cast<bool>(s));
    EXPECT_EQ(log->destroys, 1);
    EXPECT_TRUE(s.close());
}

// A saved file loads back
TEST(IOStreamTest, SaveFileThenLoadFile)
{
    TempFile file("SaveLoad");
    EXPECT_TRUE(IOStream::saveFile(file.c_str(), "hello", 5));
    std::size_t size = 0;
    auto data = IOStream::loadFile(file.c_str(), size);
    ASSERT_NE(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{5});
    EXPECT_EQ(toString(data.get(), 5), "hello");
    EXPECT_EQ(data.get()[5], 0);
}

// Loading a missing file fails
TEST(IOStreamTest, LoadingAMissingFileFails)
{
    TempFile file("LoadMissing");
    std::size_t size = 7;
    auto data = IOStream::loadFile(file.c_str(), size);
    EXPECT_EQ(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{0});
}

// Loading from an lvalue stream leaves it open
TEST(IOStreamTest, LoadFileFromAStreamLeavesItOpen)
{
    auto log = std::make_shared<StreamLog>();
    log->data = {'a', 'b', 'c'};
    IOStream s = IOStream::open(makeRecording(log));
    std::size_t size = 0;
    auto data = IOStream::loadFile(s, size);
    ASSERT_NE(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{3});
    EXPECT_EQ(toString(data.get(), 3), "abc");
    EXPECT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(log->closes, 0);
    EXPECT_EQ(s.tell(), 3);
}

// Loading from an rvalue stream closes it
TEST(IOStreamTest, LoadFileFromAMovedStreamClosesIt)
{
    auto log = std::make_shared<StreamLog>();
    log->data = {'a', 'b', 'c'};
    IOStream s = IOStream::open(makeRecording(log));
    std::size_t size = 0;
    auto data = IOStream::loadFile(std::move(s), size);
    ASSERT_NE(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{3});
    EXPECT_EQ(toString(data.get(), 3), "abc");
    EXPECT_FALSE(static_cast<bool>(s)); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);

    auto log2 = std::make_shared<StreamLog>();
    log2->data = {'x'};
    auto data2 = IOStream::loadFile(IOStream::open(makeRecording(log2)), size);
    EXPECT_NE(data2.get(), nullptr);
    EXPECT_EQ(log2->closes, 1);
}

// Saving to an lvalue stream leaves it open
TEST(IOStreamTest, SaveFileToAStreamLeavesItOpen)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    EXPECT_TRUE(IOStream::saveFile(s, "xy", 2));
    EXPECT_EQ(toString(log->data), "xy");
    EXPECT_EQ(log->closes, 0);
}

// Saving to an rvalue stream closes it
TEST(IOStreamTest, SaveFileToAMovedStreamClosesIt)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    EXPECT_TRUE(IOStream::saveFile(std::move(s), "xy", 2));
    EXPECT_EQ(log->closes, 1);
    EXPECT_FALSE(static_cast<bool>(s)); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
}

// A failed close fails the save
TEST(IOStreamTest, SaveFileToAMovedStreamFailsIfTheCloseFails)
{
    auto log = std::make_shared<StreamLog>();
    log->closeResult = false;
    EXPECT_FALSE(IOStream::saveFile(IOStream::open(makeRecording(log)), "xy", 2));
    EXPECT_EQ(toString(log->data), "xy");
    EXPECT_EQ(log->closes, 1);
}

// The stream is closed even when the save fails
TEST(IOStreamTest, SaveFileToAMovedStreamClosesItEvenOnFailure)
{
    auto closes = std::make_shared<int>(0);
    EXPECT_FALSE(IOStream::saveFile(IOStream::open(std::make_unique<ReadOnlyInterface>(closes)), "xy", 2));
    EXPECT_EQ(*closes, 1);
}

// The stream forms refuse an empty stream
TEST(IOStreamTest, EmptyStreamFormsFail)
{
    IOStream empty;
    std::size_t size = 7;
    SDL_ClearError();
    auto data = IOStream::loadFile(empty, size);
    EXPECT_EQ(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{0});
    EXPECT_STREQ(SDL_GetError(), "Parameter 'src' is invalid");
    auto data2 = IOStream::loadFile(IOStream(), size);
    EXPECT_EQ(data2.get(), nullptr);
    EXPECT_FALSE(IOStream::saveFile(empty, "x", 1));
    EXPECT_FALSE(IOStream::saveFile(IOStream(), "x", 1));
}

namespace
{

// A stream whose read reports that it is not ready
class NotReadyInterface final : public IOStreamInterface
{
  public:
    std::size_t read(void *, std::size_t, SDL_IOStatus &status) override
    {
        status = SDL_IO_STATUS_NOT_READY;
        return 0;
    }
};

// A stream that supports nothing at all
class Minimal final : public IOStreamInterface
{
};

// A stream that overrides only seek, over a fixed length of 10
class SeekOnlyInterface final : public IOStreamInterface
{
  public:
    Sint64 seek(Sint64 offset, SDL_IOWhence whence) override
    {
        Sint64 target = 0;
        switch (whence)
        {
        case SDL_IO_SEEK_SET:
            target = offset;
            break;
        case SDL_IO_SEEK_CUR:
            target = position_ + offset;
            break;
        case SDL_IO_SEEK_END:
            target = 10 + offset;
            break;
        default:
            return -1;
        }
        position_ = target < 0 ? 0 : (target > 10 ? 10 : target);
        return position_;
    }

  private:
    Sint64 position_ = 0;
};

} // namespace

// Every function of the interface is adapted
TEST(IOStreamInterfaceTest, OpenAdaptsEveryFunction)
{
    auto log = std::make_shared<StreamLog>();
    log->data = {'a', 'b', 'c', 'd', 'e', 'f'};
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.getSize(), 6);
    EXPECT_EQ(s.seek(2, SDL_IO_SEEK_SET), 2);
    EXPECT_EQ(s.tell(), 2);
    char buf[2] = {};
    EXPECT_EQ(s.read(buf, 2), std::size_t{2});
    EXPECT_EQ(std::string(buf, 2), "cd");
    EXPECT_EQ(s.write("XY", 2), std::size_t{2});
    EXPECT_EQ(toString(log->data), "abcdXY");
    EXPECT_TRUE(s.flush());
    for (char const *event : {"size", "seek", "read", "write", "flush"})
    {
        EXPECT_NE(std::find(log->events.begin(), log->events.end(), event), log->events.end()) << event;
    }

    IOStream n = IOStream::open(std::make_unique<NotReadyInterface>());
    ASSERT_TRUE(static_cast<bool>(n));
    char one[1] = {};
    EXPECT_EQ(n.read(one, 1), std::size_t{0});
    EXPECT_EQ(n.getStatus(), SDL_IO_STATUS_NOT_READY);
}

// The interface is closed once, then deleted
TEST(IOStreamInterfaceTest, TheInterfaceIsClosedOnceThenDeleted)
{
    auto log = std::make_shared<StreamLog>();
    {
        IOStream s = IOStream::open(makeRecording(log));
        ASSERT_TRUE(static_cast<bool>(s));
        EXPECT_EQ(log->closes, 0);
        EXPECT_EQ(log->destroys, 0);
    }
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
    ASSERT_GE(log->events.size(), std::size_t{2});
    EXPECT_EQ(log->events[log->events.size() - 2], "close");
    EXPECT_EQ(log->events[log->events.size() - 1], "destroy");
}

// close returns the close result of the interface
TEST(IOStreamInterfaceTest, CloseResultIsReturned)
{
    auto log = std::make_shared<StreamLog>();
    log->closeResult = false;
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_FALSE(s.close());
    EXPECT_EQ(log->destroys, 1);
}

// The defaults behave like a missing function
TEST(IOStreamInterfaceTest, DefaultsBehaveLikeAMissingFunction)
{
    IOStream s = IOStream::open(std::make_unique<Minimal>());
    ASSERT_TRUE(static_cast<bool>(s));
    char buf[1] = {};
    SDL_ClearError();
    EXPECT_EQ(s.read(buf, 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_WRITEONLY);
    EXPECT_STREQ(SDL_GetError(), "That operation is not supported");
    EXPECT_EQ(s.write(buf, 1), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_READONLY);
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), -1);
    EXPECT_EQ(s.getSize(), -1);
    EXPECT_TRUE(s.flush());
    EXPECT_TRUE(s.close());
}

// The default size seeks to the end
TEST(IOStreamInterfaceTest, DefaultSizeSeeksToTheEnd)
{
    IOStream s = IOStream::open(std::make_unique<SeekOnlyInterface>());
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.seek(3, SDL_IO_SEEK_SET), 3);
    EXPECT_EQ(s.getSize(), 10);
    EXPECT_EQ(s.tell(), 3);
}

// Opening without an interface fails
TEST(IOStreamInterfaceTest, OpenWithoutAnInterfaceFails)
{
    SDL_ClearError();
    IOStream s = IOStream::open(nullptr);
    EXPECT_FALSE(static_cast<bool>(s));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'iface' is invalid");
}

// A released stream is closed by SDL
TEST(IOStreamInterfaceTest, ReleasedStreamIsClosedBySDL)
{
    auto log = std::make_shared<StreamLog>();
    SDL_IOStream *raw = IOStream::open(makeRecording(log)).release();
    ASSERT_NE(raw, nullptr);
    EXPECT_EQ(log->closes, 0);
    EXPECT_TRUE(SDL_CloseIO(raw));
    ASSERT_GE(log->events.size(), std::size_t{2});
    EXPECT_EQ(log->events[log->events.size() - 2], "close");
    EXPECT_EQ(log->events[log->events.size() - 1], "destroy");
}

// Borrowing nullptr gives an empty IOStream
TEST(IOStreamLifetime, BorrowNullIsEmpty)
{
    IOStream b = IOStream::borrow(nullptr);
    EXPECT_FALSE(static_cast<bool>(b));
}

// A borrowed handle never closes the stream
TEST(IOStreamLifetime, BorrowNeverCloses)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    {
        IOStream b = IOStream::borrow(s.get());
        EXPECT_TRUE(static_cast<bool>(b));
        EXPECT_FALSE(b.owns());
        EXPECT_EQ(b.get(), s.get());
    }
    EXPECT_EQ(log->closes, 0);
    EXPECT_EQ(s.write("x", 1), std::size_t{1});
}

// A borrowed handle reads as empty once the owner closes the stream
TEST(IOStreamLifetime, BorrowedReadsAsEmptyOnceTheOwnerCloses)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    IOStream b = IOStream::borrow(s.get());
    ASSERT_TRUE(static_cast<bool>(b));
    EXPECT_TRUE(s.close());
    EXPECT_FALSE(static_cast<bool>(b));
    EXPECT_EQ(b.get(), nullptr);
    SDL_SetError("unchanged");
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// Closing a borrowed handle leaves the stream open
TEST(IOStreamLifetime, BorrowedCloseLeavesTheStreamOpen)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    IOStream b = IOStream::borrow(s.get());
    ASSERT_TRUE(static_cast<bool>(b));
    EXPECT_TRUE(b.close());
    EXPECT_FALSE(static_cast<bool>(b));
    EXPECT_EQ(log->closes, 0);
    EXPECT_EQ(s.write("x", 1), std::size_t{1});
}

// The closing forms leave a borrowed stream open
TEST(IOStreamLifetime, ClosingFormsLeaveABorrowedStreamOpen)
{
    auto log = std::make_shared<StreamLog>();
    IOStream s = IOStream::open(makeRecording(log));
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_TRUE(IOStream::saveFile(IOStream::borrow(s.get()), "ab", 2));
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    std::size_t size = 0;
    auto data = IOStream::loadFile(IOStream::borrow(s.get()), size);
    EXPECT_NE(data.get(), nullptr);
    EXPECT_EQ(size, std::size_t{2});
    EXPECT_EQ(log->closes, 0);
    EXPECT_TRUE(static_cast<bool>(s));
}

// An owner stays usable after SDL_Quit
TEST(IOStreamLifetime, OwnerSurvivesQuit)
{
    static char const constBytes[] = {'p', 'q', 'r'};
    TempFile file("OwnerSurvivesQuit");
    auto log = std::make_shared<StreamLog>();
    log->data = {'a', 'b', 'c'};
    IOStream recording = IOStream::open(makeRecording(log));
    IOStream buffer = IOStream::fromBuffer({1, 2, 3});
    IOStream constant = IOStream::fromConstMemory(constBytes, sizeof(constBytes));
    IOStream fileStream = IOStream::fromFile(file.c_str(), "w+b");
    ASSERT_TRUE(static_cast<bool>(recording));
    ASSERT_TRUE(static_cast<bool>(buffer));
    ASSERT_TRUE(static_cast<bool>(constant));
    ASSERT_TRUE(static_cast<bool>(fileStream));

    SDL_Quit();

    ASSERT_TRUE(static_cast<bool>(recording));
    ASSERT_TRUE(static_cast<bool>(buffer));
    ASSERT_TRUE(static_cast<bool>(constant));
    ASSERT_TRUE(static_cast<bool>(fileStream));
    char buf[3] = {};
    EXPECT_EQ(recording.read(buf, 3), std::size_t{3});
    EXPECT_EQ(std::string(buf, 3), "abc");
    Uint8 value = 0;
    EXPECT_TRUE(buffer.readU8(value));
    EXPECT_EQ(value, 1);
    char cbuf[3] = {};
    EXPECT_EQ(constant.read(cbuf, 3), std::size_t{3});
    EXPECT_EQ(std::string(cbuf, 3), "pqr");
    EXPECT_EQ(fileStream.write("xyz", 3), std::size_t{3});
    EXPECT_EQ(fileStream.seek(0, SDL_IO_SEEK_SET), 0);
    char fbuf[3] = {};
    EXPECT_EQ(fileStream.read(fbuf, 3), std::size_t{3});
    EXPECT_EQ(std::string(fbuf, 3), "xyz");

    EXPECT_TRUE(recording.close());
    EXPECT_EQ(log->closes, 1);
    EXPECT_EQ(log->destroys, 1);
}

// A borrowed handle reads as empty after SDL_Quit
TEST(IOStreamLifetime, BorrowedReadsAsEmptyAfterQuit)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.write("abcd", 4), std::size_t{4});
    IOStream b = IOStream::borrow(s.get());
    EXPECT_TRUE(static_cast<bool>(b));

    SDL_Quit();

    EXPECT_FALSE(static_cast<bool>(b));
    EXPECT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    char buf[4] = {};
    EXPECT_EQ(s.read(buf, 4), std::size_t{4});
    EXPECT_EQ(std::string(buf, 4), "abcd");
    IOStream again = IOStream::borrow(s.get());
    EXPECT_FALSE(static_cast<bool>(again));
}

// A dynamic stream loses its properties at SDL_Quit
TEST(IOStreamLifetime, DynamicStreamLosesItsPropertiesAtQuit)
{
    IOStream s = IOStream::dynamic();
    ASSERT_TRUE(static_cast<bool>(s));
    EXPECT_EQ(s.write("abcd", 4), std::size_t{4});

    SDL_Quit();

    EXPECT_EQ(s.seek(0, SDL_IO_SEEK_SET), 0);
    char buf[4] = {};
    EXPECT_EQ(s.read(buf, 4), std::size_t{4});
    EXPECT_EQ(std::string(buf, 4), "abcd");
    EXPECT_EQ(s.write("efgh", 4), std::size_t{4});
    std::vector<char> big(2048, 'x');
    EXPECT_EQ(s.write(big.data(), big.size()), std::size_t{0});
    EXPECT_EQ(s.getStatus(), SDL_IO_STATUS_ERROR);
    EXPECT_EQ(s.getProperties().getPointer(SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER), nullptr);
    // Closing the stream leaks its buffer: SDL keeps the pointer only in the properties that SDL_Quit destroyed. This
    // is SDL's design.
}
