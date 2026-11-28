#include "Subsystem.h"

#include "Lifetime.h"

namespace Sdlx
{

Subsystem::Subsystem(SDL_InitFlags flags) noexcept : hold_(detail::SubsystemHold(flags))
{
}

SDL_InitFlags Subsystem::flags() const noexcept
{
    return detail::heldFlags(hold_);
}

Subsystem::operator bool() const noexcept
{
    return flags() != 0;
}

void Subsystem::reset() noexcept
{
    hold_.reset();
}

void Subsystem::swap(Subsystem &other) noexcept
{
    hold_.swap(other.hold_);
}

SDL_InitFlags Subsystem::wasInit(SDL_InitFlags flags) noexcept
{
    return SDL_WasInit(flags);
}

} // namespace Sdlx
