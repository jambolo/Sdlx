// Tests for Sdlx::Properties. Headless: no window and no SDL_Init. Every test leaves SDL quit, so the executable also
// passes when run as a single process.

#include <SDL3/SDL.h>

#include <Sdlx/Properties.h>

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <future>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

static_assert(!std::is_copy_constructible_v<Sdlx::Properties>);
static_assert(!std::is_copy_assignable_v<Sdlx::Properties>);
static_assert(std::is_nothrow_move_constructible_v<Sdlx::Properties>);
static_assert(std::is_nothrow_move_assignable_v<Sdlx::Properties>);
static_assert(std::is_nothrow_swappable_v<Sdlx::Properties>);
static_assert(!std::is_convertible_v<SDL_PropertiesID, Sdlx::Properties>);
static_assert(!std::is_convertible_v<Sdlx::Properties, bool>);

namespace {
std::atomic<int> g_cleanupCount{0};

void SDLCALL countCleanup(void *, void *) { ++g_cleanupCount; }
} // namespace

// ---- PropertiesTest: ownership ----

class PropertiesTest : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesTest, DefaultIsEmpty) {
    Sdlx::Properties p;
    EXPECT_EQ(p.get(), 0u);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.owns());
    EXPECT_EQ(p.release(), 0u);
}

TEST_F(PropertiesTest, CreateOwns) {
    Sdlx::Properties a = Sdlx::Properties::create();
    Sdlx::Properties b = Sdlx::Properties::create();
    EXPECT_TRUE(a);
    EXPECT_TRUE(a.owns());
    EXPECT_TRUE(b);
    EXPECT_NE(a.get(), b.get());
}

TEST_F(PropertiesTest, AdoptingConstructorDestroys) {
    SDL_PropertiesID raw = SDL_CreateProperties();
    ASSERT_NE(raw, 0u);
    {
        Sdlx::Properties p(raw);
        EXPECT_TRUE(p.owns());
        EXPECT_EQ(p.get(), raw);
    }
    EXPECT_FALSE(SDL_SetNumberProperty(raw, "n", 1));
}

TEST_F(PropertiesTest, BorrowDoesNotDestroy) {
    SDL_PropertiesID raw = SDL_CreateProperties();
    ASSERT_NE(raw, 0u);
    {
        Sdlx::Properties p = Sdlx::Properties::borrow(raw);
        EXPECT_FALSE(p.owns());
        EXPECT_EQ(p.get(), raw);
    }
    EXPECT_TRUE(SDL_SetNumberProperty(raw, "n", 1));
    SDL_DestroyProperties(raw);
}

TEST_F(PropertiesTest, BorrowZeroIsEmpty) {
    Sdlx::Properties p = Sdlx::Properties::borrow(0);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.owns());
}

TEST_F(PropertiesTest, GlobalIsBorrowed) {
    {
        Sdlx::Properties g = Sdlx::Properties::global();
        EXPECT_FALSE(g.owns());
        EXPECT_EQ(g.get(), SDL_GetGlobalProperties());
        EXPECT_TRUE(g.setNumber("Sdlx.test.global", 42));
    }
    Sdlx::Properties again = Sdlx::Properties::global();
    EXPECT_EQ(again.getNumber("Sdlx.test.global"), 42);
    EXPECT_TRUE(again.clear("Sdlx.test.global"));
}

TEST_F(PropertiesTest, MoveConstruction) {
    Sdlx::Properties a = Sdlx::Properties::create();
    SDL_PropertiesID id = a.get();
    Sdlx::Properties b(std::move(a));
    EXPECT_EQ(b.get(), id);
    EXPECT_TRUE(b.owns());
    EXPECT_EQ(a.get(), 0u);
    EXPECT_FALSE(a.owns());
}

TEST_F(PropertiesTest, MoveAssignmentTransfersAndDestroysOld) {
    Sdlx::Properties a = Sdlx::Properties::create();
    Sdlx::Properties b = Sdlx::Properties::create();
    SDL_PropertiesID idA = a.get();
    SDL_PropertiesID idB = b.get();
    b = std::move(a);
    EXPECT_EQ(b.get(), idA);
    EXPECT_TRUE(b.owns());
    EXPECT_EQ(a.get(), 0u);
    EXPECT_FALSE(a.owns());
    EXPECT_FALSE(SDL_SetNumberProperty(idB, "n", 1));
}

TEST_F(PropertiesTest, SelfMoveKeepsSet) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID id = p.get();
    Sdlx::Properties &alias = p;
    p = std::move(alias);
    EXPECT_EQ(p.get(), id);
    EXPECT_TRUE(p.owns());
    EXPECT_TRUE(p.setNumber("n", 1));
}

