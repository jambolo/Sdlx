// Lifetime tests for AsyncIO and AsyncIOQueue across SDL sessions, and the SDL behavior they rely on.

#include <gtest/gtest.h>

#include <Sdlx/AsyncIO.h>

#include <SDL3/SDL.h>

#include <any>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace
{

class AsyncIOLifetimeBase : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        std::random_device rd;
        dir_ = std::filesystem::temp_directory_path() /
               ("SdlxAsyncIO_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "_" +
                std::to_string(rd()));
        std::filesystem::create_directories(dir_);
    }

    void TearDown() override
    {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    std::string file(char const *name) const
    {
        auto const u = (dir_ / name).u8string();
        return std::string(u.begin(), u.end());
    }

    void writeFile(char const *name, std::string const &content) const
    {
        std::ofstream out(dir_ / name, std::ios::binary);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    std::filesystem::path dir_;
};

class AsyncIOLifetimeSdlBehavior : public AsyncIOLifetimeBase
{
};

bool waitOutcome(SDL_AsyncIOQueue *queue, SDL_AsyncIOOutcome &outcome)
{
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline)
    {
        if (SDL_WaitAsyncIOResult(queue, &outcome, 100))
        {
            return true;
        }
    }
    return false;
}

void *ud(std::uintptr_t n)
{
    return reinterpret_cast<void *>(n);
}

char g_marker;

