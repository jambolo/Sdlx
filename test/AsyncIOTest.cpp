// Tests for AsyncIO, AsyncIOQueue and loadFileAsync.

#include <Sdlx/AsyncIO.h>

#include <gtest/gtest.h>

#include <SDL3/SDL.h>

#include <any>
#include <atomic>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

class AsyncIOFixture : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        dir_ = std::filesystem::temp_directory_path() /
               ("SdlxAsyncIO_" + std::string(::testing::UnitTest::GetInstance()->current_test_info()->name()) + "_" +
                std::to_string(std::random_device{}()));
        std::filesystem::create_directories(dir_);
    }

    void TearDown() override
    {
        std::error_code ec;
        std::filesystem::remove_all(dir_, ec);
    }

    std::string file(char const *name) const
    {
        auto const path = (dir_ / name).u8string();
        return std::string(path.begin(), path.end());
    }

    void writeFile(char const *name, std::string const &content) const
    {
        std::ofstream out(dir_ / name, std::ios::binary);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    std::string readFile(char const *name) const
    {
        std::ifstream in(dir_ / name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }

    // Loops queue.waitResult(100) until it returns a value or a 10 s steady_clock deadline passes.
    static std::optional<Sdlx::AsyncIOOutcome> waitFor(Sdlx::AsyncIOQueue &queue)
    {
        auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::optional<Sdlx::AsyncIOOutcome> outcome = queue.waitResult(100);
            if (outcome.has_value())
            {
                return outcome;
            }
        }
        return std::nullopt;
    }

    std::filesystem::path dir_;
};

class AsyncIOQueueTest : public AsyncIOFixture
{
};

class AsyncIOTest : public AsyncIOFixture
{
};

class AsyncIOLoadFileTest : public AsyncIOFixture
{
};

TEST_F(AsyncIOQueueTest, CreateAndCopy)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    Sdlx::AsyncIOQueue c = q;
    EXPECT_EQ(c.get(), q.get());
    q.reset();
    EXPECT_FALSE(q);
    EXPECT_TRUE(c);
}

TEST_F(AsyncIOTest, WriteThenReadRoundTrip)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("a.bin");
    Sdlx::AsyncIO io(path.c_str(), "w+", q);
    ASSERT_TRUE(io);

    ASSERT_TRUE(io.write(std::vector<Uint8>{1, 2, 3, 4}, 0, 7));
    std::optional<Sdlx::AsyncIOOutcome> written = waitFor(q);
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(written->type, SDL_ASYNCIO_TASK_WRITE);
    EXPECT_EQ(written->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(written->bytesTransferred, 4u);
    EXPECT_EQ(written->buffer, (std::vector<Uint8>{1, 2, 3, 4}));
    EXPECT_EQ(std::any_cast<int>(written->userValue), 7);

    ASSERT_TRUE(io.read(std::vector<Uint8>(4), 0));
    std::optional<Sdlx::AsyncIOOutcome> readBack = waitFor(q);
    ASSERT_TRUE(readBack.has_value());
    EXPECT_EQ(readBack->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(readBack->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(readBack->buffer, (std::vector<Uint8>{1, 2, 3, 4}));
    EXPECT_EQ(readBack->pointer, readBack->buffer.data());

    ASSERT_TRUE(io.close(false, std::string("c")));
    EXPECT_FALSE(io);
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(closed->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(std::any_cast<std::string>(closed->userValue), "c");
}

TEST_F(AsyncIOTest, EmptyAsyncIO)
{
    Sdlx::AsyncIO io;
    EXPECT_FALSE(io);
    EXPECT_EQ(io.get(), nullptr);
    EXPECT_FALSE(io.getQueue());

    std::string const invalid = "Parameter 'asyncio' is invalid";
    Uint8 buf[1] = {};
    SDL_SetError("before");
    EXPECT_EQ(io.getSize(), -1);
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    SDL_SetError("before");
    EXPECT_FALSE(io.read(buf, 0, 1));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    SDL_SetError("before");
    EXPECT_FALSE(io.write(buf, 0, 1));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    SDL_SetError("before");
    EXPECT_FALSE(io.read(std::vector<Uint8>(1), 0));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    SDL_SetError("before");
    EXPECT_FALSE(io.close(false));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);

    EXPECT_EQ(io.release(), nullptr);
    io.reset();
    EXPECT_FALSE(io);
}

TEST_F(AsyncIOTest, OpenChecks)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("o.bin");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(nullptr, "r", q);
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'file' is invalid");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(path.c_str(), nullptr, q);
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'mode' is invalid");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(path.c_str(), "r", Sdlx::AsyncIOQueue{});
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(nullptr, nullptr, Sdlx::AsyncIOQueue{});
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'file' is invalid");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(path.c_str(), "a", q);
        EXPECT_FALSE(io);
    }
    EXPECT_NE(std::string(SDL_GetError()).find("Unsupported file mode"), std::string::npos);

    SDL_ClearError();
    {
        std::string const missing = file("missing.bin");
        Sdlx::AsyncIO io(missing.c_str(), "r", q);
        EXPECT_FALSE(io);
    }
    EXPECT_NE(std::string(SDL_GetError()), "");
}