TEST_F(PropertiesTest, ReleaseGivesUpId) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID id = p.get();
    EXPECT_EQ(p.release(), id);
    EXPECT_FALSE(p);
    EXPECT_FALSE(p.owns());
    EXPECT_TRUE(SDL_SetNumberProperty(id, "n", 1));
    SDL_DestroyProperties(id);
}

TEST_F(PropertiesTest, ResetDestroys) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID id = p.get();
    p.reset();
    EXPECT_FALSE(p);
    EXPECT_FALSE(SDL_SetNumberProperty(id, "n", 1));
}

TEST_F(PropertiesTest, ResetToOwnSetKeepsIt) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID raw = p.get();
    ASSERT_NE(raw, 0u);
    ASSERT_TRUE(SDL_SetNumberProperty(raw, "n", 1));

    p.reset(raw);
    EXPECT_EQ(p.get(), raw);
    EXPECT_TRUE(p.owns());
    EXPECT_EQ(SDL_GetNumberProperty(raw, "n", 0), 1);
    EXPECT_TRUE(SDL_SetNumberProperty(raw, "n", 2));

    p.reset();
    EXPECT_FALSE(SDL_SetNumberProperty(raw, "n", 3));
}

TEST_F(PropertiesTest, ResetAdoptsAndDestroysPrevious) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID old = p.get();
    SDL_PropertiesID raw = SDL_CreateProperties();
    ASSERT_NE(raw, 0u);
    p.reset(raw);
    EXPECT_TRUE(p.owns());
    EXPECT_EQ(p.get(), raw);
    EXPECT_FALSE(SDL_SetNumberProperty(old, "n", 1));
}

TEST_F(PropertiesTest, SwapExchanges) {
    SDL_PropertiesID raw = SDL_CreateProperties();
    ASSERT_NE(raw, 0u);
    Sdlx::Properties owned = Sdlx::Properties::create();
    Sdlx::Properties borrowed = Sdlx::Properties::borrow(raw);
    SDL_PropertiesID ownedId = owned.get();
    owned.swap(borrowed);
    EXPECT_EQ(owned.get(), raw);
    EXPECT_FALSE(owned.owns());
    EXPECT_EQ(borrowed.get(), ownedId);
    EXPECT_TRUE(borrowed.owns());
    using std::swap;
    swap(owned, borrowed);
    EXPECT_EQ(owned.get(), ownedId);
    EXPECT_TRUE(owned.owns());
    EXPECT_EQ(borrowed.get(), raw);
    EXPECT_FALSE(borrowed.owns());
    SDL_DestroyProperties(raw);
}

TEST_F(PropertiesTest, BorrowedResetLeavesSetAlive) {
    SDL_PropertiesID raw = SDL_CreateProperties();
    ASSERT_NE(raw, 0u);
    Sdlx::Properties p = Sdlx::Properties::borrow(raw);
    p.reset();
    EXPECT_FALSE(p);
    EXPECT_TRUE(SDL_SetNumberProperty(raw, "n", 1));
    SDL_DestroyProperties(raw);
}

// ---- PropertiesSdlBehavior: SDL tripwires ----

class PropertiesSdlBehavior : public ::testing::Test {
  protected:
    void SetUp() override { g_cleanupCount = 0; }
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesSdlBehavior, IdNotReusedAfterQuit) {
    SDL_PropertiesID id1 = SDL_CreateProperties();
    ASSERT_NE(id1, 0u);
    SDL_Quit();
    SDL_PropertiesID id2 = SDL_CreateProperties();
    ASSERT_NE(id2, 0u);
    EXPECT_NE(id2, id1);
    SDL_DestroyProperties(id2);
}

TEST_F(PropertiesSdlBehavior, WorksWithoutInit) {
    ASSERT_EQ(SDL_WasInit(0), 0u);
    SDL_PropertiesID id = SDL_CreateProperties();
    ASSERT_NE(id, 0u);
    EXPECT_TRUE(SDL_SetNumberProperty(id, "n", 7));
    EXPECT_EQ(SDL_GetNumberProperty(id, "n", 0), 7);
    EXPECT_NE(SDL_GetGlobalProperties(), 0u);
    EXPECT_TRUE(SDL_LockProperties(id));
    SDL_UnlockProperties(id);
    EXPECT_TRUE(SDL_HasProperty(id, "n"));
    SDL_DestroyProperties(id);
}

TEST_F(PropertiesSdlBehavior, CleanupRunsOnceOnDestroyedId) {
    SDL_PropertiesID id = SDL_CreateProperties();
    ASSERT_NE(id, 0u);
    SDL_DestroyProperties(id);
    int dummy = 0;
    EXPECT_FALSE(SDL_SetPointerPropertyWithCleanup(id, "p", &dummy, countCleanup, nullptr));
    EXPECT_EQ(g_cleanupCount.load(), 1);
}

