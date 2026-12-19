// Tests the conversions from std::chrono durations to the counts SDL takes (src/Durations.h).

#include "Durations.h"

#include <SDL3/SDL.h>

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <limits>
#include <utility>

using Sdlx::detail::toMilliseconds;
using Sdlx::detail::toNanoseconds;

static_assert(noexcept(toMilliseconds(std::chrono::milliseconds(), "", std::declval<std::uint32_t &>())));
static_assert(noexcept(toNanoseconds(std::chrono::nanoseconds(), "", std::declval<std::uint64_t &>())));

TEST(DurationsTest, MillisecondsInRangeAreKept) {
    std::uint32_t count = 99;
    EXPECT_TRUE(toMilliseconds(std::chrono::milliseconds(0), "duration", count));
    EXPECT_EQ(count, 0u);
    EXPECT_TRUE(toMilliseconds(std::chrono::milliseconds(250), "duration", count));
    EXPECT_EQ(count, 250u);
    EXPECT_TRUE(toMilliseconds(std::chrono::seconds(5), "duration", count));
    EXPECT_EQ(count, 5000u);
    constexpr std::uint32_t LONGEST = std::numeric_limits<std::uint32_t>::max();
    EXPECT_TRUE(toMilliseconds(std::chrono::milliseconds(LONGEST), "duration", count));
    EXPECT_EQ(count, LONGEST);
}

TEST(DurationsTest, NegativeMillisecondsFail) {
    std::uint32_t count = 99;
    SDL_ClearError();
    EXPECT_FALSE(toMilliseconds(std::chrono::milliseconds(-1), "duration", count));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'duration' is invalid");
    EXPECT_EQ(count, 99u);
    SDL_ClearError();
    EXPECT_FALSE(toMilliseconds(std::chrono::milliseconds::min(), "length", count));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'length' is invalid");
    EXPECT_EQ(count, 99u);
}

TEST(DurationsTest, OverlongMillisecondsAreShortened) {
    constexpr std::uint32_t LONGEST = std::numeric_limits<std::uint32_t>::max();
    std::uint32_t count = 0;
    SDL_SetError("unchanged");
    EXPECT_TRUE(toMilliseconds(std::chrono::milliseconds(std::int64_t{LONGEST} + 1), "duration", count));
    EXPECT_EQ(count, LONGEST);
    count = 0;
    EXPECT_TRUE(toMilliseconds(std::chrono::hours(24 * 365), "duration", count));
    EXPECT_EQ(count, LONGEST);
    count = 0;
    EXPECT_TRUE(toMilliseconds(std::chrono::milliseconds::max(), "duration", count));
    EXPECT_EQ(count, LONGEST);
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(DurationsTest, Nanoseconds) {
    std::uint64_t count = 99;
    EXPECT_TRUE(toNanoseconds(std::chrono::nanoseconds(0), "timestamp", count));
    EXPECT_EQ(count, 0u);
    EXPECT_TRUE(toNanoseconds(std::chrono::milliseconds(2), "timestamp", count));
    EXPECT_EQ(count, 2000000u);
    EXPECT_TRUE(toNanoseconds(std::chrono::nanoseconds::max(), "timestamp", count));
    EXPECT_EQ(count, static_cast<std::uint64_t>(std::chrono::nanoseconds::max().count()));
    count = 99;
    SDL_ClearError();
    EXPECT_FALSE(toNanoseconds(std::chrono::nanoseconds(-1), "timestamp", count));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'timestamp' is invalid");
    EXPECT_EQ(count, 99u);
}
