// A guard that saves the error string and restores it when it ends.
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace Sdlx {

//! A guard that copies the error string when it is made and restores it when it ends.
//!
//! Cleanup code uses it so that it cannot clobber the error string. An ErrorSaver can be moved but not copied. It needs
//! no session: the error string is plain thread-local data, and restoring it after SDL_Quit is the point.
//!
//! @warning    The error string is thread-local, so an ErrorSaver must end on the thread that made it.
//! @see SDL_GetError, SDL_SetError
class ErrorSaver {
  public:
    //! Copies the current error string and becomes active.
    //!
    //! @see SDL_GetError
    ErrorSaver() noexcept;

    //! Not allowed: an ErrorSaver can be moved but not copied.
    ErrorSaver(ErrorSaver const &) = delete;

    //! Not allowed: an ErrorSaver can be moved but not copied.
    ErrorSaver &operator=(ErrorSaver const &) = delete;

    //! Takes the saved error from another ErrorSaver, which becomes empty.
    ErrorSaver(ErrorSaver &&other) noexcept;

    //! Restores this ErrorSaver's error, then takes the saved error from another ErrorSaver.
    //!
    //! @see SDL_SetError
    ErrorSaver &operator=(ErrorSaver &&other) noexcept;

    //! Restores the saved error, if active.
    //!
    //! @see SDL_SetError
    ~ErrorSaver();

    //! Returns true if the ErrorSaver is active, meaning it still holds an error to restore.
    //!
    //! @return True if the ErrorSaver is active.
    explicit operator bool() const noexcept { return active_; }

    //! Returns the saved error string.
    //!
    //! @return The copy of the error string.
    std::string const &saved() const noexcept { return saved_; }

    //! Restores the saved error and becomes empty.
    //!
    //! @see SDL_SetError
    void reset() noexcept;

    //! Becomes empty without restoring the saved error.
    void release() noexcept;

  private:
    std::string saved_;   // The copy of the error string.
    bool active_ = false; // True if there is a saved error to restore.
};

} // namespace Sdlx