TEST_F(PropertiesSdlBehavior, CleanupRunsAtOnceForNullValue) {
    SDL_PropertiesID id = SDL_CreateProperties();
    ASSERT_NE(id, 0u);
    EXPECT_TRUE(SDL_SetPointerPropertyWithCleanup(id, "p", nullptr, countCleanup, nullptr));
    EXPECT_EQ(g_cleanupCount.load(), 1);
    SDL_DestroyProperties(id);
    EXPECT_EQ(g_cleanupCount.load(), 1);
}

TEST_F(PropertiesSdlBehavior, CopySkipsCleanupProperties) {
    SDL_PropertiesID src = SDL_CreateProperties();
    SDL_PropertiesID dst = SDL_CreateProperties();
    ASSERT_NE(src, 0u);
    ASSERT_NE(dst, 0u);
    int dummy = 0;
    ASSERT_TRUE(SDL_SetPointerPropertyWithCleanup(src, "p", &dummy, countCleanup, nullptr));
    ASSERT_TRUE(SDL_SetNumberProperty(src, "n", 3));
    EXPECT_TRUE(SDL_CopyProperties(src, dst));
    EXPECT_FALSE(SDL_HasProperty(dst, "p"));
    EXPECT_TRUE(SDL_HasProperty(dst, "n"));
    SDL_DestroyProperties(src);
    SDL_DestroyProperties(dst);
    EXPECT_EQ(g_cleanupCount.load(), 1);
}

TEST_F(PropertiesSdlBehavior, LockIsRecursive) {
    SDL_PropertiesID id = SDL_CreateProperties();
    ASSERT_NE(id, 0u);
    ASSERT_TRUE(SDL_SetNumberProperty(id, "n", 5));
    EXPECT_TRUE(SDL_LockProperties(id));
    EXPECT_TRUE(SDL_LockProperties(id));
    EXPECT_EQ(SDL_GetNumberProperty(id, "n", 0), 5);
    SDL_UnlockProperties(id);
    SDL_UnlockProperties(id);
    SDL_DestroyProperties(id);
}

TEST_F(PropertiesSdlBehavior, DestroyedIdIsRejected) {
    SDL_PropertiesID id = SDL_CreateProperties();
    ASSERT_NE(id, 0u);
    ASSERT_TRUE(SDL_SetNumberProperty(id, "n", 1));
    SDL_DestroyProperties(id);
    EXPECT_FALSE(SDL_HasProperty(id, "n"));
    EXPECT_FALSE(SDL_SetNumberProperty(id, "n", 1));
}

// ---- PropertiesValues: typed values, conversions, defaults, names and copies ----

class PropertiesValues : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesValues, PointerRoundTrip) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    EXPECT_TRUE(p.setPointer("ptr", &local));
    EXPECT_EQ(p.getPointer("ptr"), static_cast<void *>(&local));
}

TEST_F(PropertiesValues, StringRoundTripCopiesString) {
    Sdlx::Properties p = Sdlx::Properties::create();
    std::string text = "hello";
    EXPECT_TRUE(p.setString("s", text.c_str()));
    text = "changed";
    EXPECT_EQ(p.getString("s"), "hello");
}

TEST_F(PropertiesValues, NumberRoundTrip) {
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setNumber("n", 1234));
    EXPECT_TRUE(p.setNumber("min", std::numeric_limits<std::int64_t>::min()));
    EXPECT_TRUE(p.setNumber("max", std::numeric_limits<std::int64_t>::max()));
    EXPECT_EQ(p.getNumber("n"), static_cast<std::int64_t>(1234));
    EXPECT_EQ(p.getNumber("min"), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(p.getNumber("max"), std::numeric_limits<std::int64_t>::max());
}

TEST_F(PropertiesValues, FloatRoundTrip) {
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setFloat("f", 3.25f));
    EXPECT_FLOAT_EQ(p.getFloat("f"), 3.25f);
}

TEST_F(PropertiesValues, BooleanRoundTrip) {
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setBoolean("t", true));
    EXPECT_TRUE(p.setBoolean("f", false));
    EXPECT_TRUE(p.getBoolean("t"));
    EXPECT_FALSE(p.getBoolean("f", true));
}

TEST_F(PropertiesValues, TypesAndHas) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    p.setPointer("p", &local);
    p.setString("s", "x");
    p.setNumber("n", 1);
    p.setFloat("f", 1.0f);
    p.setBoolean("b", true);
    EXPECT_EQ(p.getType("p"), Sdlx::Properties::Type::POINTER);
    EXPECT_EQ(p.getType("s"), Sdlx::Properties::Type::STRING);
    EXPECT_EQ(p.getType("n"), Sdlx::Properties::Type::NUMBER);
    EXPECT_EQ(p.getType("f"), Sdlx::Properties::Type::FLOAT);
    EXPECT_EQ(p.getType("b"), Sdlx::Properties::Type::BOOLEAN);
    EXPECT_EQ(p.getType("missing"), Sdlx::Properties::Type::INVALID);
    EXPECT_TRUE(p.has("p"));
    EXPECT_FALSE(p.has("missing"));
}

