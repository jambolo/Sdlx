// Internal header, shared by the sources that pass a std::istream or std::ostream to SDL: the only place the library
// touches SDL_IOStream. It opens an SDL stream on a standard stream, for the SDL functions that take only an
// SDL_IOStream.

#pragma once

#include <SDL3/SDL.h>

#include <iosfwd>
#include <memory>

namespace Sdlx::detail {

//! The deleter of an IOHandle.
//!
//! It closes the SDL_IOStream that the handle holds.
//!
//! @see SDL_CloseIO
struct IOCloser {
    //! Closes a stream.
    //!
    //! The result of closing is ignored.
    //!
    //! @param stream The stream to close
    //! @see SDL_CloseIO
    void operator()(SDL_IOStream *stream) const noexcept { SDL_CloseIO(stream); }
};

//! An SDL_IOStream that is closed when the handle is destroyed.
//!
//! The handle is move-only, and an empty handle holds no stream. get returns the stream, for the SDL functions that
//! take an SDL_IOStream.
//!
//! @see SDL_IOStream, SDL_CloseIO
using IOHandle = std::unique_ptr<SDL_IOStream, IOCloser>;

//! Opens a read-only SDL stream on a standard input stream.
//!
//! @see SDL_OpenIO
IOHandle openInput(std::istream &stream) noexcept;

//! Opens an SDL stream that collects what is written to it.
//!
//! @see SDL_IOFromDynamicMem
IOHandle openCollector() noexcept;

//! Writes what a collector holds to a standard output stream.
//!
//! @see SDL_GetIOSize, SDL_GetIOProperties
bool drainCollector(SDL_IOStream *collector, std::ostream &destination) noexcept;

} // namespace Sdlx::detail
