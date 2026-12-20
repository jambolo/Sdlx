#include "Subsystem.h"

#include "Lifetime.h"

namespace Sdlx {

//! @details The subsystems that are not initialized yet are initialized, together with the subsystems they depend on.
//! They stay initialized until the Subsystem and its copies are destroyed or reset, or until SDL quits.
//!
//! On failure, the Subsystem is empty, and the subsystems that this call initialized quit again; call SDL_GetError for
//! the reason.
//!
//! @param flags The subsystem flags (InitFlags::AUDIO, InitFlags::VIDEO, InitFlags::JOYSTICK, InitFlags::HAPTIC,
//!                 InitFlags::GAMEPAD, InitFlags::EVENTS, InitFlags::SENSOR, InitFlags::CAMERA). No flags gives an
//!                 empty Subsystem; any other bit gives an empty Subsystem and an invalid-parameter error.
//! @see SDL_InitSubSystem
Subsystem::Subsystem(InitFlags flags) noexcept : hold_(detail::SubsystemHold(static_cast<SDL_InitFlags>(flags))) {}

//! @details They are the flags given to the constructor; the subsystems they depend on are not included.
//! @return The flags, or no flags if the Subsystem is empty, including after SDL has quit.
InitFlags Subsystem::flags() const noexcept { return static_cast<InitFlags>(detail::heldFlags(hold_)); }

//! @details It is false if the Subsystem is default-constructed, moved from, reset or failed to construct, or if SDL
//! has quit since it was made.
//! @return true if flags() returns any flag.
Subsystem::operator bool() const noexcept { return flags() != InitFlags{}; }

//! @details Each of its subsystems quits if no other Subsystem or object keeps it initialized.
//! @see SDL_QuitSubSystem
void Subsystem::reset() noexcept { hold_.reset(); }

//! @details It quits and initializes nothing.
//! @param other The Subsystem to swap with
void Subsystem::swap(Subsystem &other) noexcept { hold_.swap(other.hold_); }

//! @details It can be called at any time; it initializes nothing.
//! @param flags The subsystem flags to test; no flags tests all
//! @return The subset of flags that is initialized.
//! @see SDL_WasInit
InitFlags Subsystem::wasInit(InitFlags flags) noexcept {
    return static_cast<InitFlags>(SDL_WasInit(static_cast<SDL_InitFlags>(flags)));
}

} // namespace Sdlx
