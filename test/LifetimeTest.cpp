// Tests for the SDL behavior the lifetime kernel relies on: properties cleanups, SDL_Quit ordering, and subsystem
// reference counts. These are pure SDL tests (no Sdlx code); they are a tripwire, so re-run them after moving the SDL
// pin. Every test leaves SDL fully quit, so the executable also passes when run as a single process.

#include <SDL3/SDL.h>

#include <Sdlx/Lifetime.h>

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace
{
// What a cleanup observed: how often it ran, on which thread, and (if order is set) its name appended to *order.
struct CleanupRecord
{
    std::string name;
    std::vector<std::string> *order = nullptr;
    int count = 0;
    std::thread::id thread;
};

// Cleanup callback; userdata is a CleanupRecord *.
void SDLCALL recordCleanup(void *userdata, void *)
{
    auto *record = static_cast<CleanupRecord *>(userdata);
    ++record->count;
    record->thread = std::this_thread::get_id();
    if (record->order != nullptr)
    {
        record->order->push_back(record->name);
    }
}

// Installs pointer property `name` (value = record, cleanup = recordCleanup, userdata = record) on props; returns SDL's
// result.
bool observe(SDL_PropertiesID props, CleanupRecord *record, char const *name = "test.observed")
{
    return SDL_SetPointerPropertyWithCleanup(props, name, record, recordCleanup, record);
}
} // namespace

class LifetimeSdlBehaviorProperties : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }

    CleanupRecord a;
    CleanupRecord b;
};

class LifetimeSdlBehaviorQuit : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }

    std::vector<std::string> order;
    CleanupRecord globalRecord;
    CleanupRecord appRecord;

    void observeBoth()
    {
        globalRecord.name = "global";
        globalRecord.order = &order;
        appRecord.name = "app";
        appRecord.order = &order;
        ASSERT_TRUE(observe(SDL_GetGlobalProperties(), &globalRecord));
        SDL_PropertiesID app = SDL_CreateProperties();
        ASSERT_NE(app, 0u);
        ASSERT_TRUE(observe(app, &appRecord));
    }
};

class LifetimeSdlBehaviorSubsystem : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }
};

TEST_F(LifetimeSdlBehaviorProperties, CleanupRunsOnceOnDestroy)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(observe(props, &a));
    EXPECT_EQ(a.count, 0);
    SDL_DestroyProperties(props);
    EXPECT_EQ(a.count, 1);
}

TEST_F(LifetimeSdlBehaviorProperties, ReplaceRunsOldCleanup)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(observe(props, &a));
    ASSERT_TRUE(observe(props, &b));
    EXPECT_EQ(a.count, 1);
    EXPECT_EQ(b.count, 0);
    EXPECT_TRUE(SDL_ClearProperty(props, "test.observed"));
    EXPECT_EQ(a.count, 1);
    EXPECT_EQ(b.count, 1);
    SDL_DestroyProperties(props);
    EXPECT_EQ(b.count, 1);
}

TEST_F(LifetimeSdlBehaviorProperties, FailedSetOnZeroPropsRunsCleanupImmediately)
{
    EXPECT_FALSE(observe(0, &a));
    EXPECT_EQ(a.count, 1);
}

TEST_F(LifetimeSdlBehaviorProperties, FailedSetOnDestroyedPropsRunsCleanupImmediately)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_DestroyProperties(props);
    EXPECT_FALSE(observe(props, &a));
    EXPECT_EQ(a.count, 1);
}

TEST_F(LifetimeSdlBehaviorProperties, CleanupRunsOnDestroyingThread)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    ASSERT_TRUE(observe(props, &a));
    std::thread::id other;
    std::thread worker([&]() {
        other = std::this_thread::get_id();
        SDL_DestroyProperties(props);
    });
    worker.join();
    EXPECT_EQ(a.count, 1);
    EXPECT_EQ(a.thread, other);
    EXPECT_NE(a.thread, std::this_thread::get_id());
}

TEST_F(LifetimeSdlBehaviorProperties, LockIsRecursiveOnLockingThread)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    int value = 0;
    EXPECT_TRUE(SDL_LockProperties(props));
    EXPECT_TRUE(SDL_LockProperties(props));
    EXPECT_TRUE(SDL_SetPointerProperty(props, "test.pointer", &value));
    EXPECT_EQ(SDL_GetPointerProperty(props, "test.pointer", nullptr), &value);
    SDL_UnlockProperties(props);
    SDL_UnlockProperties(props);
    EXPECT_EQ(SDL_GetPointerProperty(props, "test.pointer", nullptr), &value);
    SDL_DestroyProperties(props);
}

TEST_F(LifetimeSdlBehaviorProperties, LockBlocksOtherThreads)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    int value = 0;
    std::atomic<bool> done{false};
    EXPECT_TRUE(SDL_LockProperties(props));
    std::thread worker([&]() {
        SDL_SetPointerProperty(props, "test.pointer", &value);
        done = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_FALSE(done.load());
    SDL_UnlockProperties(props);
    worker.join();
    EXPECT_TRUE(done.load());
    EXPECT_EQ(SDL_GetPointerProperty(props, "test.pointer", nullptr), &value);
    SDL_DestroyProperties(props);
}

TEST_F(LifetimeSdlBehaviorProperties, DestroyedIdIsRejectedAndIdsNeverReset)
{
    SDL_PropertiesID first = SDL_CreateProperties();
    ASSERT_NE(first, 0u);
    SDL_DestroyProperties(first);
    EXPECT_FALSE(SDL_LockProperties(first));
    SDL_PropertiesID second = SDL_CreateProperties();
    ASSERT_NE(second, 0u);
    EXPECT_GT(second, first);
    SDL_Quit();
    SDL_PropertiesID third = SDL_CreateProperties();
    ASSERT_NE(third, 0u);
    EXPECT_GT(third, first);
    EXPECT_GT(third, second);
    SDL_DestroyProperties(third);
}

TEST_F(LifetimeSdlBehaviorProperties, GlobalPropertiesAreReplacedByQuit)
{
    SDL_PropertiesID global = SDL_GetGlobalProperties();
    ASSERT_NE(global, 0u);
    EXPECT_EQ(SDL_GetGlobalProperties(), global);
    int value = 0;
    ASSERT_TRUE(SDL_SetPointerProperty(global, "test.pointer", &value));
    EXPECT_EQ(SDL_GetPointerProperty(global, "test.pointer", nullptr), &value);
    SDL_Quit();
    SDL_PropertiesID after = SDL_GetGlobalProperties();
    ASSERT_NE(after, 0u);
    EXPECT_NE(after, global);
    EXPECT_EQ(SDL_GetPointerProperty(after, "test.pointer", nullptr), nullptr);
}

TEST_F(LifetimeSdlBehaviorQuit, DestroysGlobalThenAppPropertiesWithoutInit)
{
    observeBoth();
    SDL_Quit();
    EXPECT_EQ(order, (std::vector<std::string>{"global", "app"}));
    EXPECT_EQ(globalRecord.count, 1);
    EXPECT_EQ(appRecord.count, 1);
}

TEST_F(LifetimeSdlBehaviorQuit, DestroysGlobalThenAppPropertiesWithEventsInit)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    observeBoth();
    SDL_Quit();
    EXPECT_EQ(order, (std::vector<std::string>{"global", "app"}));
    EXPECT_EQ(globalRecord.count, 1);
    EXPECT_EQ(appRecord.count, 1);
}

TEST_F(LifetimeSdlBehaviorQuit, QuitSubSystemDoesNotDestroyProperties)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    observeBoth();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(globalRecord.count, 0);
    EXPECT_EQ(appRecord.count, 0);
    SDL_Quit();
    EXPECT_EQ(globalRecord.count, 1);
    EXPECT_EQ(appRecord.count, 1);
}