TEST_F(AsyncIOLifetimeSdlBehavior, CloseDeferredUntilResultTaken)
{
    writeFile("a.bin", "abcd");
    SDL_AsyncIOQueue *q = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q, nullptr);
    SDL_AsyncIO *a = SDL_AsyncIOFromFile(file("a.bin").c_str(), "r");
    ASSERT_NE(a, nullptr);

    Uint8 buf[4] = {0, 0, 0, 0};
    ASSERT_TRUE(SDL_ReadAsyncIO(a, buf, 0, 4, q, ud(1)));
    ASSERT_TRUE(SDL_CloseAsyncIO(a, false, q, ud(2)));

    SDL_ClearError();
    EXPECT_FALSE(SDL_ReadAsyncIO(a, buf, 0, 4, q, ud(3)));
    EXPECT_EQ(std::string(SDL_GetError()), "SDL_AsyncIO is closing, can't start new tasks");

    SDL_ClearError();
    EXPECT_FALSE(SDL_CloseAsyncIO(a, false, q, ud(4)));
    EXPECT_EQ(std::string(SDL_GetError()), "Already closing");

    SDL_AsyncIOOutcome o{};
    ASSERT_TRUE(waitOutcome(q, o));
    EXPECT_EQ(o.type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(o.userdata, ud(1));
    EXPECT_EQ(o.result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(o.bytes_transferred, 4u);
    EXPECT_EQ(std::memcmp(buf, "abcd", 4), 0);

    SDL_AsyncIOOutcome c{};
    ASSERT_TRUE(waitOutcome(q, c));
    EXPECT_EQ(c.type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(c.userdata, ud(2));
    EXPECT_EQ(c.result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(c.asyncio, a);

    SDL_DestroyAsyncIOQueue(q);
}

TEST_F(AsyncIOLifetimeSdlBehavior, GetResultLeavesOutcomeUntouched)
{
    SDL_AsyncIOQueue *q = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q, nullptr);
    auto *const sentinel = reinterpret_cast<SDL_AsyncIO *>(&g_marker);
    SDL_AsyncIOOutcome o{};
    o.asyncio = sentinel;

    SDL_SetError("before");
    EXPECT_FALSE(SDL_GetAsyncIOResult(q, &o));
    EXPECT_EQ(o.asyncio, sentinel);
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    EXPECT_FALSE(SDL_WaitAsyncIOResult(q, &o, 10));
    EXPECT_EQ(o.asyncio, sentinel);
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    EXPECT_FALSE(SDL_GetAsyncIOResult(nullptr, &o));
    EXPECT_EQ(o.asyncio, sentinel);
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    EXPECT_FALSE(SDL_WaitAsyncIOResult(nullptr, &o, 0));
    EXPECT_EQ(o.asyncio, sentinel);
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    SDL_DestroyAsyncIOQueue(q);
}

TEST_F(AsyncIOLifetimeSdlBehavior, LoadFileHiddenCloseReturnsFalse)
{
    writeFile("l.txt", "abc");
    SDL_AsyncIOQueue *q = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q, nullptr);
    ASSERT_TRUE(SDL_LoadFileAsync(file("l.txt").c_str(), q, ud(7)));

    SDL_AsyncIOOutcome o{};
    ASSERT_TRUE(waitOutcome(q, o));
    EXPECT_EQ(o.type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(o.asyncio, nullptr);
    EXPECT_EQ(o.userdata, ud(7));
    EXPECT_EQ(o.result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(o.bytes_requested, 3u);
    EXPECT_EQ(o.bytes_transferred, 3u);
    ASSERT_NE(o.buffer, nullptr);
    EXPECT_EQ(std::memcmp(o.buffer, "abc", 3), 0);
    EXPECT_EQ(static_cast<Uint8 *>(o.buffer)[3], 0);
    SDL_free(o.buffer);

    static char s_marker;
    auto *const sentinel = reinterpret_cast<SDL_AsyncIO *>(&s_marker);
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    bool broke = false;
    SDL_AsyncIOOutcome h{};
    while (std::chrono::steady_clock::now() < deadline)
    {
        h = SDL_AsyncIOOutcome{};
        h.asyncio = sentinel;
        bool const r = SDL_WaitAsyncIOResult(q, &h, 100);
        if (r)
        {
            FAIL() << "unexpected further real result";
        }
        if (h.asyncio == nullptr)
        {
            broke = true;
            break;
        }
    }
    ASSERT_TRUE(broke);
    EXPECT_EQ(h.type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(h.userdata, ud(7));

    SDL_DestroyAsyncIOQueue(q);
}

TEST_F(AsyncIOLifetimeSdlBehavior, DestroyQueueWaitsForPendingRead)
{
    constexpr std::size_t size = 256 * 1024;
    std::vector<Uint8> expected(size);
    for (std::size_t i = 0; i < size; ++i)
    {
        expected[i] = static_cast<Uint8>((i * 7) % 251);
    }
    writeFile("big.bin", std::string(expected.begin(), expected.end()));

    SDL_AsyncIOQueue *q = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q, nullptr);
    SDL_AsyncIO *a = SDL_AsyncIOFromFile(file("big.bin").c_str(), "r");
    ASSERT_NE(a, nullptr);

    std::vector<Uint8> buf(size, 0);
    ASSERT_TRUE(SDL_ReadAsyncIO(a, buf.data(), 0, size, q, nullptr));
    SDL_DestroyAsyncIOQueue(q);
    EXPECT_EQ(buf, expected);

    SDL_AsyncIOQueue *q2 = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q2, nullptr);
    ASSERT_TRUE(SDL_CloseAsyncIO(a, false, q2, nullptr));
    SDL_AsyncIOOutcome o{};
    ASSERT_TRUE(waitOutcome(q2, o));
    EXPECT_EQ(o.type, SDL_ASYNCIO_TASK_CLOSE);
    SDL_DestroyAsyncIOQueue(q2);
}

TEST_F(AsyncIOLifetimeSdlBehavior, NewSessionRunsTasks)
{
    writeFile("s.txt", "xyz");

    SDL_AsyncIOQueue *q = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q, nullptr);
    ASSERT_TRUE(SDL_LoadFileAsync(file("s.txt").c_str(), q, nullptr));
    SDL_AsyncIOOutcome o{};
    ASSERT_TRUE(waitOutcome(q, o));
    EXPECT_EQ(o.type, SDL_ASYNCIO_TASK_READ);
    SDL_free(o.buffer);
    SDL_DestroyAsyncIOQueue(q);

    SDL_Quit();

    SDL_AsyncIOQueue *q2 = SDL_CreateAsyncIOQueue();
    ASSERT_NE(q2, nullptr);
    ASSERT_TRUE(SDL_LoadFileAsync(file("s.txt").c_str(), q2, nullptr));
    SDL_AsyncIOOutcome o2{};
    ASSERT_TRUE(waitOutcome(q2, o2));
    EXPECT_EQ(o2.type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(o2.result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(o2.bytes_transferred, 3u);
    ASSERT_NE(o2.buffer, nullptr);
    EXPECT_EQ(std::memcmp(o2.buffer, "xyz", 3), 0);
    SDL_free(o2.buffer);
    SDL_DestroyAsyncIOQueue(q2);

    SDL_Quit();
}

class AsyncIOLifetime : public AsyncIOLifetimeBase
{
};

std::optional<Sdlx::AsyncIOOutcome> waitFor(Sdlx::AsyncIOQueue &queue)
{
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (std::chrono::steady_clock::now() < deadline)
    {
        auto result = queue.waitResult(100);
        if (result.has_value())
        {
            return result;
        }
    }
    return std::nullopt;
}

TEST_F(AsyncIOLifetime, QuitEmptiesQueuesAndHandles)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    Sdlx::AsyncIOQueue c = q;
    Sdlx::AsyncIO io(file("a.bin").c_str(), "w", q);
    ASSERT_TRUE(io);

    SDL_Quit();

    EXPECT_FALSE(q);
    EXPECT_FALSE(c);
    EXPECT_EQ(q.get(), nullptr);
    EXPECT_FALSE(io);
    EXPECT_EQ(io.get(), nullptr);
    EXPECT_FALSE(io.getQueue());

    SDL_ClearError();
    EXPECT_FALSE(q.getResult().has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");
    SDL_ClearError();
    EXPECT_FALSE(q.waitResult(0).has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");
    SDL_ClearError();
    EXPECT_EQ(io.getSize(), -1);
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'asyncio' is invalid");

    SDL_SetError("before");
    io.reset();
    q.reset();
    c.reset();
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    SDL_Quit();
}

TEST_F(AsyncIOLifetime, QuitLeaksUntakenUserValue)
{
    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    {
        Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
        ASSERT_TRUE(q);
        Sdlx::AsyncIO io(file("l.bin").c_str(), "w", q);
        ASSERT_TRUE(io);
        EXPECT_TRUE(io.write(std::vector<Uint8>{1, 2, 3}, 0, std::any(p)));
        p.reset();
        SDL_Quit();
    }
    EXPECT_FALSE(w.expired());
    SDL_Quit();
}

TEST_F(AsyncIOLifetime, NewSessionWorksAfterQuit)
{
    SDL_Quit();
    writeFile("n.txt", "new");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    ASSERT_TRUE(Sdlx::loadFileAsync(file("n.txt").c_str(), q));
    auto result = waitFor(q);
    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(result->result, SDL_ASYNCIO_COMPLETE);
    ASSERT_NE(result->data.get(), nullptr);
    EXPECT_EQ(std::memcmp(result->data.get(), "new", 3), 0);
    SDL_Quit();
}

TEST_F(AsyncIOLifetime, DroppingLastCopyDestroysUntakenResults)
{
    writeFile("d.txt", "data");
    auto p1 = std::make_shared<int>(1);
    auto p2 = std::make_shared<int>(2);
    auto p3 = std::make_shared<int>(3);
    std::weak_ptr<int> w1 = p1;
    std::weak_ptr<int> w2 = p2;
    std::weak_ptr<int> w3 = p3;
    {
        Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
        ASSERT_TRUE(q);
        Sdlx::AsyncIO io(file("w.bin").c_str(), "w", q);
        ASSERT_TRUE(io);
        ASSERT_TRUE(io.write(std::vector<Uint8>{1, 2}, 0, std::any(p1)));
        ASSERT_TRUE(io.close(false, std::any(p2)));
        ASSERT_TRUE(Sdlx::loadFileAsync(file("d.txt").c_str(), q, std::any(p3)));
        p1.reset();
        p2.reset();
        p3.reset();
        EXPECT_FALSE(w1.expired());
        EXPECT_FALSE(w2.expired());
        EXPECT_FALSE(w3.expired());
        q.reset();
    }
    EXPECT_TRUE(w1.expired());
    EXPECT_TRUE(w2.expired());
    EXPECT_TRUE(w3.expired());
}

TEST_F(AsyncIOLifetime, AsyncIOKeepsQueueAlive)
{
    {
        Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
        ASSERT_TRUE(q);
        Sdlx::AsyncIO io(file("k.bin").c_str(), "w", q);
        ASSERT_TRUE(io);
        q.reset();
        {
            Sdlx::AsyncIOQueue copy = io.getQueue();
            EXPECT_TRUE(copy);
        }
        EXPECT_TRUE(io.write(std::vector<Uint8>{5}, 0));
    }
    std::error_code ec;
    EXPECT_TRUE(std::filesystem::remove(dir_ / "k.bin", ec));
    EXPECT_FALSE(ec);
}

TEST_F(AsyncIOLifetime, ReleaseLeaksRecords)
{
    writeFile("r.txt", "r");
    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    ASSERT_TRUE(Sdlx::loadFileAsync(file("r.txt").c_str(), q, std::any(p)));
    p.reset();
    SDL_AsyncIOQueue *raw = q.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(q);
    SDL_DestroyAsyncIOQueue(raw);
    EXPECT_FALSE(w.expired());
}

} // namespace