TEST_F(AsyncIOTest, AdoptChecks)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("adopt.bin");

    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(nullptr, q);
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "before");

    SDL_AsyncIO *raw = SDL_AsyncIOFromFile(path.c_str(), "w");
    ASSERT_NE(raw, nullptr);
    SDL_SetError("before");
    {
        Sdlx::AsyncIO io(raw, Sdlx::AsyncIOQueue{});
        EXPECT_FALSE(io);
    }
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");

    // The caller kept ownership of the handle.
    EXPECT_TRUE(SDL_CloseAsyncIO(raw, false, q.get(), nullptr));
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
}

TEST_F(AsyncIOTest, AdoptTakesHandle)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("take.bin");
    SDL_AsyncIO *raw = SDL_AsyncIOFromFile(path.c_str(), "w");
    ASSERT_NE(raw, nullptr);

    Sdlx::AsyncIO io(raw, q);
    EXPECT_EQ(io.get(), raw);
    EXPECT_EQ(io.getQueue().get(), q.get());
    EXPECT_TRUE(io.close(false));
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
}

TEST_F(AsyncIOTest, GetSize)
{
    writeFile("s.bin", std::string(10, 'x'));
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("s.bin");
    Sdlx::AsyncIO io(path.c_str(), "r", q);
    ASSERT_TRUE(io);
    EXPECT_EQ(io.getSize(), 10);
}

TEST_F(AsyncIOTest, RawWriteAndRead)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("raw.bin");
    Sdlx::AsyncIO io(path.c_str(), "w+", q);
    ASSERT_TRUE(io);

    Uint8 out[3] = {9, 8, 7};
    ASSERT_TRUE(io.write(out, 0, 3, 1));
    std::optional<Sdlx::AsyncIOOutcome> written = waitFor(q);
    ASSERT_TRUE(written.has_value());
    EXPECT_EQ(written->type, SDL_ASYNCIO_TASK_WRITE);
    EXPECT_EQ(written->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(written->bytesTransferred, 3u);
    EXPECT_EQ(written->pointer, static_cast<void *>(out));
    EXPECT_TRUE(written->buffer.empty());
    EXPECT_EQ(std::any_cast<int>(written->userValue), 1);

    Uint8 in[3] = {};
    ASSERT_TRUE(io.read(in, 0, 3));
    std::optional<Sdlx::AsyncIOOutcome> readBack = waitFor(q);
    ASSERT_TRUE(readBack.has_value());
    EXPECT_EQ(readBack->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(readBack->pointer, static_cast<void *>(in));
    EXPECT_EQ(in[0], 9);
    EXPECT_EQ(in[1], 8);
    EXPECT_EQ(in[2], 7);

    ASSERT_TRUE(io.close(false));
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(readFile("raw.bin"), "\x09\x08\x07");
}

TEST_F(AsyncIOTest, NullBufferChecks)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("n.bin");
    Sdlx::AsyncIO io(path.c_str(), "w+", q);
    ASSERT_TRUE(io);

    std::string const invalid = "Parameter 'ptr' is invalid";
    SDL_SetError("before");
    EXPECT_FALSE(io.read(nullptr, 0, 0));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    SDL_SetError("before");
    EXPECT_FALSE(io.write(nullptr, 0, 0));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);

    std::vector<Uint8> v;
    v.reserve(8);
    SDL_SetError("before");
    EXPECT_FALSE(io.read(std::move(v), 0));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    EXPECT_TRUE(v.empty());
    SDL_SetError("before");
    EXPECT_FALSE(io.write(std::move(v), 0));
    EXPECT_EQ(std::string(SDL_GetError()), invalid);
    EXPECT_TRUE(v.empty());
}