TEST_F(PropertiesValues, DefaultsForMissingNames) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    EXPECT_EQ(p.getPointer("m"), nullptr);
    EXPECT_EQ(p.getPointer("m", &local), static_cast<void *>(&local));
    EXPECT_EQ(p.getString("m"), "");
    EXPECT_EQ(p.getString("m", "dflt"), "dflt");
    EXPECT_EQ(p.getString("m", nullptr), "");
    EXPECT_EQ(p.getNumber("m"), static_cast<std::int64_t>(0));
    EXPECT_EQ(p.getNumber("m", 9), static_cast<std::int64_t>(9));
    EXPECT_FLOAT_EQ(p.getFloat("m"), 0.0f);
    EXPECT_FLOAT_EQ(p.getFloat("m", 2.0f), 2.0f);
    EXPECT_FALSE(p.getBoolean("m"));
    EXPECT_TRUE(p.getBoolean("m", true));
}

TEST_F(PropertiesValues, StringToNumberConversions) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setString("dec", "42");
    p.setString("hex", "0x10");
    EXPECT_EQ(p.getNumber("dec"), static_cast<std::int64_t>(42));
    EXPECT_EQ(p.getNumber("hex"), static_cast<std::int64_t>(16));
}

TEST_F(PropertiesValues, NumberAndFloatToString) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setNumber("n", 42);
    p.setFloat("f", 1.5f);
    EXPECT_EQ(p.getString("n"), "42");
    EXPECT_EQ(p.getString("f"), "1.500000");
}

TEST_F(PropertiesValues, FloatToNumberRoundsAwayFromZero) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setFloat("pos", 2.5f);
    p.setFloat("neg", -2.5f);
    EXPECT_EQ(p.getNumber("pos"), static_cast<std::int64_t>(3));
    EXPECT_EQ(p.getNumber("neg"), static_cast<std::int64_t>(-3));
}

TEST_F(PropertiesValues, BooleanConversions) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setBoolean("t", true);
    p.setBoolean("f", false);
    EXPECT_EQ(p.getString("t"), "true");
    EXPECT_EQ(p.getString("f"), "false");
    EXPECT_EQ(p.getNumber("t"), static_cast<std::int64_t>(1));
    EXPECT_FLOAT_EQ(p.getFloat("t"), 1.0f);
}

TEST_F(PropertiesValues, NumberToBoolean) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setNumber("zero", 0);
    p.setNumber("one", 1);
    EXPECT_FALSE(p.getBoolean("zero", true));
    EXPECT_TRUE(p.getBoolean("one"));
}

TEST_F(PropertiesValues, StringToBoolean) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setString("a", "false");
    p.setString("b", "0");
    p.setString("c", "yes");
    EXPECT_FALSE(p.getBoolean("a", true));
    EXPECT_FALSE(p.getBoolean("b", true));
    EXPECT_TRUE(p.getBoolean("c"));
}

TEST_F(PropertiesValues, GetPointerOfNonPointerGivesDefault) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    p.setNumber("n", 5);
    EXPECT_EQ(p.getPointer("n", &local), static_cast<void *>(&local));
}

TEST_F(PropertiesValues, SetReplacesOtherType) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setNumber("x", 1);
    EXPECT_TRUE(p.setString("x", "one"));
    EXPECT_EQ(p.getType("x"), Sdlx::Properties::Type::STRING);
}

TEST_F(PropertiesValues, NullValueClears) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    p.setString("s", "x");
    p.setPointer("p", &local);
    EXPECT_TRUE(p.setString("s", nullptr));
    EXPECT_TRUE(p.setPointer("p", nullptr));
    EXPECT_FALSE(p.has("s"));
    EXPECT_FALSE(p.has("p"));
}

TEST_F(PropertiesValues, ClearRemoves) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setNumber("n", 1);
    EXPECT_TRUE(p.clear("n"));
    EXPECT_FALSE(p.has("n"));
    EXPECT_TRUE(p.clear("missing"));
}

