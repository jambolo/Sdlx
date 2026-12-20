#include <Sdlx/Memory.h>

#include "Callbacks.h"
#include "Take.h"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace {
SDL_malloc_func g_savedMalloc = nullptr;
SDL_calloc_func g_savedCalloc = nullptr;
SDL_realloc_func g_savedRealloc = nullptr;
SDL_free_func g_savedFree = nullptr;
std::mutex g_freedMutex;
std::vector<void *> g_freed;

void SDLCALL recordingFree(void *mem) {
    if (mem != nullptr) {
        std::lock_guard<std::mutex> lock(g_freedMutex);
        g_freed.push_back(mem);
    }
    g_savedFree(mem);
}

std::size_t freedCount(void *mem) {
    std::lock_guard<std::mutex> lock(g_freedMutex);
    std::size_t n = 0;
    for (void *p : g_freed) {
        if (p == mem) {
            ++n;
        }
    }
    return n;
}

void clearFreed() {
    std::lock_guard<std::mutex> lock(g_freedMutex);
    g_freed.clear();
}

bool nothingFreed() {
    std::lock_guard<std::mutex> lock(g_freedMutex);
    return g_freed.empty();
}

class RecordingFixture : public ::testing::Test {
  protected:
    void SetUp() override {
        SDL_GetMemoryFunctions(&g_savedMalloc, &g_savedCalloc, &g_savedRealloc, &g_savedFree);
        {
            std::lock_guard<std::mutex> lock(g_freedMutex);
            g_freed.clear();
        }
        SDL_SetMemoryFunctions(g_savedMalloc, g_savedCalloc, g_savedRealloc, recordingFree);
    }

    void TearDown() override {
        SDL_SetMemoryFunctions(g_savedMalloc, g_savedCalloc, g_savedRealloc, g_savedFree);
        SDL_Quit();
    }
};

int *makeInts(int *count) {
    int *items = static_cast<int *>(SDL_malloc(3 * sizeof(int)));
    items[0] = 10;
    items[1] = 20;
    items[2] = 30;
    *count = 3;
    return items;
}

char *makeText(char const *text) {
    char *copy = static_cast<char *>(SDL_malloc(std::strlen(text) + 1));
    std::strcpy(copy, text);
    return copy;
}

struct Item {
    int a;
    int b;
};

// One block as SDL lays it out: count pointers followed by count structs the pointers point to.
Item **makeItemBlock(int count) {
    auto n = static_cast<std::size_t>(count);
    void *block = SDL_malloc(n * sizeof(Item *) + n * sizeof(Item));
    auto **pointers = static_cast<Item **>(block);
    auto *structs = reinterpret_cast<Item *>(pointers + n);
    for (int i = 0; i < count; ++i) {
        structs[i] = Item{i, i * 10};
        pointers[i] = &structs[i];
    }
    return pointers;
}

template <typename P, typename = void> struct CanTakeArray : std::false_type {};
template <typename P>
struct CanTakeArray<P, std::void_t<decltype(Sdlx::detail::takeArray(std::declval<P>(), std::declval<int const &>()))>>
    : std::true_type {};
static_assert(CanTakeArray<int *>::value && !CanTakeArray<int const *>::value);
static_assert(!std::is_invocable_v<decltype(&Sdlx::detail::takeString), char const *>);
static_assert(sizeof(Sdlx::SdlPtr<int>) == sizeof(int *));
static_assert(!std::is_invocable_v<Sdlx::SdlDeleter, int const *>);
static_assert(std::is_invocable_v<Sdlx::SdlDeleter, int *>);
} // namespace

class MemorySdlPtr : public RecordingFixture {};

class MemoryTake : public RecordingFixture {};