TEST_F(LifetimeSdlBehaviorQuit, QuitZeroesAllSubsystemCounts)
{
    for (int i = 0; i < 3; ++i)
    {
        ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    }
    SDL_Quit();
    EXPECT_EQ(SDL_WasInit(0), 0u);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LifetimeSdlBehaviorSubsystem, TwoInitsNeedTwoQuits)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSdlBehaviorSubsystem, QuitAtZeroChangesNothing)
{
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSdlBehaviorSubsystem, VideoAlsoCountsEvents)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LifetimeSdlBehaviorSubsystem, FailedVideoInitLeavesNothingInitialized)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    EXPECT_FALSE(SDL_InitSubSystem(SDL_INIT_VIDEO));
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

namespace
{
// Records what SDL_GetWindowFromID returns while the window's properties are being destroyed.
struct WindowLookupRecord
{
    SDL_WindowID id = 0;
    SDL_Window *found = nullptr;
    int count = 0;
};

void SDLCALL lookupWindowCleanup(void *userdata, void *)
{
    auto *record = static_cast<WindowLookupRecord *>(userdata);
    ++record->count;
    record->found = SDL_GetWindowFromID(record->id);
}
} // namespace

class LifetimeSdlBehaviorRender : public ::testing::Test
{
  protected:
    void TearDown() override
    {
        SDL_Quit();
    }

    std::vector<std::string> order;
    CleanupRecord textureRecord;
    CleanupRecord rendererRecord;
};

class LifetimeSdlBehaviorWindow : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << SDL_GetError();
        }
    }

    void TearDown() override
    {
        SDL_Quit();
    }

    std::vector<std::string> order;
    CleanupRecord textureRecord;
    CleanupRecord rendererRecord;
    CleanupRecord windowRecord;
    CleanupRecord childRecord;
    CleanupRecord globalRecord;
    WindowLookupRecord lookup;
};

TEST_F(LifetimeSdlBehaviorRender, TextureCleanupOnlyOnLastReference)
{
    SDL_Surface *surface = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4, 4);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetTextureProperties(texture), &textureRecord));
    ++texture->refcount;
    SDL_DestroyTexture(texture);
    EXPECT_EQ(textureRecord.count, 0);
    SDL_DestroyTexture(texture);
    EXPECT_EQ(textureRecord.count, 1);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
}

TEST_F(LifetimeSdlBehaviorRender, RendererDestroysTextureWithExtraReference)
{
    textureRecord.name = "texture";
    textureRecord.order = &order;
    rendererRecord.name = "renderer";
    rendererRecord.order = &order;
    SDL_Surface *surface = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4, 4);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetTextureProperties(texture), &textureRecord));
    ASSERT_TRUE(observe(SDL_GetRendererProperties(renderer), &rendererRecord));
    ++texture->refcount;
    ++texture->refcount;
    SDL_DestroyRenderer(renderer);
    EXPECT_EQ(textureRecord.count, 1);
    EXPECT_EQ(rendererRecord.count, 1);
    EXPECT_EQ(order, (std::vector<std::string>{"texture", "renderer"}));
    SDL_DestroySurface(surface);
}

TEST_F(LifetimeSdlBehaviorWindow, WindowCleanupSeesTheWindow)
{
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    lookup.id = SDL_GetWindowID(window);
    ASSERT_NE(lookup.id, 0u);
    ASSERT_TRUE(SDL_SetPointerPropertyWithCleanup(SDL_GetWindowProperties(window), "test.lookup", &lookup,
                                                  lookupWindowCleanup, &lookup));
    SDL_DestroyWindow(window);
    EXPECT_EQ(lookup.count, 1);
    EXPECT_EQ(lookup.found, window);
}

TEST_F(LifetimeSdlBehaviorWindow, DestroyingWindowHalfDestroysItsRenderer)
{
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateRenderer(window, "software");
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4, 4);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetTextureProperties(texture), &textureRecord));
    ASSERT_TRUE(observe(SDL_GetRendererProperties(renderer), &rendererRecord));
    ASSERT_TRUE(observe(SDL_GetWindowProperties(window), &windowRecord));
    SDL_DestroyWindow(window);
    EXPECT_EQ(textureRecord.count, 1);
    EXPECT_EQ(rendererRecord.count, 1);
    EXPECT_EQ(windowRecord.count, 1);
    EXPECT_EQ(SDL_GetRendererName(renderer), nullptr);
    SDL_DestroyRenderer(renderer);
}

TEST_F(LifetimeSdlBehaviorWindow, VideoQuitDestroysRenderersThenWindows)
{
    rendererRecord.name = "renderer";
    rendererRecord.order = &order;
    windowRecord.name = "window";
    windowRecord.order = &order;
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateRenderer(window, "software");
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetRendererProperties(renderer), &rendererRecord));
    ASSERT_TRUE(observe(SDL_GetWindowProperties(window), &windowRecord));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_TRUE(order.empty());
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_EQ(order, (std::vector<std::string>{"renderer", "window"}));
}

TEST_F(LifetimeSdlBehaviorWindow, QuitRunsWindowCleanupBeforeGlobalPropertiesCleanup)
{
    windowRecord.name = "window";
    windowRecord.order = &order;
    globalRecord.name = "global";
    globalRecord.order = &order;
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetWindowProperties(window), &windowRecord));
    ASSERT_TRUE(observe(SDL_GetGlobalProperties(), &globalRecord));
    SDL_Quit();
    EXPECT_EQ(order, (std::vector<std::string>{"window", "global"}));
}

// Answer: the dummy driver accepts SDL_PROP_WINDOW_CREATE_PARENT_POINTER at creation (the child is linked and destroyed
// with its parent) but SDL_SetWindowParent fails.
TEST_F(LifetimeSdlBehaviorWindow, DummyDriverParentAtCreation)
{
    childRecord.name = "child";
    childRecord.order = &order;
    windowRecord.name = "parent";
    windowRecord.order = &order;
    SDL_Window *parent = SDL_CreateWindow("parent", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(parent, nullptr) << SDL_GetError();
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_SetPointerProperty(props, SDL_PROP_WINDOW_CREATE_PARENT_POINTER, parent);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 32);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 32);
    SDL_Window *child = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);
    ASSERT_NE(child, nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_GetWindowParent(child), parent);
    SDL_WindowID childId = SDL_GetWindowID(child);
    ASSERT_NE(childId, 0u);
    ASSERT_TRUE(observe(SDL_GetWindowProperties(child), &childRecord));
    ASSERT_TRUE(observe(SDL_GetWindowProperties(parent), &windowRecord));
    SDL_Window *other = SDL_CreateWindow("other", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(other, nullptr) << SDL_GetError();
    EXPECT_FALSE(SDL_SetWindowParent(other, parent));
    SDL_DestroyWindow(parent);
    EXPECT_EQ(order, (std::vector<std::string>{"child", "parent"}));
    EXPECT_EQ(SDL_GetWindowFromID(childId), nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// The lifetime kernel: session number, deferred releases and object state blocks.

namespace
{
namespace kernel = Sdlx::detail;

// A value whose destructor counts itself in *counter.
struct Tracker
{
    explicit Tracker(int *counter) : counter(counter) {}
    ~Tracker() { ++*counter; }
    int *counter;
};

// Starts threads that wait for a start flag, then run `work(index)`.
template <class Work> void runConcurrently(int count, Work work)
{
    std::atomic<bool> start{false};
    std::vector<std::thread> threads;
    for (int i = 0; i < count; ++i)
    {
        threads.emplace_back([&start, &work, i] {
            while (!start.load())
            {
                std::this_thread::yield();
            }
            work(i);
        });
    }
    start.store(true);
    for (auto &thread : threads)
    {
        thread.join();
    }
}
} // namespace

class LifetimeSession : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }

    std::vector<std::uint64_t> slots;
};

TEST_F(LifetimeSession, IsNonzeroAndStable)
{
    std::uint64_t first = kernel::currentSession();
    ASSERT_NE(first, 0u);
    EXPECT_EQ(kernel::currentSession(), first);
    EXPECT_NE(SDL_GetPointerProperty(SDL_GetGlobalProperties(), kernel::SESSION_PROPERTY, nullptr), nullptr);
    EXPECT_FALSE(kernel::isCurrentSession(0));
    EXPECT_TRUE(kernel::isCurrentSession(first));
}

