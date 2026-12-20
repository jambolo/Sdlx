// A copyable share of the lifetime kernel's hold on subsystems.

#pragma once

#include "Enums.h"

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx {

namespace detail {
struct SubsystemHoldState;
} // namespace detail

//! A hold that keeps a set of subsystems initialized.
//!
//! A Subsystem initializes the subsystems it is given, if they are not initialized yet, and keeps them initialized
//! while it exists. Objects that need a subsystem keep it initialized too (a Window keeps video initialized), and a
//! subsystem quits when the last Subsystem or object that needs it is destroyed. Without a Subsystem, video would quit
//! with the last window and initialize again with the next one. So keep a Subsystem for each subsystem the program
//! uses, for as long as it uses it: as a member of an Application, or in main (or keep a Session there instead).
//!
//! @code{.cpp}
//! Subsystem video(InitFlags::VIDEO);
//! {
//!     Window splash("Loading", 320, 200);
//! } // splash is destroyed, and video stays initialized.
//! Window window("Game", 640, 480);
//! @endcode
//!
//! Initializing a subsystem also initializes the subsystems it depends on (events for video, for example).
//!
//! Copies of a Subsystem share one hold: the subsystems stay initialized until the last copy is destroyed or reset.
//! A default-constructed or moved-from Subsystem is empty and keeps nothing initialized.
//!
//! When SDL quits (because a Session is destroyed, an Application ends or SDL_Quit is called), every Subsystem becomes
//! empty: flags returns no flags, and it quits nothing when it is destroyed.
//!
//! If the constructor fails, the Subsystem is empty; call SDL_GetError for the reason.
//!
//! @warning Calling SDL_QuitSubSystem without a matching SDL_InitSubSystem can quit a subsystem while a Subsystem keeps
//! it initialized.
//! @see SDL_InitSubSystem, SDL_QuitSubSystem
class Subsystem {
  public:
    Subsystem() noexcept = default;

    //! Initializes a set of subsystems and keeps them initialized.
    explicit Subsystem(InitFlags flags) noexcept;

    //! Copies a Subsystem; the copies keep the same subsystems initialized.
    Subsystem(Subsystem const &other) noexcept = default;

    //! Moves a Subsystem; the moved-from Subsystem is empty.
    Subsystem(Subsystem &&other) noexcept = default;

    //! Copies a Subsystem into this one.
    //!
    //! Both then share the hold of other. The subsystems this Subsystem kept before quit if nothing else keeps them
    //! initialized.
    //!
    //! @param other The Subsystem to copy
    //! @return *this.
    Subsystem &operator=(Subsystem const &other) noexcept = default;

    //! Moves a Subsystem into this one.
    //!
    //! The hold of other moves here, and other becomes empty. The subsystems this Subsystem kept before quit if nothing
    //! else keeps them initialized.
    //!
    //! @param other The Subsystem to move from
    //! @return *this.
    Subsystem &operator=(Subsystem &&other) noexcept = default;

    //! Destroys the Subsystem.
    //!
    //! Each of its subsystems quits if no other Subsystem or object keeps it initialized.
    //!
    //! @see SDL_QuitSubSystem
    ~Subsystem() = default;

    //! Returns the subsystems that the Subsystem keeps initialized.
    InitFlags flags() const noexcept;

    //! Tests whether the Subsystem keeps any subsystem initialized.
    explicit operator bool() const noexcept;

    //! Releases the subsystems and makes the Subsystem empty.
    void reset() noexcept;

    //! Swaps two Subsystems.
    void swap(Subsystem &other) noexcept;

    //! Returns which of a set of subsystems are initialized.
    static InitFlags wasInit(InitFlags flags) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_; // The share of the kernel's hold.
};

} // namespace Sdlx
