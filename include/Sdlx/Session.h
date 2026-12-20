// The scope of a program's use of Sdlx, with app metadata and main-thread helpers.

#pragma once

#include "Enums.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <string>

namespace Sdlx {

//! The scope of a program's use of Sdlx.
//!
//! A program that runs its own main loop constructs a Session on the main thread, early in main, and keeps it for as
//! long as it uses Sdlx. The Session initializes the subsystems it is given, and they stay initialized until it is
//! destroyed. When it is destroyed, SDL quits: every subsystem quits, and every Sdlx object becomes empty: get returns
//! nullptr and its functions fail. A Subsystem becomes empty too, and quits nothing when it is destroyed.
//!
//! @code{.cpp}
//! int main(int, char *[])
//! {
//!     Session session(InitFlags::VIDEO); // Video stays initialized until session is destroyed.
//!     Window window("Hello", 640, 480);
//!     eventLoop();
//!     return 0;
//! } // window is destroyed first, then session quits SDL.
//! @endcode
//!
//! Without a Session or a Subsystem, a subsystem quits when the last object that needs it is destroyed (video with the
//! last window), and initializes again with the next one. A program whose main loop is run for it uses an Application
//! instead, which takes the place of a Session, and keeps no Session.
//!
//! A Session can be neither copied nor moved. Destroying any Session quits SDL for the whole program: other Session
//! objects then test false, and do nothing when they are destroyed.
//!
//! If the constructor fails, the Session is empty; call SDL_GetError for the reason.
//!
//! @warning Do not call SDL_Quit directly. Destroying a Session also releases resources that a direct SDL_Quit leaks,
//! such as the windows claimed by a GPUDevice. Using a Session from several threads needs outside synchronization.
//! @see SDL_Init, SDL_Quit
class Session {
  public:
    //! Initializes SDL and a set of subsystems.
    explicit Session(InitFlags flags = {}) noexcept;

    Session(Session const &) = delete;

    //! Not allowed: a Session cannot be copied.
    //!
    //! @return *this.
    Session &operator=(Session const &) = delete;

    Session(Session &&) = delete;

    //! Not allowed: a Session cannot be moved.
    //!
    //! @return *this.
    Session &operator=(Session &&) = delete;

    //! Destroys the Session and quits SDL.
    ~Session();

    //! Tests whether the Session is active.
    explicit operator bool() const noexcept;

    //! Sets the app name, version and identifier.
    static bool setAppMetadata(char const *name, char const *version, char const *identifier) noexcept;

    //! Sets one app metadata property.
    static bool setAppMetadataProperty(char const *name, char const *value) noexcept;

    //! Returns one app metadata property.
    static std::string getAppMetadataProperty(char const *name) noexcept;

    //! Tests whether the calling thread is the main thread.
    static bool isMainThread() noexcept;

    //! Runs a function on the main thread.
    static bool runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept;

  private:
    std::uint64_t session_ = 0; // The session SDL_Init was called in; 0 if the Session is empty.
};

} // namespace Sdlx