TEST_F(LifetimeSession, ChangesAfterQuit)
{
    std::uint64_t first = kernel::currentSession();
    ASSERT_NE(first, 0u);
    SDL_Quit();
    EXPECT_FALSE(kernel::isCurrentSession(first));
    std::uint64_t second = kernel::currentSession();
    EXPECT_NE(second, 0u);
    EXPECT_NE(second, first);
    EXPECT_TRUE(kernel::isCurrentSession(second));
}

TEST_F(LifetimeSession, SurvivesSubsystemCycleAndPropertiesDestroy)
{
    std::uint64_t first = kernel::currentSession();
    ASSERT_NE(first, 0u);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS)) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_TRUE(kernel::isCurrentSession(first));
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_DestroyProperties(props);
    EXPECT_TRUE(kernel::isCurrentSession(first));
    EXPECT_EQ(kernel::currentSession(), first);
}

TEST_F(LifetimeSession, WorksWithoutInit)
{
    std::uint64_t session = kernel::currentSession();
    EXPECT_NE(session, 0u);
    EXPECT_TRUE(kernel::isCurrentSession(session));
}

TEST_F(LifetimeSession, WorksWithInit)
{
    ASSERT_TRUE(SDL_Init(SDL_INIT_EVENTS)) << SDL_GetError();
    std::uint64_t session = kernel::currentSession();
    EXPECT_NE(session, 0u);
    EXPECT_TRUE(kernel::isCurrentSession(session));
}

TEST_F(LifetimeSession, QuitCyclesGiveDistinctNumbers)
{
    std::set<std::uint64_t> seen;
    for (int i = 0; i < 3; ++i)
    {
        seen.insert(kernel::currentSession());
        SDL_Quit();
    }
    seen.insert(kernel::currentSession());
    EXPECT_EQ(seen.size(), 4u);
    EXPECT_EQ(seen.count(0u), 0u);
}

TEST_F(LifetimeSession, ConcurrentFirstCallsAgree)
{
    SDL_Quit();
    slots.assign(8, 0);
    runConcurrently(8, [this](int i) { slots[static_cast<std::size_t>(i)] = kernel::currentSession(); });
    EXPECT_NE(slots[0], 0u);
    for (std::uint64_t slot : slots)
    {
        EXPECT_EQ(slot, slots[0]);
    }
    EXPECT_TRUE(kernel::isCurrentSession(slots[0]));
}

class LifetimeObjectState : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }

    int destroyed = 0;
    int count = 0;
    std::vector<int> order;
    std::vector<std::shared_ptr<kernel::ObjectState>> blocks;
};

TEST_F(LifetimeObjectState, WasDestroyedDistinguishesTheQuitSweep)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    EXPECT_FALSE(block->wasDestroyed());
    SDL_DestroyProperties(props);
    EXPECT_TRUE(block->wasDestroyed());
    EXPECT_FALSE(block->alive());

    SDL_PropertiesID other = SDL_CreateProperties();
    ASSERT_NE(other, 0u);
    auto otherBlock = kernel::getObjectState(other);
    ASSERT_NE(otherBlock, nullptr);
    SDL_Quit();
    EXPECT_FALSE(otherBlock->alive());
    EXPECT_FALSE(otherBlock->wasDestroyed());
}

TEST_F(LifetimeObjectState, FailsForInvalidProperties)
{
    SDL_ClearError();
    EXPECT_EQ(kernel::getObjectState(0), nullptr);
    EXPECT_NE(std::string(SDL_GetError()), "");
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_DestroyProperties(props);
    SDL_ClearError();
    EXPECT_EQ(kernel::getObjectState(props), nullptr);
    EXPECT_NE(std::string(SDL_GetError()), "");
}

TEST_F(LifetimeObjectState, PropertyKeepsTheBlock)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    static int key;
    auto first = kernel::getObjectState(props);
    auto second = kernel::getObjectState(props);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first, second);
    first->attach(&key, std::make_shared<int>(7));
    kernel::ObjectState *address = first.get();
    first.reset();
    second.reset();
    auto third = kernel::getObjectState(props);
    ASSERT_NE(third, nullptr);
    EXPECT_EQ(third.get(), address);
    auto value = std::static_pointer_cast<int>(third->attached(&key));
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(*value, 7);
}

TEST_F(LifetimeObjectState, ConcurrentCallsAgree)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    blocks.assign(8, nullptr);
    runConcurrently(8, [this, props](int i) { blocks[static_cast<std::size_t>(i)] = kernel::getObjectState(props); });
    ASSERT_NE(blocks[0], nullptr);
    for (auto const &block : blocks)
    {
        EXPECT_EQ(block, blocks[0]);
    }
}

TEST_F(LifetimeObjectState, DiesWithItsProperties)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    EXPECT_EQ(block->session(), kernel::currentSession());
    SDL_DestroyProperties(props);
    EXPECT_FALSE(block->alive());
}

TEST_F(LifetimeObjectState, RendererDestructionKillsTextureBlock)
{
    SDL_Surface *surface = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4, 4);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    auto rendererBlock = kernel::getObjectState(SDL_GetRendererProperties(renderer));
    auto textureBlock = kernel::getObjectState(SDL_GetTextureProperties(texture));
    ASSERT_NE(rendererBlock, nullptr);
    ASSERT_NE(textureBlock, nullptr);
    EXPECT_TRUE(rendererBlock->alive());
    EXPECT_TRUE(textureBlock->alive());
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    EXPECT_FALSE(rendererBlock->alive());
    EXPECT_FALSE(textureBlock->alive());
}

TEST_F(LifetimeObjectState, QuitKillsPlainPropertiesBlock)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    EXPECT_TRUE(block->alive());
    SDL_Quit();
    EXPECT_FALSE(block->alive());
    block->runPreDestroySteps();
    EXPECT_EQ(count, 0);
}

TEST_F(LifetimeObjectState, AttachAttachedDetach)
{
    static int keyA;
    static int keyB;
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    auto one = std::make_shared<int>(1);
    auto two = std::make_shared<int>(2);
    auto other = std::make_shared<int>(3);
    EXPECT_EQ(block->attach(&keyA, one), nullptr);
    EXPECT_EQ(block->attach(&keyB, other), nullptr);
    EXPECT_EQ(block->attach(&keyA, two), one);
    EXPECT_EQ(block->attached(&keyA), two);
    EXPECT_EQ(block->attached(&keyB), other);
    EXPECT_EQ(block->detach(&keyA), two);
    EXPECT_EQ(block->attached(&keyA), nullptr);
    EXPECT_EQ(block->detach(&keyA), nullptr);
    EXPECT_EQ(block->attached(&keyB), other);
}

TEST_F(LifetimeObjectState, DeferredReleaseWaitsForRun)
{
    static int key;
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    {
        auto block = kernel::getObjectState(props);
        ASSERT_NE(block, nullptr);
        block->attach(&key, std::make_shared<Tracker>(&destroyed));
    }
    SDL_DestroyProperties(props);
    EXPECT_EQ(destroyed, 0);
    SDL_Quit();
    EXPECT_EQ(destroyed, 0);
    kernel::runDeferredReleases();
    EXPECT_EQ(destroyed, 1);
}

TEST_F(LifetimeObjectState, PreDestroyStepsRunNewestFirst)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    std::uint64_t first = block->addPreDestroyStep([this] { order.push_back(1); });
    std::uint64_t second = block->addPreDestroyStep([this] { order.push_back(2); });
    std::uint64_t third = block->addPreDestroyStep([this] { order.push_back(3); });
    EXPECT_NE(first, 0u);
    EXPECT_NE(second, 0u);
    EXPECT_NE(third, 0u);
    EXPECT_NE(first, second);
    EXPECT_NE(second, third);
    EXPECT_NE(first, third);
    EXPECT_TRUE(block->removePreDestroyStep(second));
    EXPECT_FALSE(block->removePreDestroyStep(second));
    block->runPreDestroySteps();
    EXPECT_EQ(order, (std::vector<int>{3, 1}));
    block->runPreDestroySteps();
    EXPECT_EQ(order, (std::vector<int>{3, 1}));
    EXPECT_EQ(block->addPreDestroyStep({}), 0u);
}