TEST_F(MemorySdlPtr, IntFreesOnResetAndDestroy) {
    int *raw = static_cast<int *>(SDL_malloc(sizeof(int)));
    {
        Sdlx::SdlPtr<int> ptr(raw);
        EXPECT_EQ(freedCount(raw), 0u);
        ptr.reset();
        EXPECT_EQ(freedCount(raw), 1u);
    }
    EXPECT_EQ(freedCount(raw), 1u);

    clearFreed(); // a new allocation may reuse the address
    int *raw2 = static_cast<int *>(SDL_malloc(sizeof(int)));
    { Sdlx::SdlPtr<int> ptr(raw2); }
    EXPECT_EQ(freedCount(raw2), 1u);
}

TEST_F(MemorySdlPtr, ArraysFree) {
    int *ints = static_cast<int *>(SDL_malloc(4 * sizeof(int)));
    char *chars = static_cast<char *>(SDL_malloc(8));
    {
        Sdlx::SdlPtr<int[]> a(ints);
        Sdlx::SdlPtr<char[]> b(chars);
        EXPECT_EQ(freedCount(ints), 0u);
        EXPECT_EQ(freedCount(chars), 0u);
    }
    EXPECT_EQ(freedCount(ints), 1u);
    EXPECT_EQ(freedCount(chars), 1u);
}

TEST_F(MemorySdlPtr, VoidFrees) {
    void *raw = SDL_malloc(16);
    { Sdlx::SdlPtr<void> ptr(raw); }
    EXPECT_EQ(freedCount(raw), 1u);
}

TEST_F(MemorySdlPtr, ReleaseFreesNothing) {
    int *raw = static_cast<int *>(SDL_malloc(sizeof(int)));
    {
        Sdlx::SdlPtr<int> ptr(raw);
        EXPECT_EQ(ptr.release(), raw);
    }
    EXPECT_EQ(freedCount(raw), 0u);
    SDL_free(raw);
    EXPECT_EQ(freedCount(raw), 1u);
}

TEST_F(MemoryTake, StringCopiesAndFrees) {
    char *text = makeText("hello");
    EXPECT_EQ(Sdlx::detail::takeString(text), "hello");
    EXPECT_EQ(freedCount(text), 1u);
}

TEST_F(MemoryTake, StringNullptr) {
    EXPECT_EQ(Sdlx::detail::takeString(nullptr), "");
    EXPECT_TRUE(nothingFreed());
}

TEST_F(MemoryTake, ArrayCopiesAndFrees) {
    int *items = static_cast<int *>(SDL_malloc(2 * sizeof(int)));
    items[0] = 1;
    items[1] = 2;
    auto v = Sdlx::detail::takeArray(items, 2);
    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v[0], 1);
    EXPECT_EQ(v[1], 2);
    EXPECT_EQ(freedCount(items), 1u);
}

TEST_F(MemoryTake, ArrayCountOrder) {
    int count = 0;
    auto v = Sdlx::detail::takeArray(makeInts(&count), count);
    ASSERT_EQ(v.size(), 3u);
    EXPECT_EQ(v[2], 30);
}

TEST_F(MemoryTake, ArraySizeTCount) {
    int *items = static_cast<int *>(SDL_malloc(2 * sizeof(int)));
    items[0] = 5;
    items[1] = 6;
    std::size_t count = 2;
    auto v = Sdlx::detail::takeArray(items, count);
    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v[1], 6);
    EXPECT_EQ(freedCount(items), 1u);
}

TEST_F(MemoryTake, ArrayZeroAndNegativeCount) {
    int *a = static_cast<int *>(SDL_malloc(sizeof(int)));
    EXPECT_TRUE(Sdlx::detail::takeArray(a, 0).empty());
    EXPECT_EQ(freedCount(a), 1u);
    clearFreed(); // a new allocation may reuse the address
    int *b = static_cast<int *>(SDL_malloc(sizeof(int)));
    EXPECT_TRUE(Sdlx::detail::takeArray(b, -4).empty());
    EXPECT_EQ(freedCount(b), 1u);
}