TEST_F(PropertiesValues, EmptyPropertiesFailAndGiveDefaults) {
    Sdlx::Properties empty;
    Sdlx::Properties created = Sdlx::Properties::create();
    int local = 0;
    SDL_ClearError();
    EXPECT_FALSE(empty.setPointer("a", &local));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.setString("a", "x"));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.setNumber("a", 1));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.setFloat("a", 1.0f));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.setBoolean("a", true));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.clear("a"));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());

    EXPECT_EQ(empty.getPointer("a", &local), static_cast<void *>(&local));
    EXPECT_EQ(empty.getString("a", "d"), "d");
    EXPECT_EQ(empty.getNumber("a", 4), static_cast<std::int64_t>(4));
    EXPECT_FLOAT_EQ(empty.getFloat("a", 4.0f), 4.0f);
    EXPECT_TRUE(empty.getBoolean("a", true));
    EXPECT_FALSE(empty.has("a"));
    EXPECT_EQ(empty.getType("a"), Sdlx::Properties::Type::INVALID);

    SDL_ClearError();
    EXPECT_TRUE(empty.names().empty());
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(empty.copyTo(created));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
    SDL_ClearError();
    EXPECT_FALSE(created.copyTo(empty));
    EXPECT_FALSE(std::string(SDL_GetError()).empty());
}

TEST_F(PropertiesValues, NullAndEmptyNames) {
    Sdlx::Properties p = Sdlx::Properties::create();
    int local = 0;
    char const *const badNames[] = {nullptr, ""};
    for (char const *name : badNames) {
        SDL_ClearError();
        EXPECT_FALSE(p.setPointer(name, &local));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());
        SDL_ClearError();
        EXPECT_FALSE(p.setString(name, "x"));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());
        SDL_ClearError();
        EXPECT_FALSE(p.setNumber(name, 1));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());
        SDL_ClearError();
        EXPECT_FALSE(p.setFloat(name, 1.0f));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());
        SDL_ClearError();
        EXPECT_FALSE(p.setBoolean(name, true));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());
        SDL_ClearError();
        EXPECT_FALSE(p.clear(name));
        EXPECT_FALSE(std::string(SDL_GetError()).empty());

        EXPECT_EQ(p.getPointer(name, &local), static_cast<void *>(&local));
        EXPECT_EQ(p.getString(name, "d"), "d");
        EXPECT_EQ(p.getNumber(name, 4), static_cast<std::int64_t>(4));
        EXPECT_FLOAT_EQ(p.getFloat(name, 4.0f), 4.0f);
        EXPECT_TRUE(p.getBoolean(name, true));
        EXPECT_FALSE(p.has(name));
        EXPECT_EQ(p.getType(name), Sdlx::Properties::Type::INVALID);
    }
}

TEST_F(PropertiesValues, NamesListsProperties) {
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.names().empty());
    p.setNumber("a", 1);
    p.setString("b", "x");
    p.setBoolean("c", true);
    std::vector<std::string> names = p.names();
    std::sort(names.begin(), names.end());
    EXPECT_EQ(names, (std::vector<std::string>{"a", "b", "c"}));
}

TEST_F(PropertiesValues, CopyToCopiesAndMerges) {
    int cleanupCount = 0;
    int plain = 0;
    int withCleanup = 0;
    Sdlx::Properties src = Sdlx::Properties::create();
    Sdlx::Properties dst = Sdlx::Properties::create();
    src.setString("s", "text");
    src.setNumber("n", 12);
    src.setFloat("f", 0.5f);
    src.setBoolean("b", true);
    src.setPointer("p", &plain);
    src.setNumber("same", 1);
    src.setPointer("cl", &withCleanup, [&cleanupCount](void *) { ++cleanupCount; });
    dst.setString("same", "old");
    dst.setNumber("only", 77);

    EXPECT_TRUE(src.copyTo(dst));
    EXPECT_EQ(dst.getString("s"), "text");
    EXPECT_EQ(dst.getNumber("n"), static_cast<std::int64_t>(12));
    EXPECT_FLOAT_EQ(dst.getFloat("f"), 0.5f);
    EXPECT_TRUE(dst.getBoolean("b"));
    EXPECT_EQ(dst.getPointer("p"), static_cast<void *>(&plain));
    EXPECT_EQ(dst.getType("same"), Sdlx::Properties::Type::NUMBER);
    EXPECT_EQ(dst.getNumber("same"), static_cast<std::int64_t>(1));
    EXPECT_EQ(dst.getNumber("only"), static_cast<std::int64_t>(77));
    EXPECT_FALSE(dst.has("cl"));
    EXPECT_EQ(cleanupCount, 0);
    src.reset();
    EXPECT_EQ(cleanupCount, 1);
}

TEST_F(PropertiesValues, CopyToItself) {
    Sdlx::Properties p = Sdlx::Properties::create();
    p.setNumber("n", 3);
    p.setString("s", "x");
    EXPECT_TRUE(p.copyTo(p));
    EXPECT_EQ(p.getNumber("n"), static_cast<std::int64_t>(3));
    EXPECT_EQ(p.getString("s"), "x");
}