TEST_F(LifetimeObjectState, PreDestroyStepsOfDeadBlockDoNotRun)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    SDL_DestroyProperties(props);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    block->runPreDestroySteps();
    EXPECT_EQ(count, 0);
}

class LifetimeObjectStateVideo : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << SDL_GetError();
        }
    }
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeObjectStateVideo, WindowBlockDiesOnDestroyWindow)
{
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    auto block = kernel::getObjectState(SDL_GetWindowProperties(window));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    SDL_DestroyWindow(window);
    EXPECT_FALSE(block->alive());
}

TEST_F(LifetimeObjectStateVideo, VideoQuitKillsWindowBlock)
{
    SDL_Window *window = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    auto block = kernel::getObjectState(SDL_GetWindowProperties(window));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_FALSE(block->alive());
}

namespace
{
using kernel::SubsystemHold;

// A static hold: made stale by the fixture's SDL_Quit, then destroyed at process exit without crashing.
SubsystemHold g_exitHold;
} // namespace

class LifetimeSubsystemHold : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeSubsystemHold, EmptyHolds)
{
    SubsystemHold none;
    EXPECT_FALSE(none);
    EXPECT_EQ(none.flags(), 0u);
    SDL_ClearError();
    SubsystemHold zero(0);
    EXPECT_FALSE(zero);
    EXPECT_EQ(zero.flags(), 0u);
    EXPECT_EQ(SDL_WasInit(0), 0u);
    EXPECT_STREQ(SDL_GetError(), "");
}

TEST_F(LifetimeSubsystemHold, NonSubsystemFlagIsRejected)
{
    SDL_ClearError();
    SubsystemHold hold(0x1);
    EXPECT_FALSE(hold);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LifetimeSubsystemHold, EventsHold)
{
    SubsystemHold hold(SDL_INIT_EVENTS);
    EXPECT_TRUE(hold);
    EXPECT_EQ(hold.flags(), SDL_INIT_EVENTS);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSubsystemHold, OneInitPerFlag)
{
    SubsystemHold a(SDL_INIT_EVENTS);
    SubsystemHold b(SDL_INIT_EVENTS);
    SubsystemHold c(a);
    SubsystemHold d;
    d = b;
    EXPECT_TRUE(a && b && c && d);
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSubsystemHold, LastHoldQuits)
{
    SubsystemHold a(SDL_INIT_EVENTS);
    SubsystemHold b(SDL_INIT_EVENTS);
    {
        SubsystemHold copy(a);
        a.reset();
        EXPECT_FALSE(a);
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    b.reset();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSubsystemHold, MoveAndSwap)
{
    SubsystemHold a(SDL_INIT_EVENTS);
    SubsystemHold moved(std::move(a));
    EXPECT_FALSE(a);
    EXPECT_TRUE(moved);
    SubsystemHold other(SDL_INIT_EVENTS | SDL_INIT_SENSOR);
    moved.swap(other);
    EXPECT_EQ(moved.flags(), SDL_INIT_EVENTS | SDL_INIT_SENSOR);
    EXPECT_EQ(other.flags(), SDL_INIT_EVENTS);
}

TEST_F(LifetimeSubsystemHold, StaleHoldQuitsNothing)
{
    SubsystemHold hold(SDL_INIT_EVENTS);
    SDL_Quit();
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_EVENTS));
    EXPECT_FALSE(hold);
    EXPECT_EQ(hold.flags(), 0u);
    hold.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
}

TEST_F(LifetimeSubsystemHold, NewSessionMakesNewShare)
{
    SubsystemHold a(SDL_INIT_EVENTS);
    SDL_Quit();
    SubsystemHold b(SDL_INIT_EVENTS);
    EXPECT_TRUE(b);
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    a.reset();
    EXPECT_NE(SDL_WasInit(SDL_INIT_EVENTS), 0u);
    b.reset();
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

class LifetimeSubsystemHoldVideo : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeSubsystemHoldVideo, DummyVideo)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SubsystemHold hold(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    if (!hold)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_EQ(hold.flags(), SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    hold.reset();
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LifetimeSubsystemHoldVideo, FailedInitLeavesNothing)
{
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "nonexistent");
    SubsystemHold hold(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
    EXPECT_FALSE(hold);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

class LifetimeSubsystemHoldExit : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

// g_exitHold is stale after TearDown and is destroyed at process exit; that must not crash.
TEST_F(LifetimeSubsystemHoldExit, StaticHoldSurvivesExit)
{
    g_exitHold = SubsystemHold(SDL_INIT_EVENTS);
    EXPECT_TRUE(g_exitHold);
}

namespace
{
// A thing the Shared tests own.
struct Thing
{
    int id;
};

// How many things destroyThing destroyed.
int g_thingsDestroyed = 0;

// Destroys a Thing and counts it.
void SDLCALL destroyThing(Thing *thing)
{
    ++g_thingsDestroyed;
    delete thing;
}
} // namespace

class LifetimeShare : public ::testing::Test
{
  protected:
    void SetUp() override { g_thingsDestroyed = 0; }
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeShare, EmptyHandles)
{
    Sdlx::detail::Shared<Thing> a;
    Sdlx::detail::Shared<Thing> b(nullptr, destroyThing);
    for (auto *share : {&a, &b})
    {
        EXPECT_EQ(share->get(), nullptr);
        EXPECT_FALSE(*share);
        EXPECT_EQ(share->useCount(), 0L);
    }
    EXPECT_EQ(g_thingsDestroyed, 0);
}

TEST_F(LifetimeShare, OneOwner)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> share(thing, destroyThing);
    EXPECT_EQ(share.get(), thing);
    EXPECT_EQ(share.useCount(), 1L);
    share.reset();
    EXPECT_EQ(g_thingsDestroyed, 1);
    EXPECT_EQ(share.get(), nullptr);
    EXPECT_EQ(share.useCount(), 0L);
}

TEST_F(LifetimeShare, Copies)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> a(thing, destroyThing);
    Sdlx::detail::Shared<Thing> b(a);
    Sdlx::detail::Shared<Thing> c;
    c = a;
    EXPECT_EQ(a.useCount(), 3L);
    EXPECT_EQ(b.useCount(), 3L);
    EXPECT_EQ(c.useCount(), 3L);
    a.reset();
    b.reset();
    EXPECT_EQ(g_thingsDestroyed, 0);
    EXPECT_EQ(c.get(), thing);
    c.reset();
    EXPECT_EQ(g_thingsDestroyed, 1);
}

TEST_F(LifetimeShare, Moves)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> a(thing, destroyThing);
    Sdlx::detail::Shared<Thing> b(std::move(a));
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), thing);
    EXPECT_EQ(b.useCount(), 1L);
    Sdlx::detail::Shared<Thing> c;
    c = std::move(b);
    EXPECT_EQ(b.get(), nullptr);
    EXPECT_EQ(c.get(), thing);
    EXPECT_EQ(g_thingsDestroyed, 0);

    Thing *other = new Thing{2};
    Sdlx::detail::Shared<Thing> d(other, destroyThing);
    d = std::move(c);
    EXPECT_EQ(g_thingsDestroyed, 1);
    EXPECT_EQ(d.get(), thing);
    EXPECT_EQ(c.get(), nullptr);
}

TEST_F(LifetimeShare, SelfAssignment)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> a(thing, destroyThing);
    Sdlx::detail::Shared<Thing> &alias = a;
    a = alias;
    EXPECT_EQ(a.get(), thing);
    EXPECT_EQ(a.useCount(), 1L);
    EXPECT_EQ(g_thingsDestroyed, 0);
}

TEST_F(LifetimeShare, Swap)
{
    Thing *x = new Thing{1};
    Thing *y = new Thing{2};
    Sdlx::detail::Shared<Thing> a(x, destroyThing);
    Sdlx::detail::Shared<Thing> b(y, destroyThing);
    a.swap(b);
    EXPECT_EQ(a.get(), y);
    EXPECT_EQ(b.get(), x);
    EXPECT_EQ(g_thingsDestroyed, 0);
}