TEST_F(MemoryTake, ArrayNullptr) {
    int *items = nullptr;
    EXPECT_TRUE(Sdlx::detail::takeArray(items, 3).empty());
}

TEST_F(MemoryTake, ArrayConverter) {
    Item **block = makeItemBlock(3);
    int count = 3;
    auto v = Sdlx::detail::takeArray(block, count, [](Item *item) { return *item; });
    ASSERT_EQ(v.size(), 3u);
    EXPECT_EQ(v[0].a, 0);
    EXPECT_EQ(v[2].a, 2);
    EXPECT_EQ(v[2].b, 20);
    EXPECT_EQ(freedCount(block), 1u);
}

TEST_F(MemoryTake, StringsWithCount) {
    // One block: 3 pointers, then the string bytes.
    char *block = static_cast<char *>(SDL_malloc(3 * sizeof(char *) + 8));
    char **items = reinterpret_cast<char **>(block);
    char *bytes = block + 3 * sizeof(char *);
    std::strcpy(bytes, "ab");
    std::strcpy(bytes + 3, "cde");
    items[0] = bytes;
    items[1] = nullptr;
    items[2] = bytes + 3;
    int count = 3;
    auto v = Sdlx::detail::takeStrings(items, count);
    ASSERT_EQ(v.size(), 3u);
    EXPECT_EQ(v[0], "ab");
    EXPECT_EQ(v[1], "");
    EXPECT_EQ(v[2], "cde");
    EXPECT_EQ(freedCount(items), 1u);
}

TEST_F(MemoryTake, StringsNullTerminated) {
    char *block = static_cast<char *>(SDL_malloc(3 * sizeof(char *) + 8));
    char **items = reinterpret_cast<char **>(block);
    char *bytes = block + 3 * sizeof(char *);
    std::strcpy(bytes, "x");
    std::strcpy(bytes + 2, "yz");
    items[0] = bytes;
    items[1] = bytes + 2;
    items[2] = nullptr;
    auto v = Sdlx::detail::takeStrings(items);
    ASSERT_EQ(v.size(), 2u);
    EXPECT_EQ(v[0], "x");
    EXPECT_EQ(v[1], "yz");
    EXPECT_EQ(freedCount(items), 1u);
}

TEST_F(MemoryTake, StringsNullptr) {
    EXPECT_TRUE(Sdlx::detail::takeStrings(nullptr).empty());
    EXPECT_TRUE(nothingFreed());
}

namespace {
using VoidReg = Sdlx::detail::CallbackRegistration<void()>;
using TimerReg = Sdlx::detail::CallbackRegistration<std::uint32_t(SDL_TimerID, std::uint32_t)>;

VoidReg g_staticRegistration;
} // namespace

TEST(MemoryCallbackRegistry, KeysNonNullAndDistinct) {
    auto a = std::make_shared<int>(1);
    auto b = std::make_shared<int>(2);
    void *ka = Sdlx::detail::registerCallback(a);
    void *kb = Sdlx::detail::registerCallback(b);
    EXPECT_NE(ka, nullptr);
    EXPECT_NE(kb, nullptr);
    EXPECT_NE(ka, kb);
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(ka));
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(kb));
}

TEST(MemoryCallbackRegistry, FindReturnsStoredObject) {
    auto a = std::make_shared<int>(1);
    void *key = Sdlx::detail::registerCallback(a);
    EXPECT_EQ(Sdlx::detail::findCallback(key).get(), a.get());
    EXPECT_EQ(Sdlx::detail::findCallback(nullptr), nullptr);
    EXPECT_EQ(Sdlx::detail::findCallback(reinterpret_cast<void *>(std::uintptr_t{0x7fffffff})), nullptr);
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(key));
    EXPECT_EQ(Sdlx::detail::findCallback(key), nullptr);
}

