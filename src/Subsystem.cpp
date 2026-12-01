#include "Subsystem.h"

#include "Lifetime.h"

namespace Sdlx
{

//! @details If any subsystem fails to initialize the Subsystem is empty and the reason stays in SDL_GetError.
//!
//! @param	flags	The subsystem flags (AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA). 0 gives an
//!                 empty Subsystem; any other bit gives an empty Subsystem and an invalid-parameter error.
//! @see SDL_InitSubSystem
Subsystem::Subsystem(SDL_InitFlags flags) noexcept : hold_(detail::SubsystemHold(flags))
{
}

//! @return The flags, or 0 if it is empty or from an earlier session.
SDL_InitFlags Subsystem::flags() const noexcept
{
    return detail::heldFlags(hold_);
}

//! @return true if flags() is not 0.
Subsystem::operator bool() const noexcept
{
    return flags() != 0;
}

//! @details A subsystem quits when the last hold on it goes.
//! @see SDL_QuitSubSystem
void Subsystem::reset() noexcept
{
    hold_.reset();
}

//! @param	other	The Subsystem to exchange with.
void Subsystem::swap(Subsystem &other) noexcept
{
    hold_.swap(other.hold_);
}

//! @param	flags	The subsystem flags to test; 0 tests all.
//! @return The subset of flags that is initialized.
//! @see SDL_WasInit
SDL_InitFlags Subsystem::wasInit(SDL_InitFlags flags) noexcept
{
    return SDL_WasInit(flags);
}

} // namespace Sdlx