TEST_F(LifetimeShare, Release)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> a(thing, destroyThing);
    Sdlx::detail::Shared<Thing> b(a);
    EXPECT_EQ(a.release(), thing);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), thing);
    b.reset();
    EXPECT_EQ(g_thingsDestroyed, 0);
    delete thing;
}

TEST_F(LifetimeShare, AfterQuit)
{
    Thing *thing = new Thing{1};
    Sdlx::detail::Shared<Thing> a(thing, destroyThing);
    Sdlx::detail::Shared<Thing> b(a);
    SDL_Quit();
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_FALSE(a);
    EXPECT_EQ(b.release(), nullptr);
    a.reset();
    EXPECT_EQ(g_thingsDestroyed, 0);
    delete thing;
}

TEST_F(LifetimeShare, AdoptWithoutInit)
{
    SDL_Quit();
    Sdlx::detail::Shared<Thing> share(new Thing{7}, destroyThing);
    ASSERT_NE(share.get(), nullptr);
    EXPECT_EQ(share.get()->id, 7);
    share.reset();
    EXPECT_EQ(g_thingsDestroyed, 1);
}

// The pending pre-destroy registry: runPendingPreDestroySteps.
class LifetimePendingPreDestroy : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }

    std::vector<int> order; //!< The steps that ran, in order.
    int count = 0;          //!< A general counter.
};

TEST_F(LifetimePendingPreDestroy, RunsLiveBlocksNewestRegisteredFirst)
{
    auto a = kernel::getObjectState(SDL_CreateProperties());
    auto b = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    EXPECT_NE(a->addPreDestroyStep([this] { order.push_back(1); }), 0u);
    EXPECT_NE(a->addPreDestroyStep([this] { order.push_back(2); }), 0u);
    EXPECT_NE(b->addPreDestroyStep([this] { order.push_back(3); }), 0u);
    EXPECT_NE(b->addPreDestroyStep([this] { order.push_back(4); }), 0u);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(order, (std::vector<int>{4, 3, 2, 1}));
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(order.size(), 4u);
}

TEST_F(LifetimePendingPreDestroy, RemovedStepDoesNotRun)
{
    auto block = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(block, nullptr);
    std::uint64_t first = block->addPreDestroyStep([this] { order.push_back(1); });
    EXPECT_NE(block->addPreDestroyStep([this] { order.push_back(2); }), 0u);
    EXPECT_TRUE(block->removePreDestroyStep(first));
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(order, (std::vector<int>{2}));
}

TEST_F(LifetimePendingPreDestroy, DestroyedPropertiesDiscardSteps)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    SDL_DestroyProperties(props);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 0);
}

TEST_F(LifetimePendingPreDestroy, StaleSessionDiscardsSteps)
{
    auto block = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    SDL_Quit();
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 0);
}

TEST_F(LifetimePendingPreDestroy, TakenStepsDoNotRunAgain)
{
    auto block = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    block->runPreDestroySteps();
    EXPECT_EQ(count, 1);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 1);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 2);
}

TEST_F(LifetimePendingPreDestroy, RegistryHoldsNoStrongReference)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    auto block = kernel::getObjectState(props);
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    std::weak_ptr<kernel::ObjectState> weak = block;
    SDL_DestroyProperties(props);
    block.reset();
    kernel::runDeferredReleases();
    EXPECT_TRUE(weak.expired());
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 0);
}

TEST_F(LifetimePendingPreDestroy, WorksWithoutInit)
{
    EXPECT_EQ(SDL_WasInit(0), 0u);
    auto block = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(block, nullptr);
    EXPECT_NE(block->addPreDestroyStep([this] { ++count; }), 0u);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(count, 1);
    EXPECT_EQ(SDL_WasInit(0), 0u);
}

TEST_F(LifetimePendingPreDestroy, StepAddingToAnotherBlockDoesNotDeadlock)
{
    auto a = kernel::getObjectState(SDL_CreateProperties());
    auto b = kernel::getObjectState(SDL_CreateProperties());
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    int aRan = 0;
    int bRan = 0;
    EXPECT_NE(a->addPreDestroyStep(
                  [&]
                  {
                      ++aRan;
                      b->addPreDestroyStep([&] { ++bRan; });
                  }),
              0u);
    kernel::runPendingPreDestroySteps();
    EXPECT_EQ(aRan, 1);
    if (bRan == 0)
    {
        kernel::runPendingPreDestroySteps();
    }
    EXPECT_EQ(bRan, 1);
}

class LifetimeSdlBehaviorSurface : public ::testing::Test
{
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeSdlBehaviorSurface, StateBlockSurvivesDecrementAndDiesWithLastReference)
{
    SDL_Surface *s = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(s, nullptr);
    ++s->refcount;
    auto block = kernel::getObjectState(SDL_GetSurfaceProperties(s));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    SDL_DestroySurface(s);
    EXPECT_EQ(s->refcount, 1);
    EXPECT_TRUE(block->alive());
    SDL_DestroySurface(s);
    EXPECT_FALSE(block->alive());
}

TEST_F(LifetimeSdlBehaviorSurface, QuitKillsStateBlockButLeavesSurfaceAllocated)
{
    SDL_Surface *s = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(s, nullptr);
    auto block = kernel::getObjectState(SDL_GetSurfaceProperties(s));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    SDL_Quit();
    EXPECT_FALSE(block->alive());
    EXPECT_EQ(s->refcount, 1);
    EXPECT_EQ(s->w, 4);
    SDL_DestroySurface(s);
}

TEST_F(LifetimeSdlBehaviorSurface, PropertiesIdIsStaleAfterQuit)
{
    SDL_Surface *s = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(s, nullptr);
    SDL_PropertiesID id = SDL_GetSurfaceProperties(s);
    EXPECT_NE(id, 0u);
    SDL_Quit();
    EXPECT_EQ(SDL_GetSurfaceProperties(s), id);
    EXPECT_EQ(kernel::getObjectState(id), nullptr);
    SDL_DestroySurface(s);
}

TEST_F(LifetimeSdlBehaviorSurface, RleSurfaceDestroyedAfterQuit)
{
    SDL_Surface *s = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(s, nullptr);
    SDL_Surface *other = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(other, nullptr);
    SDL_SetSurfaceRLE(s, true);
    SDL_BlitSurface(s, nullptr, other, nullptr);
    SDL_DestroySurface(other);
    if (!SDL_MUSTLOCK(s))
    {
        SDL_DestroySurface(s);
        GTEST_SKIP();
    }
    SDL_Quit();
    SDL_DestroySurface(s);
    SUCCEED();
}

TEST_F(LifetimeSdlBehaviorSurface, AlternateImageAddsReference)
{
    SDL_Surface *surface = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr);
    SDL_Surface *image = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(image, nullptr);
    EXPECT_TRUE(SDL_AddSurfaceAlternateImage(surface, image));
    EXPECT_EQ(image->refcount, 2);
    SDL_DestroySurface(surface);
    EXPECT_EQ(image->refcount, 1);
    SDL_DestroySurface(image);
}

class LifetimeSdlBehaviorSurfaceWindow : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << SDL_GetError();
        }
    }
    void TearDown() override { SDL_Quit(); }
};

TEST_F(LifetimeSdlBehaviorSurfaceWindow, DestroySurfaceDoesNotDecrementWindowSurface)
{
    SDL_Window *w = SDL_CreateWindow("", 8, 8, 0);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Surface *raw = SDL_GetWindowSurface(w);
    if (raw == nullptr)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    int before = raw->refcount;
    SDL_DestroySurface(raw);
    EXPECT_EQ(raw->refcount, before);
    SDL_DestroyWindow(w);
}

TEST_F(LifetimeSdlBehaviorSurfaceWindow, AddedReferenceIsNeverDropped)
{
    SDL_Window *w = SDL_CreateWindow("", 8, 8, 0);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Surface *raw = SDL_GetWindowSurface(w);
    if (raw == nullptr)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    int before = raw->refcount;
    ++raw->refcount;
    SDL_DestroySurface(raw);
    EXPECT_EQ(raw->refcount, before + 1);
    --raw->refcount;
    SDL_DestroyWindow(w);
}