TEST_F(PropertiesValues, GetStringThenCopyDoesNotDoubleFree) {
    Sdlx::Properties src = Sdlx::Properties::create();
    Sdlx::Properties dst = Sdlx::Properties::create();
    src.setNumber("n", 7);
    src.setFloat("f", 1.5f);
    EXPECT_EQ(src.getString("n"), "7");
    EXPECT_EQ(src.getString("f"), "1.500000");
    EXPECT_TRUE(src.copyTo(dst));
    EXPECT_EQ(dst.getString("n"), "7");
    EXPECT_EQ(dst.getString("f"), "1.500000");
    EXPECT_EQ(dst.getNumber("n"), static_cast<std::int64_t>(7));
    EXPECT_FLOAT_EQ(dst.getFloat("f"), 1.5f);
    dst.reset();
    src.reset();
}

// ---- PropertiesCleanup: pointer cleanups ----

class PropertiesCleanup : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesCleanup, ReplacedByPointer) {
    int a = 0;
    int b = 0;
    int count1 = 0;
    int count2 = 0;
    void *seen1 = nullptr;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *v) {
        ++count1;
        seen1 = v;
    }));
    EXPECT_EQ(count1, 0);
    EXPECT_TRUE(p.setPointer("k", &b, [&](void *) { ++count2; }));
    EXPECT_EQ(count1, 1);
    EXPECT_EQ(seen1, static_cast<void *>(&a));
    EXPECT_EQ(count2, 0);
    p.reset();
    EXPECT_EQ(count1, 1);
    EXPECT_EQ(count2, 1);
}

TEST_F(PropertiesCleanup, ReplacedByOtherType) {
    int a = 0;
    int count = 0;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *) { ++count; }));
    EXPECT_EQ(count, 0);
    EXPECT_TRUE(p.setNumber("k", 4));
    EXPECT_EQ(count, 1);
    p.reset();
    EXPECT_EQ(count, 1);
}

TEST_F(PropertiesCleanup, ClearRunsCleanup) {
    int a = 0;
    int count = 0;
    void *seen = nullptr;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *v) {
        ++count;
        seen = v;
    }));
    EXPECT_EQ(count, 0);
    EXPECT_TRUE(p.clear("k"));
    EXPECT_EQ(count, 1);
    EXPECT_EQ(seen, static_cast<void *>(&a));
    EXPECT_FALSE(p.has("k"));
}

TEST_F(PropertiesCleanup, ResetRunsCleanup) {
    int a = 0;
    int count = 0;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *) { ++count; }));
    EXPECT_EQ(count, 0);
    p.reset();
    EXPECT_EQ(count, 1);
}

TEST_F(PropertiesCleanup, QuitSweepsGlobalSet) {
    int a = 0;
    std::atomic<int> count{0};
    {
        Sdlx::Properties g = Sdlx::Properties::global();
        ASSERT_TRUE(g);
        EXPECT_TRUE(g.setPointer("Sdlx.test.cleanup", &a, [&count](void *) { ++count; }));
    }
    EXPECT_EQ(count.load(), 0);
    SDL_Quit();
    EXPECT_EQ(count.load(), 1);
}

TEST_F(PropertiesCleanup, NullValueRunsAtOnce) {
    int count = 0;
    void *seen = &count;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", nullptr, [&](void *v) {
        ++count;
        seen = v;
    }));
    EXPECT_EQ(count, 1);
    EXPECT_EQ(seen, nullptr);
    EXPECT_FALSE(p.has("k"));
    p.reset();
    EXPECT_EQ(count, 1);
}

TEST_F(PropertiesCleanup, EmptyPropertiesRunsOnceAndFails) {
    int a = 0;
    int count = 0;
    void *seen = nullptr;
    Sdlx::Properties p;
    SDL_ClearError();
    EXPECT_FALSE(p.setPointer("k", &a, [&](void *v) {
        ++count;
        seen = v;
    }));
    EXPECT_EQ(count, 1);
    EXPECT_EQ(seen, static_cast<void *>(&a));
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(PropertiesCleanup, BadNameRunsOnceEach) {
    int a = 0;
    int count = 0;
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_ClearError();
    EXPECT_FALSE(p.setPointer(nullptr, &a, [&](void *) { ++count; }));
    EXPECT_EQ(count, 1);
    EXPECT_STRNE(SDL_GetError(), "");
    EXPECT_FALSE(p.setPointer("", &a, [&](void *) { ++count; }));
    EXPECT_EQ(count, 2);
    p.reset();
    EXPECT_EQ(count, 2);
}

TEST_F(PropertiesCleanup, EmptyFunctionStoresPlainPointer) {
    int a = 0;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, std::function<void(void *)>()));
    EXPECT_EQ(p.getPointer("k"), static_cast<void *>(&a));
    EXPECT_EQ(p.getType("k"), Sdlx::Properties::Type::POINTER);
}

