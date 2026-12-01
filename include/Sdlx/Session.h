// The scope of a program's use of Sdlx, with app metadata and main-thread helpers.

#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <string>

namespace Sdlx
{

//! The scope of a program's use of Sdlx: everything quits when it is destroyed.
//!
//! Construct it on the main thread, early in main, and keep it for the whole application. The destructor calls
//! SDL_Quit, after which every Sdlx object of that session reads as empty (Subsystems quit nothing). Ending any Session
//! ends the session for everything, including other Session objects, which then read as empty. Holding a Session at
//! application scope keeps the subsystems it initialized up, which matters because objects that need a subsystem hold
//! it, and a subsystem otherwise quits with its last hold (video with the last window). A program whose main loop is
//! run for it uses an Application instead, and holds no Session.
//!
//! @warning A raw SDL_Quit skips the pending pre-destroy steps of the Sdlx objects. Using a Session from several
//! threads needs outside synchronization.
class Session
{
  public:
    //! Begins a session, initializing the given subsystems.
    explicit Session(SDL_InitFlags flags = 0) noexcept;

    //! A Session cannot be copied.
    Session(Session const &) = delete;

    //! A Session cannot be copy-assigned.
    //!
    //! @return *this.
    Session &operator=(Session const &) = delete;

    //! A Session cannot be moved.
    Session(Session &&) = delete;

    //! A Session cannot be move-assigned.
    //!
    //! @return *this.
    Session &operator=(Session &&) = delete;

    //! Ends the session it began, if it is still current.
    ~Session();

    //! Tells whether this Session began a session that is still current.
    explicit operator bool() const noexcept;

    //! Sets the app name, version and identifier metadata.
    static bool setAppMetadata(char const *name, char const *version, char const *identifier) noexcept;

    //! Sets one app metadata property.
    static bool setAppMetadataProperty(char const *name, char const *value) noexcept;

    //! Reads one app metadata property.
    static std::string getAppMetadataProperty(char const *name) noexcept;

    //! Tells whether the calling thread is the main thread.
    static bool isMainThread() noexcept;

    //! Runs a callable on the main thread (the thread that initialized video or events).
    static bool runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept;

  private:
    std::uint64_t session_ = 0; // The session SDL_Init was called in; 0 if the Session is empty.
};

} // namespace Sdlx