TEST(MemoryCallbackRegistry, UnregisterTrueOnce) {
    void *key = Sdlx::detail::registerCallback(std::make_shared<int>(1));
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(key));
    EXPECT_FALSE(Sdlx::detail::unregisterCallback(key));
    EXPECT_FALSE(Sdlx::detail::unregisterCallback(nullptr));
}

TEST(MemoryCallbackRegistry, KeysAreNotReused) {
    void *first = Sdlx::detail::registerCallback(std::make_shared<int>(1));
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(first));
    void *second = Sdlx::detail::registerCallback(std::make_shared<int>(1));
    EXPECT_NE(second, nullptr);
    EXPECT_NE(first, second);
    EXPECT_TRUE(Sdlx::detail::unregisterCallback(second));
}

TEST(MemoryCallbackRegistry, NullCallableFails) {
    SDL_ClearError();
    EXPECT_EQ(Sdlx::detail::registerCallback(nullptr), nullptr);
    EXPECT_NE(std::string(SDL_GetError()), "");
}

TEST(MemoryCallbackRegistration, DefaultAndEmptyFunctionAreEmpty) {
    VoidReg defaulted;
    EXPECT_EQ(defaulted.userdata(), nullptr);
    EXPECT_FALSE(defaulted);
    SDL_ClearError();
    VoidReg empty{VoidReg::Function{}};
    EXPECT_EQ(empty.userdata(), nullptr);
    EXPECT_FALSE(empty);
    EXPECT_NE(std::string(SDL_GetError()), "");
}

TEST(MemoryCallbackRegistration, TrampolineNullKeyReturnsDefault) {
    EXPECT_EQ(TimerReg::trampoline(nullptr, 1, 2u), 0u);
    EXPECT_FALSE((Sdlx::detail::CallbackRegistration<bool(SDL_Event *)>::trampoline(nullptr, nullptr)));
    VoidReg::trampoline(nullptr);
}

TEST(MemoryCallbackRegistration, TrampolineCallsWithArguments) {
    int calls = 0;
    SDL_TimerID seenId = 0;
    std::uint32_t seenInterval = 0;
    TimerReg record([&](SDL_TimerID id, std::uint32_t interval) {
        ++calls;
        seenId = id;
        seenInterval = interval;
        return interval + 1;
    });
    ASSERT_TRUE(record);
    EXPECT_EQ(TimerReg::trampoline(record.userdata(), 7, 100u), 101u);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(seenId, 7u);
    EXPECT_EQ(seenInterval, 100u);
}

TEST(MemoryCallbackRegistration, UnregisterAndDestroyStopCalls) {
    int calls = 0;
    {
        TimerReg record([&](SDL_TimerID, std::uint32_t) {
            ++calls;
            return 5u;
        });
        void *oldKey = record.userdata();
        EXPECT_EQ(TimerReg::trampoline(oldKey, 1, 1u), 5u);
        EXPECT_EQ(calls, 1);
        record.unregister();
        EXPECT_EQ(record.userdata(), nullptr);
        EXPECT_FALSE(record);
        EXPECT_EQ(TimerReg::trampoline(oldKey, 1, 1u), 0u);
        EXPECT_EQ(calls, 1);
    }
    void *key = nullptr;
    {
        TimerReg second([&](SDL_TimerID, std::uint32_t) {
            ++calls;
            return 6u;
        });
        key = second.userdata();
        EXPECT_EQ(TimerReg::trampoline(key, 1, 1u), 6u);
        EXPECT_EQ(calls, 2);
    }
    EXPECT_EQ(TimerReg::trampoline(key, 1, 1u), 0u);
    EXPECT_EQ(calls, 2);
}