TEST_F(PropertiesCleanup, GetPointerWhileStored) {
    int a = 0;
    int b = 0;
    int count = 0;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *) { ++count; }));
    EXPECT_EQ(p.getPointer("k"), static_cast<void *>(&a));
    EXPECT_EQ(p.getPointer("k", &b), static_cast<void *>(&a));
    EXPECT_EQ(p.getPointer("missing", &b), static_cast<void *>(&b));
    EXPECT_EQ(count, 0);
}

TEST_F(PropertiesCleanup, CapturedTokenExpiresAfterCleanup) {
    int a = 0;
    int count = 0;
    std::weak_ptr<int> weak;
    Sdlx::Properties p = Sdlx::Properties::create();
    {
        auto token = std::make_shared<int>(1);
        weak = token;
        EXPECT_TRUE(p.setPointer("k", &a, [token, &count](void *) { ++count; }));
    }
    EXPECT_FALSE(weak.expired());
    EXPECT_EQ(count, 0);
    p.reset();
    EXPECT_EQ(count, 1);
    EXPECT_TRUE(weak.expired());
}

TEST_F(PropertiesCleanup, RunsOnDestroyingThread) {
    int a = 0;
    std::thread::id cleanupThread;
    std::thread::id workerThread;
    Sdlx::Properties p = Sdlx::Properties::create();
    EXPECT_TRUE(p.setPointer("k", &a, [&](void *) { cleanupThread = std::this_thread::get_id(); }));
    std::thread worker([&workerThread, owned = std::move(p)]() mutable {
        workerThread = std::this_thread::get_id();
        owned.reset();
    });
    std::thread::id const expected = worker.get_id();
    worker.join();
    EXPECT_EQ(cleanupThread, expected);
    EXPECT_EQ(workerThread, expected);
    EXPECT_NE(cleanupThread, std::this_thread::get_id());
}

// ---- PropertiesLock: scoped locks ----

static_assert(!std::is_copy_constructible_v<Sdlx::Properties::Lock>);
static_assert(!std::is_move_constructible_v<Sdlx::Properties::Lock>);
static_assert(!std::is_constructible_v<Sdlx::Properties::Lock, Sdlx::Properties &&>);
static_assert(std::is_constructible_v<Sdlx::Properties::Lock, Sdlx::Properties const &>);

class PropertiesLock : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesLock, LocksCreatedSet) {
    Sdlx::Properties p = Sdlx::Properties::create();
    Sdlx::Properties::Lock l(p);
    EXPECT_TRUE(l);
    auto l2 = p.lock();
    EXPECT_TRUE(l2);
}

TEST_F(PropertiesLock, EmptyPropertiesFails) {
    Sdlx::Properties p;
    SDL_ClearError();
    Sdlx::Properties::Lock l(p);
    EXPECT_FALSE(l);
    EXPECT_STRNE(SDL_GetError(), "");
}

TEST_F(PropertiesLock, NestedAndRecursive) {
    Sdlx::Properties p = Sdlx::Properties::create();
    Sdlx::Properties::Lock outer(p);
    ASSERT_TRUE(outer);
    {
        Sdlx::Properties::Lock inner(p);
        EXPECT_TRUE(inner);
        EXPECT_TRUE(p.setNumber("n", 5));
        EXPECT_EQ(p.getNumber("n"), static_cast<std::int64_t>(5));
    }
    EXPECT_TRUE(outer);
    EXPECT_EQ(p.getNumber("n"), static_cast<std::int64_t>(5));
}

TEST_F(PropertiesLock, OtherThreadWaits) {
    using namespace std::chrono_literals;
    Sdlx::Properties p = Sdlx::Properties::create();
    std::optional<Sdlx::Properties::Lock> l;
    l.emplace(p);
    ASSERT_TRUE(*l);
    auto f = std::async(std::launch::async, [&] { return p.setNumber("n", 9); });
    bool const waited = f.wait_for(50ms) == std::future_status::timeout;
    l.reset();
    EXPECT_TRUE(waited);
    ASSERT_EQ(f.wait_for(std::chrono::seconds(5)), std::future_status::ready);
    EXPECT_TRUE(f.get());
    EXPECT_EQ(p.getNumber("n"), static_cast<std::int64_t>(9));
}

TEST_F(PropertiesLock, OwnerResetEndsLock) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID const id = p.get();
    std::optional<Sdlx::Properties::Lock> l;
    l.emplace(p);
    ASSERT_TRUE(*l);
    p.reset();
    EXPECT_FALSE(*l);
    l.reset();
    EXPECT_FALSE(SDL_SetNumberProperty(id, "n", 1));
}