TEST_F(AsyncIOTest, RefusedVectorTaskGivesItBack)
{
    writeFile("r.bin", "abcd");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("r.bin");
    Sdlx::AsyncIO io(path.c_str(), "r", q);
    ASSERT_TRUE(io);

    ASSERT_TRUE(io.read(std::vector<Uint8>(4), 0));
    ASSERT_TRUE(SDL_CloseAsyncIO(io.get(), false, q.get(), nullptr));

    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    std::vector<Uint8> v{1, 2, 3};
    SDL_SetError("before");
    EXPECT_FALSE(io.write(std::move(v), 0, std::any(p)));
    EXPECT_EQ(std::string(SDL_GetError()), "SDL_AsyncIO is closing, can't start new tasks");
    EXPECT_EQ(v, (std::vector<Uint8>{1, 2, 3}));
    p.reset();
    EXPECT_TRUE(w.expired());

    std::optional<Sdlx::AsyncIOOutcome> readOutcome = waitFor(q);
    ASSERT_TRUE(readOutcome.has_value());
    EXPECT_EQ(readOutcome->type, SDL_ASYNCIO_TASK_READ);
    std::optional<Sdlx::AsyncIOOutcome> closeOutcome = waitFor(q);
    ASSERT_TRUE(closeOutcome.has_value());
    EXPECT_EQ(closeOutcome->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_FALSE(closeOutcome->userValue.has_value());

    // SDL freed the handle with the close; do not close it again.
    EXPECT_NE(io.release(), nullptr);
}

TEST_F(AsyncIOTest, CloseWithPendingReadIsDeferred)
{
    writeFile("c.bin", "abcd");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("c.bin");
    Sdlx::AsyncIO io(path.c_str(), "r", q);
    ASSERT_TRUE(io);

    ASSERT_TRUE(io.read(std::vector<Uint8>(4), 0, 1));
    ASSERT_TRUE(io.close(false, 2));
    EXPECT_FALSE(io);
    EXPECT_FALSE(io.getQueue());

    std::optional<Sdlx::AsyncIOOutcome> first = waitFor(q);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(std::any_cast<int>(first->userValue), 1);
    std::optional<Sdlx::AsyncIOOutcome> second = waitFor(q);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(second->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(std::any_cast<int>(second->userValue), 2);

    SDL_SetError("before");
    EXPECT_FALSE(io.close(false));
    EXPECT_NE(std::string(SDL_GetError()).find("asyncio"), std::string::npos);
}

TEST_F(AsyncIOTest, DestructorClosesAndKeepsError)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("d.bin");
    {
        Sdlx::AsyncIO io(path.c_str(), "w", q);
        ASSERT_TRUE(io);
        SDL_SetError("before");
    }
    EXPECT_EQ(std::string(SDL_GetError()), "before");
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_EQ(closed->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_FALSE(closed->userValue.has_value());
}

TEST_F(AsyncIOTest, ResetCloses)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("reset.bin");
    Sdlx::AsyncIO io(path.c_str(), "w", q);
    ASSERT_TRUE(io);
    io.reset();
    EXPECT_FALSE(io);
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_FALSE(closed->userValue.has_value());
}

TEST_F(AsyncIOTest, MoveConstructAndAssign)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const pathA = file("a.bin");
    std::string const pathC = file("c.bin");
    Sdlx::AsyncIO a(pathA.c_str(), "w", q);
    ASSERT_TRUE(a);
    SDL_AsyncIO *const handleA = a.get();

    Sdlx::AsyncIO b(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_EQ(b.get(), handleA);

    Sdlx::AsyncIO c(pathC.c_str(), "w", q);
    ASSERT_TRUE(c);
    c = std::move(b);
    EXPECT_FALSE(b);
    EXPECT_EQ(c.get(), handleA);

    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
    EXPECT_FALSE(q.waitResult(200).has_value());

    Sdlx::AsyncIO &alias = c;
    c = std::move(alias);
    EXPECT_EQ(c.get(), handleA);
    EXPECT_FALSE(q.waitResult(200).has_value());

    a.swap(c);
    EXPECT_EQ(a.get(), handleA);
    EXPECT_FALSE(c);
}

TEST_F(AsyncIOTest, ReleaseHandsBackHandle)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("rel.bin");
    Sdlx::AsyncIO io(path.c_str(), "w", q);
    ASSERT_TRUE(io);
    SDL_AsyncIO *raw = io.release();
    EXPECT_NE(raw, nullptr);
    EXPECT_FALSE(io);
    EXPECT_FALSE(q.waitResult(200).has_value());
    EXPECT_TRUE(SDL_CloseAsyncIO(raw, false, q.get(), nullptr));
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());
    EXPECT_EQ(closed->type, SDL_ASYNCIO_TASK_CLOSE);
}