TEST(MemoryCallbackRegistration, MoveTransfersAndLeavesSourceEmpty) {
    int calls = 0;
    VoidReg a([&] { ++calls; });
    void *keyA = a.userdata();
    ASSERT_NE(keyA, nullptr);
    VoidReg b(std::move(a));
    EXPECT_EQ(a.userdata(), nullptr);
    EXPECT_EQ(b.userdata(), keyA);
    VoidReg::trampoline(keyA);
    EXPECT_EQ(calls, 1);

    VoidReg c([&] { calls += 10; });
    void *keyC = c.userdata();
    ASSERT_NE(keyC, nullptr);
    c = std::move(b);
    EXPECT_EQ(b.userdata(), nullptr);
    EXPECT_EQ(c.userdata(), keyA);
    EXPECT_EQ(Sdlx::detail::findCallback(keyC), nullptr);
    VoidReg::trampoline(keyC);
    EXPECT_EQ(calls, 1);
    VoidReg::trampoline(keyA);
    EXPECT_EQ(calls, 2);

    VoidReg &self = c;
    c = std::move(self);
    EXPECT_EQ(c.userdata(), keyA);
}

TEST(MemoryCallbackRegistration, FitsSdlCallbackTypes) {
    SDL_TimerCallback t = Sdlx::detail::CallbackRegistration<std::uint32_t(SDL_TimerID, std::uint32_t)>::trampoline;
    SDL_NSTimerCallback ns = Sdlx::detail::CallbackRegistration<std::uint64_t(SDL_TimerID, std::uint64_t)>::trampoline;
    SDL_EventFilter f = Sdlx::detail::CallbackRegistration<bool(SDL_Event *)>::trampoline;
    SDL_AudioStreamCallback a = Sdlx::detail::CallbackRegistration<void(SDL_AudioStream *, int, int)>::trampoline;
    SDL_MainThreadCallback m = Sdlx::detail::CallbackRegistration<void()>::trampoline;
    EXPECT_NE(t, nullptr);
    EXPECT_NE(ns, nullptr);
    EXPECT_NE(f, nullptr);
    EXPECT_NE(a, nullptr);
    EXPECT_NE(m, nullptr);
    static_assert(noexcept(
        Sdlx::detail::CallbackRegistration<std::uint32_t(SDL_TimerID, std::uint32_t)>::trampoline(nullptr, 0, 0)));
    static_assert(noexcept(
        Sdlx::detail::CallbackRegistration<std::uint64_t(SDL_TimerID, std::uint64_t)>::trampoline(nullptr, 0, 0)));
    static_assert(noexcept(Sdlx::detail::CallbackRegistration<bool(SDL_Event *)>::trampoline(nullptr, nullptr)));
    static_assert(noexcept(
        Sdlx::detail::CallbackRegistration<void(SDL_AudioStream *, int, int)>::trampoline(nullptr, nullptr, 0, 0)));
    static_assert(noexcept(Sdlx::detail::CallbackRegistration<void()>::trampoline(nullptr)));
}

TEST(MemoryCallbackRegistration, InFlightCallKeepsCallableAlive) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    std::atomic<int> calls{0};
    std::promise<void> entered;
    std::promise<void> release;
    std::shared_future<void> releaseFuture = release.get_future().share();
    VoidReg record([token, &calls, &entered, releaseFuture] {
        if (++calls == 1) {
            entered.set_value();
            releaseFuture.wait();
        }
    });
    token.reset();
    void *key = record.userdata();
    ASSERT_NE(key, nullptr);

    std::thread worker([key] { VoidReg::trampoline(key); });
    entered.get_future().wait();
    record.unregister();
    EXPECT_FALSE(weak.expired());
    VoidReg::trampoline(key);
    EXPECT_EQ(calls.load(), 1);
    release.set_value();
    worker.join();
    EXPECT_TRUE(weak.expired());
}

TEST(MemoryCallbackRegistration, SelfUnregistrationByDestroyingRecord) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    std::optional<VoidReg> record;
    std::atomic<int> calls{0};
    record.emplace(VoidReg::Function([token, &record, &calls] {
        ++calls;
        record.reset();
    }));
    token.reset();
    void *key = record->userdata();
    ASSERT_NE(key, nullptr);
    VoidReg::trampoline(key);
    EXPECT_EQ(calls.load(), 1);
    EXPECT_FALSE(record.has_value());
    EXPECT_TRUE(weak.expired());
    VoidReg::trampoline(key);
    EXPECT_EQ(calls.load(), 1);
}