TEST_F(PropertiesLock, MovedOwnerResetEndsLock) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID const id = p.get();
    std::optional<Sdlx::Properties::Lock> l;
    l.emplace(p);
    ASSERT_TRUE(*l);
    Sdlx::Properties q = std::move(p);
    EXPECT_TRUE(*l);
    q.reset();
    EXPECT_FALSE(*l);
    l.reset();
    EXPECT_FALSE(SDL_SetNumberProperty(id, "n", 1));
}

TEST_F(PropertiesLock, BorrowedLockSurvivesReset) {
    Sdlx::Properties o = Sdlx::Properties::create();
    SDL_PropertiesID const id = o.get();
    Sdlx::Properties b = Sdlx::Properties::borrow(id);
    std::optional<Sdlx::Properties::Lock> l;
    l.emplace(b);
    ASSERT_TRUE(*l);
    b.reset();
    EXPECT_TRUE(*l);
    l.reset();
    auto f = std::async(std::launch::async, [id] {
        bool const locked = SDL_LockProperties(id);
        if (locked) {
            SDL_UnlockProperties(id);
        }
        return locked;
    });
    ASSERT_EQ(f.wait_for(std::chrono::seconds(5)), std::future_status::ready);
    EXPECT_TRUE(f.get());
}

TEST_F(PropertiesLock, StaleSetAfterQuitIsFalse) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_Quit();
    Sdlx::Properties::Lock l(p);
    EXPECT_FALSE(l);
}

// ---- PropertiesLifetime: sets destroyed behind the handle ----

namespace {
Sdlx::Properties g_exitProperties;
} // namespace

class PropertiesLifetime : public ::testing::Test {
  protected:
    void TearDown() override { SDL_Quit(); }
};

TEST_F(PropertiesLifetime, StaleAfterQuit) {
    Sdlx::Properties p = Sdlx::Properties::create();
    SDL_PropertiesID const id = p.get();
    EXPECT_TRUE(p.setNumber("n", 1));
    SDL_Quit();
    EXPECT_TRUE(p);
    EXPECT_EQ(p.get(), id);
    EXPECT_FALSE(p.has("n"));
    EXPECT_FALSE(p.setNumber("n", 1));
    EXPECT_EQ(p.getNumber("n", 5), static_cast<std::int64_t>(5));
    EXPECT_TRUE(p.names().empty());
    Sdlx::Properties::Lock l(p);
    EXPECT_FALSE(l);
}

TEST_F(PropertiesLifetime, CreateAfterQuitGivesNewId) {
    Sdlx::Properties a = Sdlx::Properties::create();
    SDL_PropertiesID const before = a.get();
    SDL_Quit();
    Sdlx::Properties b = Sdlx::Properties::create();
    EXPECT_TRUE(b);
    EXPECT_NE(b.get(), before);
}

TEST_F(PropertiesLifetime, GlobalIdChangesAfterQuit) {
    SDL_PropertiesID const before = Sdlx::Properties::global().get();
    EXPECT_NE(before, 0u);
    SDL_Quit();
    SDL_PropertiesID const after = Sdlx::Properties::global().get();
    EXPECT_NE(after, 0u);
    EXPECT_NE(after, before);
}

TEST_F(PropertiesLifetime, BorrowedHandleOfDestroyedSet) {
    Sdlx::Properties o = Sdlx::Properties::create();
    Sdlx::Properties b = Sdlx::Properties::borrow(o.get());
    EXPECT_TRUE(b.setNumber("n", 2));
    o.reset();
    EXPECT_FALSE(b.has("n"));
    EXPECT_FALSE(b.setNumber("n", 3));
    EXPECT_FALSE(b.setString("s", "x"));
    EXPECT_EQ(b.getNumber("n", 7), static_cast<std::int64_t>(7));
    EXPECT_EQ(b.getString("s", "d"), "d");
    EXPECT_TRUE(b.names().empty());
}

TEST_F(PropertiesLifetime, SurfacePropertiesDieWithSurface) {
    SDL_Surface *s = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_RGBA32);
    ASSERT_NE(s, nullptr);
    Sdlx::Properties b = Sdlx::Properties::borrow(SDL_GetSurfaceProperties(s));
    EXPECT_TRUE(b.setNumber("n", 3));
    EXPECT_EQ(b.getNumber("n", 8), static_cast<std::int64_t>(3));
    SDL_DestroySurface(s);
    EXPECT_EQ(b.getNumber("n", 8), static_cast<std::int64_t>(8));
}

TEST_F(PropertiesLifetime, StaticPropertiesSurvivesExit) {
    g_exitProperties = Sdlx::Properties::create();
    EXPECT_TRUE(g_exitProperties);
}