TEST_F(AsyncIOTest, ShortReadAtEnd)
{
    writeFile("short.bin", "abc");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("short.bin");
    Sdlx::AsyncIO io(path.c_str(), "r", q);
    ASSERT_TRUE(io);
    ASSERT_TRUE(io.read(std::vector<Uint8>(8), 0));
    std::optional<Sdlx::AsyncIOOutcome> outcome = waitFor(q);
    ASSERT_TRUE(outcome.has_value());
    EXPECT_EQ(outcome->bytesTransferred, 3u);
    ASSERT_EQ(outcome->buffer.size(), 8u);
    EXPECT_EQ(outcome->buffer[0], 'a');
    EXPECT_EQ(outcome->buffer[1], 'b');
    EXPECT_EQ(outcome->buffer[2], 'c');
}

TEST_F(AsyncIOTest, UserValueLivesUntilOutcomeDies)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("uv.bin");
    Sdlx::AsyncIO io(path.c_str(), "w", q);
    ASSERT_TRUE(io);

    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    ASSERT_TRUE(io.write(std::vector<Uint8>{1, 2}, 0, std::any(p)));
    p.reset();
    std::optional<Sdlx::AsyncIOOutcome> outcome = waitFor(q);
    ASSERT_TRUE(outcome.has_value());
    EXPECT_FALSE(w.expired());
    outcome.reset();
    EXPECT_TRUE(w.expired());
}

TEST_F(AsyncIOTest, WriteAtOffset)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("off.bin");
    Sdlx::AsyncIO io(path.c_str(), "w+", q);
    ASSERT_TRUE(io);

    ASSERT_TRUE(io.write(std::vector<Uint8>{1, 2}, 0));
    std::optional<Sdlx::AsyncIOOutcome> first = waitFor(q);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->result, SDL_ASYNCIO_COMPLETE);
    ASSERT_TRUE(io.write(std::vector<Uint8>{3}, 5));
    std::optional<Sdlx::AsyncIOOutcome> second = waitFor(q);
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(second->offset, 5u);
    ASSERT_TRUE(io.close(false));
    std::optional<Sdlx::AsyncIOOutcome> closed = waitFor(q);
    ASSERT_TRUE(closed.has_value());

    std::string const content = readFile("off.bin");
    ASSERT_EQ(content.size(), 6u);
    EXPECT_EQ(content[0], 1);
    EXPECT_EQ(content[1], 2);
    EXPECT_EQ(content[5], 3);
}