TEST(MemoryCallbackRegistration, StressTrampolineWhileUnregistering) {
    std::atomic<long> calls{0};
    std::atomic<bool> stop{false};
    std::atomic<int> started{0};
    VoidReg record([&calls] { ++calls; });
    void *key = record.userdata();
    ASSERT_NE(key, nullptr);
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) {
        threads.emplace_back([&] {
            ++started;
            while (!stop) {
                VoidReg::trampoline(key);
            }
        });
    }
    while (started < 4) {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    record.unregister();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    stop = true;
    for (auto &thread : threads) {
        thread.join();
    }
    long const after = calls.load();
    VoidReg::trampoline(key);
    EXPECT_EQ(calls.load(), after);
}

TEST(MemoryCallbackRegistration, StaticRegistrationSurvivesExit) {
    g_staticRegistration = VoidReg([] {});
    EXPECT_TRUE(g_staticRegistration);
}

namespace {
using VoidOnce = Sdlx::detail::OneShotCallback<void()>;
using IntOnce = Sdlx::detail::OneShotCallback<int(int)>;
} // namespace

TEST(MemoryOneShotCallback, DefaultAndEmptyFunctionAreEmpty) {
    VoidOnce defaulted;
    EXPECT_EQ(defaulted.userdata(), nullptr);
    EXPECT_FALSE(defaulted);
    SDL_ClearError();
    VoidOnce empty{VoidOnce::Function{}};
    EXPECT_EQ(empty.userdata(), nullptr);
    EXPECT_FALSE(empty);
    EXPECT_NE(std::string(SDL_GetError()), "");
}

TEST(MemoryOneShotCallback, TrampolineNullReturnsDefault) {
    EXPECT_EQ(IntOnce::trampoline(nullptr, 5), 0);
    VoidOnce::trampoline(nullptr);
}

TEST(MemoryOneShotCallback, TrampolineCallsOnceAndDeletesRecord) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    int calls = 0;
    int seen = 0;
    IntOnce record([token, &calls, &seen](int value) {
        ++calls;
        seen = value;
        return value * 2;
    });
    token.reset();
    ASSERT_TRUE(record);
    EXPECT_FALSE(weak.expired());
    void *userdata = record.release();
    ASSERT_NE(userdata, nullptr);
    EXPECT_EQ(IntOnce::trampoline(userdata, 21), 42);
    EXPECT_EQ(calls, 1);
    EXPECT_EQ(seen, 21);
    EXPECT_TRUE(weak.expired());
}

TEST(MemoryOneShotCallback, DestroyingUnreleasedRecordDestroysCallableUncalled) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    int calls = 0;
    {
        VoidOnce record([token, &calls] { ++calls; });
        token.reset();
        EXPECT_FALSE(weak.expired());
    }
    EXPECT_TRUE(weak.expired());
    EXPECT_EQ(calls, 0);
}

TEST(MemoryOneShotCallback, ReleaseEmptiesAndReturnsRecord) {
    VoidOnce record([] {});
    void *before = record.userdata();
    ASSERT_NE(before, nullptr);
    void *released = record.release();
    EXPECT_EQ(released, before);
    EXPECT_EQ(record.userdata(), nullptr);
    EXPECT_FALSE(record);
    EXPECT_EQ(record.release(), nullptr);
    delete static_cast<VoidOnce::Function *>(released);
}

