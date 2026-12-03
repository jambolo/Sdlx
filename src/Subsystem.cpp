#include "Subsystem.h"

#include "Lifetime.h"

namespace Sdlx {

//! @details The subsystems that are not initialized yet are initialized, together with the subsystems they depend on.
//! They stay initialized until the Subsystem and its copies are destroyed or reset, or until SDL quits.
//!
//! On failure, the Subsystem is empty, and the subsystems that this call initialized quit again; call SDL_GetError for
//! the reason.
//!
//! @param flags The subsystem flags (SDL_INIT_AUDIO, SDL_INIT_VIDEO, SDL_INIT_JOYSTICK, SDL_INIT_HAPTIC,
//!                 SDL_INIT_GAMEPAD, SDL_INIT_EVENTS, SDL_INIT_SENSOR, SDL_INIT_CAMERA). 0 gives an empty Subsystem;
//!                 any other bit gives an empty Subsystem and an invalid-parameter error.
//! @see SDL_InitSubSystem
Subsystem::Subsystem(SDL_InitFlags flags) noexcept : hold_(detail::SubsystemHold(flags)) {}

//! @details They are the flags given to the constructor; the subsystems they depend on are not included.
//! @return The flags, or 0 if the Subsystem is empty, including after SDL has quit.
SDL_InitFlags Subsystem::flags() const noexcept { return detail::heldFlags(hold_); }

//! @details It is false if the Subsystem is default-constructed, moved from, reset or failed to construct, or if SDL
//! has quit since it was made.
//! @return true if flags() is not 0.
Subsystem::operator bool() const noexcept { return flags() != 0; }

//! @details Each of its subsystems quits if no other Subsystem or object keeps it initialized.
//! @see SDL_QuitSubSystem
void Subsystem::reset() noexcept { hold_.reset(); }

//! @details It quits and initializes nothing.
//! @param other The Subsystem to swap with
void Subsystem::swap(Subsystem &other) noexcept { hold_.swap(other.hold_); }

//! @details It can be called at any time; it initializes nothing.
//! @param flags The subsystem flags to test; 0 tests all
//! @return The subset of flags that is initialized.
//! @see SDL_WasInit
SDL_InitFlags Subsystem::wasInit(SDL_InitFlags flags) noexcept { return SDL_WasInit(flags); }

} // namespace Sdlx