TEST_F(AsyncIOLoadFileTest, LoadsFileAndSwallowsHiddenClose)
{
    writeFile("l.txt", "hello");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::string const path = file("l.txt");
    ASSERT_TRUE(Sdlx::loadFileAsync(path.c_str(), q, 5));
    std::optional<Sdlx::AsyncIOOutcome> loaded = waitFor(q);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(loaded->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(loaded->bytesRequested, 5u);
    EXPECT_EQ(loaded->bytesTransferred, 5u);
    ASSERT_TRUE(loaded->data);
    EXPECT_EQ(std::memcmp(loaded->data.get(), "hello", 5), 0);
    EXPECT_EQ(loaded->data[5], 0);
    EXPECT_EQ(loaded->pointer, loaded->data.get());
    EXPECT_EQ(std::any_cast<int>(loaded->userValue), 5);
    EXPECT_FALSE(q.waitResult(300).has_value());
}

TEST_F(AsyncIOQueueTest, EmptyQueue)
{
    Sdlx::AsyncIOQueue q;
    EXPECT_FALSE(q);
    EXPECT_EQ(q.get(), nullptr);
    SDL_SetError("before");
    EXPECT_FALSE(q.getResult().has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");
    SDL_SetError("before");
    EXPECT_FALSE(q.waitResult(0).has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");
    q.signal();
    EXPECT_EQ(q.release(), nullptr);
    q.reset();
    EXPECT_FALSE(q);
}

TEST_F(AsyncIOQueueTest, AdoptNullIsEmpty)
{
    Sdlx::AsyncIOQueue q(nullptr);
    EXPECT_FALSE(q);
}

TEST_F(AsyncIOQueueTest, AdoptRawQueue)
{
    SDL_AsyncIOQueue *raw = SDL_CreateAsyncIOQueue();
    ASSERT_NE(raw, nullptr);
    Sdlx::AsyncIOQueue q(raw);
    EXPECT_EQ(q.get(), raw);
    EXPECT_TRUE(static_cast<bool>(q));
}

TEST_F(AsyncIOQueueTest, CopyAndMoveShare)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    Sdlx::AsyncIOQueue c = q;
    Sdlx::AsyncIOQueue m = std::move(c);
    EXPECT_EQ(m.get(), q.get());
    SDL_AsyncIOQueue *raw = q.get();
    q.reset();
    EXPECT_TRUE(m);
    Sdlx::AsyncIOQueue e;
    m.swap(e);
    EXPECT_EQ(e.get(), raw);
    EXPECT_FALSE(m);
}

TEST_F(AsyncIOQueueTest, NoResultKeepsError)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    SDL_SetError("before");
    EXPECT_FALSE(q.getResult().has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "before");
    SDL_SetError("before");
    EXPECT_FALSE(q.waitResult(20).has_value());
    EXPECT_EQ(std::string(SDL_GetError()), "before");
}

TEST_F(AsyncIOQueueTest, SignalWakesWaiter)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    std::atomic<bool> done{false};
    bool hasValue = true;
    auto const start = std::chrono::steady_clock::now();
    std::thread t([&]() {
        std::optional<Sdlx::AsyncIOOutcome> outcome = q.waitResult(9000);
        hasValue = outcome.has_value();
        done = true;
    });
    auto const deadline = start + std::chrono::seconds(8);
    while (!done && std::chrono::steady_clock::now() < deadline)
    {
        q.signal();
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    bool const finished = done;
    t.join(); // the wait itself is bounded by 9 s
    auto const elapsed = std::chrono::steady_clock::now() - start;
    EXPECT_TRUE(finished);
    EXPECT_FALSE(hasValue);
    EXPECT_LT(elapsed, std::chrono::seconds(8));
}

TEST_F(AsyncIOQueueTest, ReleaseDisownsEveryCopy)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    Sdlx::AsyncIOQueue c = q;
    SDL_AsyncIOQueue *raw = q.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(q);
    EXPECT_EQ(c.get(), raw);
    c.reset();
    SDL_DestroyAsyncIOQueue(raw);
}

TEST_F(AsyncIOLoadFileTest, NullFileFails)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    SDL_SetError("before");
    EXPECT_FALSE(Sdlx::loadFileAsync(nullptr, q));
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'file' is invalid");
    SDL_SetError("before");
    EXPECT_FALSE(Sdlx::loadFileAsync(nullptr, Sdlx::AsyncIOQueue{}));
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'file' is invalid");
}

