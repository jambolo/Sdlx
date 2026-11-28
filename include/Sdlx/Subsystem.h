// A copyable share of the lifetime kernel's hold on SDL subsystems.

#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

namespace detail
{
struct SubsystemHoldState;
} // namespace detail

//! A copyable share of Sdlx's hold on a set of SDL subsystems.
//
//! Copies share the hold. The subsystems stay up until the last copy (or any other kernel hold on them) goes, or until
//! SDL_Quit. A Subsystem made before SDL_Quit is from an earlier session: it reads as empty and quits nothing when it
//! goes. Keep a Subsystem or Session at application scope: wrappers that need a subsystem hold it, and a subsystem
//! quits with its last hold (for example, video quits with the last window). SDL_INIT_VIDEO and the like also bring up
//! the subsystems SDL makes them depend on (events).
//!
//! @warning An unbalanced SDL_QuitSubSystem in application code can take a subsystem down under a live Subsystem.
class Subsystem
{
  public:
    //! Makes an empty Subsystem. It makes no SDL call.
    Subsystem() noexcept = default;

    //! Takes a share of each subsystem in flags, initializing those not yet initialized.
    //! If any subsystem fails to initialize the Subsystem is empty and the reason stays in SDL_GetError.
    //!
    //! @param	flags	The subsystem flags (AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA). 0 gives an
    //!                 empty Subsystem; any other bit gives an empty Subsystem and an invalid-parameter error.
    explicit Subsystem(SDL_InitFlags flags) noexcept;

    //! Copies a Subsystem; both share the same hold.
    //!
    //! @param	other	The Subsystem to copy.
    Subsystem(Subsystem const &other) noexcept = default;

    //! Moves a Subsystem; the source is left empty.
    //!
    //! @param	other	The Subsystem to move from.
    Subsystem(Subsystem &&other) noexcept = default;

    //! Copy-assigns a Subsystem; both share the same hold.
    //!
    //! @param	other	The Subsystem to copy.
    //! @return *this.
    Subsystem &operator=(Subsystem const &other) noexcept = default;

    //! Move-assigns a Subsystem; the source is left empty.
    //!
    //! @param	other	The Subsystem to move from.
    //! @return *this.
    Subsystem &operator=(Subsystem &&other) noexcept = default;

    //! Lets go of this share of the hold.
    ~Subsystem() = default;

    //! Returns the subsystem flags this Subsystem keeps up.
    //!
    //! @return The flags, or 0 if it is empty or from an earlier session.
    SDL_InitFlags flags() const noexcept;

    //! Tells whether this Subsystem keeps any subsystem up.
    //!
    //! @return true if flags() is not 0.
    explicit operator bool() const noexcept;

    //! Lets go of the share and leaves the Subsystem empty.
    void reset() noexcept;

    //! Exchanges two Subsystems.
    //!
    //! @param	other	The Subsystem to exchange with.
    void swap(Subsystem &other) noexcept;

    //! Tells which of the given subsystems are initialized (SDL_WasInit).
    //!
    //! @param	flags	The subsystem flags to test; 0 tests all.
    //! @return The subset of flags that is initialized.
    static SDL_InitFlags wasInit(SDL_InitFlags flags) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< The share of the kernel's hold.
};

} // namespace Sdlx
