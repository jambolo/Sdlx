// A guard that saves the SDL error string and restores it when it ends.
#pragma once

#include <SDL3/SDL.h>

#include <string>

namespace Sdlx
{

//! A guard that copies SDL_GetError() when it is made and restores it when it ends, so cleanup code cannot clobber
//! the error string. An ErrorSaver can be moved but not copied. It needs no SDL session: the error string is plain
//! thread-local data, and restoring it after SDL_Quit is the point.
//!
//! @warning    The error string is thread-local, so an ErrorSaver must end on the thread that made it.
class ErrorSaver
{
  public:
    //! Copies the current error string and becomes active. On out of memory it becomes empty and leaves the error
    //! untouched.
    ErrorSaver() noexcept;

    //! An ErrorSaver cannot be copied.
    ErrorSaver(ErrorSaver const &) = delete;

    //! An ErrorSaver cannot be copied.
    ErrorSaver &operator=(ErrorSaver const &) = delete;

    //! Takes the saved error from another ErrorSaver, which becomes empty.
    //!
    //! @param	other	The ErrorSaver to take from
    ErrorSaver(ErrorSaver &&other) noexcept;

    //! Restores this ErrorSaver's error, then takes the saved error from another ErrorSaver, which becomes empty.
    //!
    //! @param	other	The ErrorSaver to take from
    //! @return	This ErrorSaver
    ErrorSaver &operator=(ErrorSaver &&other) noexcept;

    //! Restores the saved error, if active.
    ~ErrorSaver();

    //! Returns true if the ErrorSaver is active, meaning it still holds an error to restore.
    explicit operator bool() const noexcept { return active_; }

    //! Returns the saved error string.
    //!
    //! @return	The copy of the error string
    std::string const &saved() const noexcept { return saved_; }

    //! Restores the saved error and becomes empty. It does nothing if the ErrorSaver is empty.
    void reset() noexcept;

    //! Becomes empty without restoring the saved error.
    void release() noexcept;

  private:
    std::string saved_;   //!< The copy of the error string.
    bool active_ = false; //!< True if there is a saved error to restore.
};

} // namespace Sdlx
