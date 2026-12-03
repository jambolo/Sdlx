// A guard that saves the error string and restores it when it ends.
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace Sdlx {

//! A scoped save of the error string.
//!
//! An ErrorSaver copies the error string (the one SDL_GetError returns) when it is created, and sets it back when it is
//! destroyed. Cleanup code that runs after a failure uses it, so that the caller still gets the reason for the failure
//! and not an error that the cleanup set:
//!
//! @code{.cpp}
//! bool const ok = loadLevel(renderer);
//! if (!ok)
//! {
//!     ErrorSaver saver;
//!     unloadLevel(); // May set an error of its own.
//! } // saver puts back the error from loadLevel.
//! return ok;
//! @endcode
//!
//! An ErrorSaver can be moved but not copied. A moved-from ErrorSaver is empty and restores nothing, and so is one that
//! was reset or released. An ErrorSaver can be used at any time, also when SDL is not initialized.
//!
//! @warning    The error string belongs to the calling thread, so an ErrorSaver must end on the thread that made it.
//! @note       Keep the ErrorSaver in a named variable. A temporary ErrorSaver ends at the end of its statement.
//! @see SDL_GetError, SDL_SetError
class ErrorSaver {
  public:
    //! Saves the current error string.
    //!
    //! @see SDL_GetError
    ErrorSaver() noexcept;

    ErrorSaver(ErrorSaver const &) = delete;

    //! Not allowed: an ErrorSaver can be moved but not copied.
    //!
    //! @return *this.
    ErrorSaver &operator=(ErrorSaver const &) = delete;

    //! Moves an ErrorSaver.
    ErrorSaver(ErrorSaver &&other) noexcept;

    //! Restores this ErrorSaver's error, then moves another ErrorSaver into this one.
    //!
    //! @see SDL_SetError
    ErrorSaver &operator=(ErrorSaver &&other) noexcept;

    //! Destroys the ErrorSaver and restores the saved error.
    //!
    //! @see SDL_SetError
    ~ErrorSaver();

    //! Tests whether the ErrorSaver has an error to restore.
    //!
    //! An ErrorSaver is empty if it was moved from, reset or released, or if its constructor ran out of memory.
    //!
    //! @return true if the ErrorSaver has an error to restore.
    explicit operator bool() const noexcept { return active_; }

    //! Returns the saved error string.
    //!
    //! The copy stays available after reset and release. It is an empty string after the ErrorSaver is moved from, or
    //! if its constructor ran out of memory.
    //!
    //! @return The saved copy of the error string.
    std::string const &saved() const noexcept { return saved_; }

    //! Restores the saved error and makes the ErrorSaver empty.
    //!
    //! @see SDL_SetError
    void reset() noexcept;

    //! Makes the ErrorSaver empty without restoring the saved error.
    void release() noexcept;

  private:
    std::string saved_;   // The copy of the error string.
    bool active_ = false; // True if there is a saved error to restore.
};

} // namespace Sdlx