TEST_F(LifetimeSdlBehaviorSurfaceWindow, WindowSurfaceStateDiesWithWindow)
{
    SDL_Window *w = SDL_CreateWindow("", 8, 8, 0);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Surface *raw = SDL_GetWindowSurface(w);
    if (raw == nullptr)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    auto block = kernel::getObjectState(SDL_GetSurfaceProperties(raw));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    SDL_DestroyWindow(w);
    EXPECT_FALSE(block->alive());
}

// ---------------------------------------------------------------------------------------------------------------------
// Window facts: surface replacement, grandchildren, event lookup and unbalanced video init.

// Answer: a resize only invalidates the window surface; the next SDL_GetWindowSurface destroys the old surface and
// creates a new one at the new pixel size.
TEST_F(LifetimeSdlBehaviorWindow, WindowSurfaceReplacedAtNextGetAfterResize)
{
    SDL_Window *w = SDL_CreateWindow("w", 64, 48, SDL_WINDOW_HIDDEN);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Surface *s1 = SDL_GetWindowSurface(w);
    if (s1 == nullptr)
    {
        std::string error = SDL_GetError();
        SDL_DestroyWindow(w);
        GTEST_SKIP() << error;
    }
    auto b1 = kernel::getObjectState(SDL_GetSurfaceProperties(s1));
    ASSERT_NE(b1, nullptr);
    EXPECT_TRUE(b1->alive());
    EXPECT_TRUE(SDL_SetWindowSize(w, 80, 60));
    EXPECT_TRUE(b1->alive());
    SDL_Surface *s2 = SDL_GetWindowSurface(w);
    ASSERT_NE(s2, nullptr) << SDL_GetError();
    EXPECT_FALSE(b1->alive());
    int pw = 0;
    int ph = 0;
    EXPECT_TRUE(SDL_GetWindowSizeInPixels(w, &pw, &ph));
    EXPECT_EQ(s2->w, pw);
    EXPECT_EQ(s2->h, ph);
    EXPECT_NE(pw, 64);
    SDL_DestroyWindow(w);
}

// Answer: SDL_DestroyWindowSurface frees the window surface and its properties die.
TEST_F(LifetimeSdlBehaviorWindow, DestroyWindowSurfaceKillsSurfaceBlock)
{
    SDL_Window *w = SDL_CreateWindow("w", 64, 48, SDL_WINDOW_HIDDEN);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Surface *s = SDL_GetWindowSurface(w);
    if (s == nullptr)
    {
        std::string error = SDL_GetError();
        SDL_DestroyWindow(w);
        GTEST_SKIP() << error;
    }
    auto block = kernel::getObjectState(SDL_GetSurfaceProperties(s));
    ASSERT_NE(block, nullptr);
    EXPECT_TRUE(block->alive());
    EXPECT_TRUE(SDL_DestroyWindowSurface(w));
    EXPECT_FALSE(block->alive());
    EXPECT_FALSE(SDL_WindowHasSurface(w));
    SDL_DestroyWindow(w);
}

// Answer: grandchildren work on the dummy driver, every window is in SDL_GetWindows, and SDL_DestroyWindow destroys
// descendants deepest first.
TEST_F(LifetimeSdlBehaviorWindow, GrandchildrenDestroyedDeepestFirst)
{
    SDL_Window *p = SDL_CreateWindow("p", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(p, nullptr) << SDL_GetError();
    SDL_PropertiesID props = SDL_CreateProperties();
    ASSERT_NE(props, 0u);
    SDL_SetPointerProperty(props, SDL_PROP_WINDOW_CREATE_PARENT_POINTER, p);
    SDL_SetBooleanProperty(props, SDL_PROP_WINDOW_CREATE_HIDDEN_BOOLEAN, true);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, 16);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, 16);
    SDL_Window *c = SDL_CreateWindowWithProperties(props);
    ASSERT_NE(c, nullptr) << SDL_GetError();
    SDL_SetPointerProperty(props, SDL_PROP_WINDOW_CREATE_PARENT_POINTER, c);
    SDL_Window *g = SDL_CreateWindowWithProperties(props);
    SDL_DestroyProperties(props);
    ASSERT_NE(g, nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_GetWindowParent(g), c);
    EXPECT_EQ(SDL_GetWindowParent(c), p);
    EXPECT_EQ(SDL_GetWindowParent(p), nullptr);
    int count = 0;
    SDL_Window **all = SDL_GetWindows(&count);
    ASSERT_NE(all, nullptr) << SDL_GetError();
    bool foundP = false;
    bool foundC = false;
    bool foundG = false;
    for (int i = 0; i < count; ++i)
    {
        foundP = foundP || all[i] == p;
        foundC = foundC || all[i] == c;
        foundG = foundG || all[i] == g;
    }
    SDL_free(all);
    EXPECT_TRUE(foundP);
    EXPECT_TRUE(foundC);
    EXPECT_TRUE(foundG);
    windowRecord.name = "P";
    windowRecord.order = &order;
    childRecord.name = "C";
    childRecord.order = &order;
    rendererRecord.name = "G";
    rendererRecord.order = &order;
    ASSERT_TRUE(observe(SDL_GetWindowProperties(p), &windowRecord));
    ASSERT_TRUE(observe(SDL_GetWindowProperties(c), &childRecord));
    ASSERT_TRUE(observe(SDL_GetWindowProperties(g), &rendererRecord));
    SDL_WindowID pid = SDL_GetWindowID(p);
    SDL_WindowID cid = SDL_GetWindowID(c);
    SDL_WindowID gid = SDL_GetWindowID(g);
    SDL_DestroyWindow(p);
    EXPECT_EQ(order, (std::vector<std::string>{"G", "C", "P"}));
    EXPECT_EQ(SDL_GetWindowFromID(pid), nullptr);
    EXPECT_EQ(SDL_GetWindowFromID(cid), nullptr);
    EXPECT_EQ(SDL_GetWindowFromID(gid), nullptr);
}

// Answer: SDL_GetWindowFromEvent reads the window id by event category and yields nullptr for events without a window
// and for a destroyed window.
TEST_F(LifetimeSdlBehaviorWindow, GetWindowFromEvent)
{
    SDL_Window *w = SDL_CreateWindow("w", 32, 32, SDL_WINDOW_HIDDEN);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_Event e{};
    e.type = SDL_EVENT_WINDOW_SHOWN;
    e.window.windowID = SDL_GetWindowID(w);
    EXPECT_EQ(SDL_GetWindowFromEvent(&e), w);
    SDL_Event k{};
    k.type = SDL_EVENT_KEY_DOWN;
    k.key.windowID = SDL_GetWindowID(w);
    EXPECT_EQ(SDL_GetWindowFromEvent(&k), w);
    SDL_Event q{};
    q.type = SDL_EVENT_QUIT;
    EXPECT_EQ(SDL_GetWindowFromEvent(&q), nullptr);
    SDL_DestroyWindow(w);
    EXPECT_EQ(SDL_GetWindowFromEvent(&e), nullptr);
}

class LifetimeSdlBehaviorWindowInit : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        ASSERT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    }

    void TearDown() override
    {
        SDL_Quit();
    }
};