TEST_F(AsyncIOLoadFileTest, EmptyQueueFails)
{
    SDL_SetError("before");
    EXPECT_FALSE(Sdlx::loadFileAsync(file("x").c_str(), Sdlx::AsyncIOQueue{}));
    EXPECT_EQ(std::string(SDL_GetError()), "Parameter 'queue' is invalid");
}

TEST_F(AsyncIOLoadFileTest, MissingFileFailsAndDestroysUserValue)
{
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    SDL_SetError("before");
    EXPECT_FALSE(Sdlx::loadFileAsync(file("missing.txt").c_str(), q, std::any(p)));
    EXPECT_NE(std::string(SDL_GetError()), "");
    p.reset();
    EXPECT_TRUE(w.expired());
    EXPECT_FALSE(q.getResult().has_value());
}

TEST_F(AsyncIOLoadFileTest, LoadsEmptyFile)
{
    writeFile("e.txt", "");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    ASSERT_TRUE(Sdlx::loadFileAsync(file("e.txt").c_str(), q));
    std::optional<Sdlx::AsyncIOOutcome> loaded = waitFor(q);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_EQ(loaded->type, SDL_ASYNCIO_TASK_READ);
    EXPECT_EQ(loaded->result, SDL_ASYNCIO_COMPLETE);
    EXPECT_EQ(loaded->bytesTransferred, 0u);
    ASSERT_TRUE(loaded->data);
    EXPECT_EQ(loaded->data[0], 0);
}

TEST_F(AsyncIOLoadFileTest, UserValueMovesIntoOutcome)
{
    writeFile("u.txt", "u");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    auto p = std::make_shared<int>(1);
    std::weak_ptr<int> w = p;
    ASSERT_TRUE(Sdlx::loadFileAsync(file("u.txt").c_str(), q, std::any(p)));
    p.reset();
    EXPECT_FALSE(w.expired());
    {
        std::optional<Sdlx::AsyncIOOutcome> loaded = waitFor(q);
        ASSERT_TRUE(loaded.has_value());
        EXPECT_FALSE(w.expired());
    }
    EXPECT_TRUE(w.expired());
}

TEST_F(AsyncIOLoadFileTest, TwoLoadsOnOneQueue)
{
    writeFile("a.txt", "aa");
    writeFile("b.txt", "bbb");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    ASSERT_TRUE(Sdlx::loadFileAsync(file("a.txt").c_str(), q, std::string("a")));
    ASSERT_TRUE(Sdlx::loadFileAsync(file("b.txt").c_str(), q, std::string("b")));
    for (int i = 0; i < 2; ++i)
    {
        std::optional<Sdlx::AsyncIOOutcome> loaded = waitFor(q);
        ASSERT_TRUE(loaded.has_value());
        ASSERT_TRUE(loaded->data);
        std::string const key = std::any_cast<std::string>(loaded->userValue);
        std::string const expected = key == "a" ? "aa" : "bbb";
        ASSERT_EQ(loaded->bytesTransferred, expected.size());
        EXPECT_EQ(std::memcmp(loaded->data.get(), expected.data(), expected.size()), 0);
    }
    EXPECT_FALSE(q.waitResult(300).has_value());
}

TEST_F(AsyncIOLoadFileTest, GetResultSwallowsHiddenClose)
{
    writeFile("c.txt", "c");
    Sdlx::AsyncIOQueue q = Sdlx::AsyncIOQueue::create();
    ASSERT_TRUE(q);
    ASSERT_TRUE(Sdlx::loadFileAsync(file("c.txt").c_str(), q));
    std::optional<Sdlx::AsyncIOOutcome> loaded;
    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!loaded.has_value() && std::chrono::steady_clock::now() < deadline)
    {
        loaded = q.getResult();
        if (!loaded.has_value())
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    ASSERT_TRUE(loaded.has_value());
    ASSERT_TRUE(loaded->data);
    EXPECT_EQ(loaded->bytesTransferred, 1u);
    EXPECT_EQ(loaded->data[0], static_cast<Uint8>('c'));
    auto const end = std::chrono::steady_clock::now() + std::chrono::milliseconds(300);
    while (std::chrono::steady_clock::now() < end)
    {
        EXPECT_FALSE(q.getResult().has_value());
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
