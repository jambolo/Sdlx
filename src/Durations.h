// Conversions from std::chrono durations to the unsigned counts SDL takes.
//
// This header is private: it is not installed, and no public header includes it.

#pragma once

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <limits>

namespace Sdlx::detail {

//! Converts a duration to the count of milliseconds SDL takes.
//!
//! A duration too long for the count gives the largest count.
//!
//! @param duration The duration.
//! @param name The name of the parameter, for the error.
//! @param count Receives the count. It is unchanged on failure.
//! @return true on success; false if the duration is negative (SDL_InvalidParamError was called).
inline bool toMilliseconds(std::chrono::milliseconds duration, char const *name, std::uint32_t &count) noexcept {
    if (duration < std::chrono::milliseconds::zero()) {
        return SDL_InvalidParamError(name);
    }
    constexpr std::uint32_t LONGEST = std::numeric_limits<std::uint32_t>::max();
    count = duration.count() > static_cast<std::chrono::milliseconds::rep>(LONGEST)
                ? LONGEST
                : static_cast<std::uint32_t>(duration.count());
    return true;
}

//! Converts a time to the count of nanoseconds SDL takes.
//!
//! @param time The time.
//! @param name The name of the parameter, for the error.
//! @param count Receives the count. It is unchanged on failure.
//! @return true on success; false if the time is negative (SDL_InvalidParamError was called).
inline bool toNanoseconds(std::chrono::nanoseconds time, char const *name, std::uint64_t &count) noexcept {
    if (time < std::chrono::nanoseconds::zero()) {
        return SDL_InvalidParamError(name);
    }
    count = static_cast<std::uint64_t>(time.count());
    return true;
}

} // namespace Sdlx::detail
