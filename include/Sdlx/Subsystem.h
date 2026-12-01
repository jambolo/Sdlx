// A copyable share of the lifetime kernel's hold on subsystems.

#pragma once

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx {

namespace detail {
struct SubsystemHoldState;
} // namespace detail

//! A copyable share of Sdlx's hold on a set of subsystems.
//!
//! Copies share the hold. The subsystems stay up until the last copy (or any other Sdlx hold on them) goes, or until
//! SDL_Quit. A Subsystem made before SDL_Quit is from an earlier session: it reads as empty and quits nothing when it
//! goes. Keep a Subsystem or Session at application scope: objects that need a subsystem hold it, and a subsystem quits
//! with its last hold (for example, video quits with the last window). SDL_INIT_VIDEO and the like also bring up the
//! subsystems they depend on (events).
//!
//! @warning An unbalanced SDL_QuitSubSystem in application code can take a subsystem down under a live Subsystem.
class Subsystem {
  public:
    //! Makes an empty Subsystem.
    //!
    //! It initializes nothing.
    Subsystem() noexcept = default;

    //! Takes a share of each subsystem in flags, initializing those not yet initialized.
    explicit Subsystem(SDL_InitFlags flags) noexcept;

    //! Copies a Subsystem; both share the same hold.
    //!
    //! @param other The Subsystem to copy.
    Subsystem(Subsystem const &other) noexcept = default;

    //! Moves a Subsystem; the source is left empty.
    //!
    //! @param other The Subsystem to move from.
    Subsystem(Subsystem &&other) noexcept = default;

    //! Copy-assigns a Subsystem; both share the same hold.
    //!
    //! @param other The Subsystem to copy.
    //! @return *this.
    Subsystem &operator=(Subsystem const &other) noexcept = default;

    //! Move-assigns a Subsystem; the source is left empty.
    //!
    //! @param other The Subsystem to move from.
    //! @return *this.
    Subsystem &operator=(Subsystem &&other) noexcept = default;

    //! Lets go of this share of the hold.
    //!
    //! A subsystem quits when the last hold on it goes.
    //!
    //! @see SDL_QuitSubSystem
    ~Subsystem() = default;

    //! Returns the subsystem flags this Subsystem keeps up.
    SDL_InitFlags flags() const noexcept;

    //! Tells whether this Subsystem keeps any subsystem up.
    explicit operator bool() const noexcept;

    //! Lets go of the share and leaves the Subsystem empty.
    void reset() noexcept;

    //! Exchanges two Subsystems.
    void swap(Subsystem &other) noexcept;

    //! Tells which of the given subsystems are initialized.
    static SDL_InitFlags wasInit(SDL_InitFlags flags) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_; // The share of the kernel's hold.
};

} // namespace Sdlx