TEST(MemoryOneShotCallback, MoveTransfersRecord) {
    int calls = 0;
    VoidOnce a([&] { ++calls; });
    void *recordA = a.userdata();
    ASSERT_NE(recordA, nullptr);
    VoidOnce b(std::move(a));
    EXPECT_EQ(a.userdata(), nullptr);
    EXPECT_EQ(b.userdata(), recordA);

    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    VoidOnce c([token] {});
    token.reset();
    EXPECT_FALSE(weak.expired());
    c = std::move(b);
    EXPECT_TRUE(weak.expired());
    EXPECT_EQ(b.userdata(), nullptr);
    EXPECT_EQ(c.userdata(), recordA);

    VoidOnce &self = c;
    c = std::move(self);
    EXPECT_EQ(c.userdata(), recordA);

    VoidOnce::trampoline(c.release());
    EXPECT_EQ(calls, 1);
}

TEST(MemoryOneShotCallback, CallRunsOnCallingThread) {
    std::thread::id seen;
    VoidOnce record([&seen] { seen = std::this_thread::get_id(); });
    void *userdata = record.release();
    std::thread worker([userdata] { VoidOnce::trampoline(userdata); });
    std::thread::id const workerId = worker.get_id();
    worker.join();
    EXPECT_EQ(seen, workerId);
    EXPECT_NE(seen, std::this_thread::get_id());
}

TEST(MemoryOneShotCallback, FitsSdlMainThreadCallback) {
    SDL_MainThreadCallback f = Sdlx::detail::OneShotCallback<void()>::trampoline;
    EXPECT_NE(f, nullptr);
    static_assert(noexcept(Sdlx::detail::OneShotCallback<void()>::trampoline(nullptr)));
}

class MemoryCallbackSdl : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(MemoryCallbackSdl, RunOnMainThreadRunsOnceAndReleases) {
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    int calls = 0;
    Sdlx::detail::OneShotCallback<void()> cb([token, &calls] { ++calls; });
    token.reset();
    EXPECT_TRUE(SDL_RunOnMainThread(Sdlx::detail::OneShotCallback<void()>::trampoline, cb.userdata(), false));
    EXPECT_EQ(calls, 1);
    cb.release();
    EXPECT_TRUE(weak.expired());
}

TEST_F(MemoryCallbackSdl, TimerRunsOnSdlThreadAndUnregisters) {
    using Reg = Sdlx::detail::CallbackRegistration<std::uint32_t(SDL_TimerID, std::uint32_t)>;
    auto token = std::make_shared<int>(1);
    std::weak_ptr<int> weak = token;
    std::atomic<int> count{0};
    std::mutex idMutex;
    std::thread::id seen;
    Reg reg([token, &count, &idMutex, &seen](SDL_TimerID, std::uint32_t interval) -> std::uint32_t {
        {
            std::lock_guard<std::mutex> lock(idMutex);
            seen = std::this_thread::get_id();
        }
        ++count;
        return interval;
    });
    token.reset();
    SDL_TimerID id = SDL_AddTimer(1, Reg::trampoline, reg.userdata());
    ASSERT_NE(id, 0u);

    auto const deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (count.load() < 3 && std::chrono::steady_clock::now() < deadline) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_GE(count.load(), 3);
    {
        std::lock_guard<std::mutex> lock(idMutex);
        EXPECT_NE(seen, std::this_thread::get_id());
    }

    SDL_RemoveTimer(id);
    reg.unregister();
    auto const deadline2 = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!weak.expired() && std::chrono::steady_clock::now() < deadline2) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_TRUE(weak.expired());
}

TEST(MemoryCallbackDeathTest, ThrowingRegistrationTerminates) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    Sdlx::detail::CallbackRegistration<void()> reg([] { throw std::runtime_error("x"); });
    EXPECT_DEATH(Sdlx::detail::CallbackRegistration<void()>::trampoline(reg.userdata()), "");
}

TEST(MemoryCallbackDeathTest, ThrowingOneShotTerminates) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    Sdlx::detail::OneShotCallback<void()> cb([] { throw std::runtime_error("x"); });
    EXPECT_DEATH(Sdlx::detail::OneShotCallback<void()>::trampoline(cb.release()), "");
}