// Answer: SDL_CreateWindow with video uninitialized initializes it itself, a count nothing balances.
TEST_F(LifetimeSdlBehaviorWindowInit, CreateWindowInitializesVideoUnbalanced)
{
    SDL_Window *w = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    if (w == nullptr)
    {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_DestroyWindow(w);
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

// Answer: SDL_CreateSoftwareRenderer adds no reference to its surface, records it in the renderer properties, and needs
// no video.
TEST_F(LifetimeSdlBehaviorRender, SoftwareRendererAddsNoSurfaceReference)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    EXPECT_EQ(surface->refcount, 1);
    EXPECT_EQ(SDL_GetRenderWindow(renderer), nullptr);
    EXPECT_EQ(SDL_GetPointerProperty(SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_SURFACE_POINTER, nullptr),
              surface);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_DestroyRenderer(renderer);
    EXPECT_EQ(surface->refcount, 1);
    SDL_DestroySurface(surface);
}

// Answer: SDL_GetRenderTarget and SDL_GetRendererFromTexture add no reference to the texture.
TEST_F(LifetimeSdlBehaviorRender, RenderTargetAndTextureRendererAddNoReference)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 2, 2);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    EXPECT_TRUE(SDL_SetRenderTarget(renderer, texture)) << SDL_GetError();
    EXPECT_EQ(SDL_GetRenderTarget(renderer), texture);
    EXPECT_EQ(texture->refcount, 1);
    EXPECT_EQ(SDL_GetRendererFromTexture(texture), renderer);
    EXPECT_EQ(texture->refcount, 1);
    EXPECT_TRUE(SDL_SetRenderTarget(renderer, nullptr)) << SDL_GetError();
    EXPECT_EQ(SDL_GetRenderTarget(renderer), nullptr);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
}

// Answer: a renderer whose window was destroyed fails every function with a fixed error, SDL_DestroyRenderer still
// frees it, and a freed renderer pointer is rejected by the object-table lookup.
TEST_F(LifetimeSdlBehaviorWindow, HalfDestroyedRendererFailsUntilDestroyFreesIt)
{
    SDL_Window *window = SDL_CreateWindow("w", 16, 16, SDL_WINDOW_HIDDEN);
    ASSERT_NE(window, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateRenderer(window, "software");
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_DestroyWindow(window);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetRendererProperties(renderer), 0u);
    EXPECT_STREQ(SDL_GetError(), "Renderer's window has been destroyed, can't use further");
    EXPECT_EQ(SDL_GetRenderWindow(renderer), nullptr);
    SDL_DestroyRenderer(renderer);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetRendererName(renderer), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
}

// Answer: when the last video count goes, SDL_QuitRender destroys every renderer, software ones included.
TEST_F(LifetimeSdlBehaviorWindow, VideoQuitDestroysSoftwareRenderer)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 2, 2);
    ASSERT_NE(texture, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetRendererProperties(renderer), &rendererRecord));
    ASSERT_TRUE(observe(SDL_GetTextureProperties(texture), &textureRecord));
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_EQ(rendererRecord.count, 1);
    EXPECT_EQ(textureRecord.count, 1);
    SDL_ClearError();
    EXPECT_EQ(SDL_GetRendererName(renderer), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
    SDL_DestroySurface(surface);
}

// Answer: SDL_CreateWindowAndRenderer with video uninitialized initializes it itself, a count nothing balances.
TEST_F(LifetimeSdlBehaviorWindowInit, CreateWindowAndRendererInitializesVideoUnbalanced)
{
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    if (!SDL_CreateWindowAndRenderer("w", 16, 16, SDL_WINDOW_HIDDEN, &window, &renderer))
    {
        GTEST_SKIP() << SDL_GetError();
    }
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    EXPECT_NE(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

// Answer: a software renderer can be created, cleared and flushed without video ever being initialized.
TEST_F(LifetimeSdlBehaviorWindowInit, SoftwareRendererNeedsNoVideo)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_TRUE(SDL_RenderClear(renderer)) << SDL_GetError();
    EXPECT_TRUE(SDL_FlushRenderer(renderer)) << SDL_GetError();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
}

// Answer: when video quits, SDL frees every cursor and the default one; afterwards SDL_SetCursor rejects an old
// cursor even with video down.
TEST_F(LifetimeSdlBehaviorWindow, VideoQuitFreesCursors)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Cursor *c = SDL_CreateColorCursor(surface, 0, 0);
    ASSERT_NE(c, nullptr) << SDL_GetError();
    ASSERT_TRUE(SDL_SetCursor(c)) << SDL_GetError();
    EXPECT_EQ(SDL_GetCursor(), c);
    EXPECT_NE(SDL_GetDefaultCursor(), nullptr);

    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    EXPECT_EQ(SDL_GetCursor(), nullptr);
    EXPECT_EQ(SDL_GetDefaultCursor(), nullptr);
    // c was freed by SDL, so it must never be destroyed here.
    EXPECT_FALSE(SDL_SetCursor(c));
    EXPECT_STREQ(SDL_GetError(), "Cursor not associated with the current mouse");
    SDL_DestroySurface(surface);
}

// Answer: a cursor created with video down is dropped from SDL's list when video initializes; it can then be
// neither set nor freed.
TEST_F(LifetimeSdlBehaviorWindowInit, CursorCreatedWithoutVideoIsOrphanedByVideoInit)
{
    SDL_Surface *surface = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(surface, nullptr) << SDL_GetError();
    SDL_Cursor *c = SDL_CreateColorCursor(surface, 0, 0);
    ASSERT_NE(c, nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);

    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_VIDEO)) << SDL_GetError();
    EXPECT_FALSE(SDL_SetCursor(c));
    EXPECT_STREQ(SDL_GetError(), "Cursor not associated with the current mouse");
    // SDL can no longer free c (SDL_DestroyCursor ignores it), so the test leaves it.
    SDL_DestroySurface(surface);
}

// Answer: without video, SDL's GL current-state functions fail, and SDL_GL_DestroyContext fails before it looks
// at the context.
TEST_F(LifetimeSdlBehaviorWindowInit, GLFunctionsNeedVideo)
{
    EXPECT_EQ(SDL_GL_GetCurrentContext(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_EQ(SDL_GL_GetCurrentWindow(), nullptr);
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_FALSE(SDL_GL_MakeCurrent(nullptr, nullptr));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");

    // SDL checks for video before it looks at the context, so fake is never touched; this is why a context
    // can't be destroyed once video has quit.
    int marker = 0;
    SDL_GLContext fake = reinterpret_cast<SDL_GLContext>(&marker);
    EXPECT_FALSE(SDL_GL_DestroyContext(fake));
    EXPECT_STREQ(SDL_GetError(), "Video subsystem has not been initialized");
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
}

class LifetimeSdlBehaviorGPU : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << SDL_GetError();
        }
        device_ = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                          SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                          SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB,
                                      false, nullptr);
        if (device_ == nullptr)
        {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
    }

    void TearDown() override
    {
        if (device_ != nullptr)
        {
            SDL_DestroyGPUDevice(device_);
            device_ = nullptr;
        }
        SDL_Quit();
    }

    SDL_GPUDevice *device_ = nullptr;
};

// Answer: The properties of a GPU device are destroyed inside SDL_DestroyGPUDevice, so a cleanup on them runs then.
TEST_F(LifetimeSdlBehaviorGPU, GPUDevicePropertiesDieWithTheDevice)
{
    CleanupRecord r;
    ASSERT_TRUE(observe(SDL_GetGPUDeviceProperties(device_), &r));
    EXPECT_EQ(r.count, 0);
    SDL_DestroyGPUDevice(device_);
    device_ = nullptr;
    EXPECT_EQ(r.count, 1);
}

// Answer: SDL_CreateGPURenderer with a null device makes its own device and destroys it with the renderer.
TEST_F(LifetimeSdlBehaviorGPU, GPURendererDestroysTheDeviceItMade)
{
    SDL_Renderer *renderer = SDL_CreateGPURenderer(nullptr, nullptr);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    SDL_GPUDevice *own = SDL_GetGPURendererDevice(renderer);
    ASSERT_NE(own, nullptr);
    EXPECT_NE(own, device_);
    CleanupRecord r;
    ASSERT_TRUE(observe(SDL_GetGPUDeviceProperties(own), &r));
    SDL_DestroyRenderer(renderer);
    EXPECT_EQ(r.count, 1);
}

