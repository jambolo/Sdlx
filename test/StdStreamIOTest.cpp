// Tests the adapter that opens an SDL stream on a standard stream (src/StdStreamIO.h); runs headless.

#include "StdStreamIO.h"

#include <gtest/gtest.h>

#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>

using Sdlx::detail::IOHandle;

TEST(StdStreamIOTest, ReadsAndSeeksTheStandardStream)
{
    std::istringstream in("0123456789");
    IOHandle io = Sdlx::detail::openInput(in);
    ASSERT_TRUE(io) << SDL_GetError();
    EXPECT_EQ(SDL_GetIOSize(io.get()), 10);

    char buffer[4] = {};
    EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 4), 4u);
    EXPECT_EQ(std::string(buffer, 4), "0123");
    EXPECT_EQ(SDL_TellIO(io.get()), 4);
    EXPECT_EQ(SDL_SeekIO(io.get(), -2, SDL_IO_SEEK_END), 8);
    EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 4), 2u);
    EXPECT_EQ(std::string(buffer, 2), "89");
    EXPECT_EQ(SDL_GetIOStatus(io.get()), SDL_IO_STATUS_EOF);

    // A seek after the end clears the end-of-file state of both streams.
    EXPECT_EQ(SDL_SeekIO(io.get(), 1, SDL_IO_SEEK_SET), 1);
    EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 2), 2u);
    EXPECT_EQ(std::string(buffer, 2), "12");
    EXPECT_EQ(in.tellg(), std::streampos(3));
}

TEST(StdStreamIOTest, StartsAtTheCurrentPositionAndLeavesTheStreamOpen)
{
    std::istringstream in("headBODY");
    in.seekg(4);
    {
        IOHandle io = Sdlx::detail::openInput(in);
        ASSERT_TRUE(io) << SDL_GetError();
        EXPECT_EQ(SDL_TellIO(io.get()), 4);
        char buffer[2] = {};
        EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 2), 2u);
        EXPECT_EQ(std::string(buffer, 2), "BO");
    }
    EXPECT_EQ(in.tellg(), std::streampos(6));
    char rest[2] = {};
    in.read(rest, 2);
    EXPECT_EQ(std::string(rest, 2), "DY");
}

TEST(StdStreamIOTest, ItIsReadOnly)
{
    std::istringstream in("abc");
    IOHandle io = Sdlx::detail::openInput(in);
    ASSERT_TRUE(io);
    EXPECT_EQ(SDL_WriteIO(io.get(), "x", 1), 0u);
    EXPECT_EQ(SDL_GetIOStatus(io.get()), SDL_IO_STATUS_READONLY);
}

TEST(StdStreamIOTest, SeekRejectsUnseekableStreamsAndBadOffsets)
{
    class ForwardOnly final : public std::streambuf
    {
      public:
        ForwardOnly() { setg(text_, text_, text_ + 3); }

      private:
        char text_[3] = {'a', 'b', 'c'};
    };
    ForwardOnly buffer;
    std::istream forward(&buffer);
    IOHandle io = Sdlx::detail::openInput(forward);
    ASSERT_TRUE(io);
    EXPECT_EQ(SDL_SeekIO(io.get(), 0, SDL_IO_SEEK_SET), -1);
    EXPECT_FALSE(forward.bad());

    std::istringstream in("abc");
    IOHandle other = Sdlx::detail::openInput(in);
    ASSERT_TRUE(other);
    EXPECT_EQ(SDL_SeekIO(other.get(), -1, SDL_IO_SEEK_SET), -1);
    EXPECT_EQ(SDL_SeekIO(other.get(), 1, SDL_IO_SEEK_SET), 1);
}

TEST(StdStreamIOTest, ReadReportsAFailedStreamAsAnError)
{
    std::istringstream in("abc");
    in.setstate(std::ios::badbit);
    IOHandle io = Sdlx::detail::openInput(in);
    ASSERT_TRUE(io);
    char buffer[2] = {};
    EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 2), 0u);
    EXPECT_EQ(SDL_GetIOStatus(io.get()), SDL_IO_STATUS_ERROR);
    EXPECT_EQ(SDL_SeekIO(io.get(), 0, SDL_IO_SEEK_SET), -1);
}

TEST(StdStreamIOTest, ReadSurvivesAnExceptionFromTheStream)
{
    std::istringstream in("abc");
    in.exceptions(std::ios::eofbit | std::ios::failbit | std::ios::badbit);
    IOHandle io = Sdlx::detail::openInput(in);
    ASSERT_TRUE(io);
    char buffer[8] = {};
    EXPECT_EQ(SDL_ReadIO(io.get(), buffer, 8), 3u);
    EXPECT_EQ(SDL_GetIOStatus(io.get()), SDL_IO_STATUS_ERROR);
    EXPECT_EQ(std::string(buffer, 3), "abc");
}

TEST(StdStreamIOTest, CollectorHoldsWhatIsWrittenAndDrainsIt)
{
    IOHandle io = Sdlx::detail::openCollector();
    ASSERT_TRUE(io) << SDL_GetError();
    EXPECT_EQ(SDL_WriteIO(io.get(), "hello ", 6), 6u);
    EXPECT_EQ(SDL_WriteIO(io.get(), "world", 5), 5u);

    std::ostringstream out;
    out << "[";
    EXPECT_TRUE(Sdlx::detail::drainCollector(io.get(), out)) << SDL_GetError();
    EXPECT_EQ(out.str(), "[hello world");
}

TEST(StdStreamIOTest, DrainingAnEmptyCollectorWritesNothing)
{
    IOHandle io = Sdlx::detail::openCollector();
    ASSERT_TRUE(io);
    std::ostringstream out;
    EXPECT_TRUE(Sdlx::detail::drainCollector(io.get(), out));
    EXPECT_TRUE(out.str().empty());
}

TEST(StdStreamIOTest, DrainingToAFailedStreamFails)
{
    IOHandle io = Sdlx::detail::openCollector();
    ASSERT_TRUE(io);
    EXPECT_EQ(SDL_WriteIO(io.get(), "data", 4), 4u);
    std::ostringstream out;
    out.setstate(std::ios::failbit);
    SDL_ClearError();
    EXPECT_FALSE(Sdlx::detail::drainCollector(io.get(), out));
    EXPECT_STREQ(SDL_GetError(), "Failed to write to the stream");
}
