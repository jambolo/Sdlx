// Internal header, shared by the sources that pass a std::istream or std::ostream to SDL: the only place the library
// touches SDL_IOStream. It opens an SDL stream on a standard stream, for the SDL functions that take only an
// SDL_IOStream.

#pragma once

#include <SDL3/SDL.h>

#include <iosfwd>
#include <memory>

namespace Sdlx::detail {

//! Closes an SDL_IOStream.
struct IOCloser {
    //! Closes the stream, ignoring the result.
    //!
    //! @param stream The stream to close
    void operator()(SDL_IOStream *stream) const noexcept { SDL_CloseIO(stream); }
};

//! An SDL_IOStream that is closed when the handle is destroyed.
using IOHandle = std::unique_ptr<SDL_IOStream, IOCloser>;

//! Opens a read-only SDL stream on a standard input stream.
//!
//! The SDL stream reads and seeks through the standard stream, from its current position, and doesn't own it. The
//! standard stream must be seekable (a file or string stream is), because SDL's loaders seek. The standard stream
//! outlives the handle. Closing the handle leaves the standard stream open, positioned after what SDL read. A failure
//! of the standard stream is reported to SDL as an error; the standard stream's own state bits are changed only by the
//! reads and seeks it is asked to do, and a seek clears them first.
//!
//! @param stream The standard stream
//! @return The handle, empty on failure; call SDL_GetError for the reason.
IOHandle openInput(std::istream &stream) noexcept;

//! Opens a read-write SDL stream on memory that grows as it is written, to collect what SDL saves.
//!
//! @return The handle, empty on failure; call SDL_GetError for the reason.
//! @see drainCollector
IOHandle openCollector() noexcept;

//! Writes everything that a collector holds to a standard output stream, at its current position.
//!
//! @param collector A stream from openCollector
//! @param destination The standard stream
//! @return true if all of it was written; otherwise false, and SDL_GetError gives the reason.
bool drainCollector(SDL_IOStream *collector, std::ostream &destination) noexcept;

} // namespace Sdlx::detail