// Answer: SDL_CreateGPURenderer with a given device never destroys that device, even when the renderer goes away.
TEST_F(LifetimeSdlBehaviorGPU, GPURendererLeavesAGivenDevice)
{
    SDL_Renderer *renderer = SDL_CreateGPURenderer(device_, nullptr);
    ASSERT_NE(renderer, nullptr) << SDL_GetError();
    EXPECT_EQ(SDL_GetGPURendererDevice(renderer), device_);
    CleanupRecord r;
    ASSERT_TRUE(observe(SDL_GetGPUDeviceProperties(device_), &r));
    SDL_DestroyRenderer(renderer);
    EXPECT_EQ(r.count, 0);
    EXPECT_NE(SDL_GetGPUDeviceDriver(device_), nullptr);
    SDL_DestroyGPUDevice(device_);
    device_ = nullptr;
    EXPECT_EQ(r.count, 1);
}

// Answer: SDL_ReleaseWindowFromGPUDevice on a window the device never claimed returns silently and sets no error.
TEST_F(LifetimeSdlBehaviorGPU, ReleasingAnUnclaimedWindowIsSilent)
{
    SDL_Window *w = SDL_CreateWindow("test", 8, 8, SDL_WINDOW_HIDDEN);
    ASSERT_NE(w, nullptr) << SDL_GetError();
    SDL_ClearError();
    SDL_ReleaseWindowFromGPUDevice(device_, w);
    EXPECT_STREQ(SDL_GetError(), "");
    SDL_DestroyWindow(w);
}

// Answer: SDL_Quit with a live GPU device returns normally; the device must never be destroyed afterwards.
TEST_F(LifetimeSdlBehaviorGPU, QuitWithALiveDeviceReturns)
{
    SDL_Quit();
    EXPECT_EQ(SDL_WasInit(SDL_INIT_VIDEO), 0u);
    // The device is leaked on purpose: it must never be destroyed after SDL_Quit.
    device_ = nullptr;
}

// Answer: every pass of one kind on one command buffer has the same pointer (it is embedded in the buffer), so a pass's identity needs a token.
TEST_F(LifetimeSdlBehaviorGPU, EachPassOfAKindHasOnePointer)
{
    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(device_);
    ASSERT_NE(cb, nullptr) << SDL_GetError();
    SDL_GPUCopyPass *a = SDL_BeginGPUCopyPass(cb);
    ASSERT_NE(a, nullptr) << SDL_GetError();
    SDL_EndGPUCopyPass(a);
    SDL_GPUCopyPass *b = SDL_BeginGPUCopyPass(cb);
    ASSERT_NE(b, nullptr) << SDL_GetError();
    EXPECT_EQ(a, b);
    SDL_EndGPUCopyPass(b);
    SDL_GPUComputePass *c = SDL_BeginGPUComputePass(cb, nullptr, 0, nullptr, 0);
    ASSERT_NE(c, nullptr) << SDL_GetError();
    SDL_EndGPUComputePass(c);
    SDL_GPUComputePass *d = SDL_BeginGPUComputePass(cb, nullptr, 0, nullptr, 0);
    ASSERT_NE(d, nullptr) << SDL_GetError();
    EXPECT_EQ(c, d);
    SDL_EndGPUComputePass(d);
    EXPECT_TRUE(SDL_SubmitGPUCommandBuffer(cb));
}

class LifetimeSdlBehaviorAudio : public ::testing::Test
{
  protected:
    void SetUp() override { SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy"); }
    void TearDown() override { SDL_Quit(); }

    static SDL_AudioStream *makeStream()
    {
        SDL_AudioSpec s{};
        s.format = SDL_AUDIO_S16;
        s.channels = 1;
        s.freq = 8000;
        return SDL_CreateAudioStream(&s, &s);
    }

    CleanupRecord record;
};

// Answer: SDL_QuitAudio destroys a stream that was created while audio was initialized.
TEST_F(LifetimeSdlBehaviorAudio, AudioQuitDestroysStreamsCreatedWithAudio)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioStream *stream = makeStream();
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetAudioStreamProperties(stream), &record));
    EXPECT_EQ(record.count, 0);
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    EXPECT_EQ(record.count, 1);
}

// Answer: A stream created while audio is down is never destroyed by SDL.
TEST_F(LifetimeSdlBehaviorAudio, StreamCreatedWithoutAudioSurvivesAudioQuit)
{
    SDL_AudioStream *stream = makeStream();
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetAudioStreamProperties(stream), &record));
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    EXPECT_EQ(record.count, 0);
    char const data[4] = {};
    EXPECT_TRUE(SDL_PutAudioStreamData(stream, data, sizeof data));
    SDL_DestroyAudioStream(stream);
}

// Answer: With auto cleanup off, a stream survives SDL_Quit.
TEST_F(LifetimeSdlBehaviorAudio, AutoCleanupFalseKeepsStreamThroughQuit)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioStream *stream = makeStream();
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    SDL_PropertiesID props = SDL_GetAudioStreamProperties(stream);
    ASSERT_TRUE(SDL_SetBooleanProperty(props, SDL_PROP_AUDIOSTREAM_AUTO_CLEANUP_BOOLEAN, false));
    SDL_Quit();
    char const data[4] = {};
    EXPECT_TRUE(SDL_PutAudioStreamData(stream, data, sizeof data));
    EXPECT_GT(SDL_GetAudioStreamAvailable(stream), 0);
    SDL_DestroyAudioStream(stream);
}

// Answer: At SDL_Quit the stream's properties are destroyed before the global properties.
TEST_F(LifetimeSdlBehaviorAudio, StreamPropertiesDestroyedBeforeGlobalAtQuit)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioStream *stream = makeStream();
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    std::vector<std::string> order;
    CleanupRecord streamRecord;
    streamRecord.name = "stream";
    streamRecord.order = &order;
    CleanupRecord globalRecord;
    globalRecord.name = "global";
    globalRecord.order = &order;
    ASSERT_TRUE(observe(SDL_GetAudioStreamProperties(stream), &streamRecord));
    ASSERT_TRUE(observe(SDL_GetGlobalProperties(), &globalRecord));
    SDL_Quit();
    EXPECT_EQ(order, (std::vector<std::string>{"stream", "global"}));
}

// Answer: Device instance IDs are never reused, even across audio restarts.
TEST_F(LifetimeSdlBehaviorAudio, DeviceIdsAreNeverReused)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioDeviceID id1 = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    ASSERT_NE(id1, 0u) << SDL_GetError();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioDeviceID id2 = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    ASSERT_NE(id2, 0u) << SDL_GetError();
    EXPECT_NE(id2, id1);
    SDL_ClearError();
    EXPECT_FALSE(SDL_PauseAudioDevice(id1));
    EXPECT_STREQ(SDL_GetError(), "Invalid audio device instance ID");
    SDL_CloseAudioDevice(id2);
}

// Answer: Closing a device unbinds its streams without destroying them.
TEST_F(LifetimeSdlBehaviorAudio, ClosingDeviceUnbindsStreams)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioDeviceID dev = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    ASSERT_NE(dev, 0u) << SDL_GetError();
    SDL_AudioStream *stream = makeStream();
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    ASSERT_TRUE(observe(SDL_GetAudioStreamProperties(stream), &record));
    ASSERT_TRUE(SDL_BindAudioStream(dev, stream)) << SDL_GetError();
    SDL_CloseAudioDevice(dev);
    EXPECT_EQ(record.count, 0);
    EXPECT_EQ(SDL_GetAudioStreamDevice(stream), 0u);
    SDL_DestroyAudioStream(stream);
}

// Answer: Destroying a stream made by SDL_OpenAudioDeviceStream closes its device.
TEST_F(LifetimeSdlBehaviorAudio, DestroyingDeviceStreamClosesDevice)
{
    ASSERT_TRUE(SDL_InitSubSystem(SDL_INIT_AUDIO)) << SDL_GetError();
    SDL_AudioStream *stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr, nullptr, nullptr);
    ASSERT_NE(stream, nullptr) << SDL_GetError();
    SDL_AudioDeviceID dev = SDL_GetAudioStreamDevice(stream);
    ASSERT_NE(dev, 0u);
    SDL_DestroyAudioStream(stream);
    SDL_ClearError();
    EXPECT_FALSE(SDL_PauseAudioDevice(dev));
    EXPECT_STREQ(SDL_GetError(), "Invalid audio device instance ID");
}
