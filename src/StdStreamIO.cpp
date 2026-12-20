#include "StdStreamIO.h"

#include <cstdint>
#include <istream>
#include <limits>
#include <new>
#include <ostream>

namespace Sdlx::detail {

namespace {

// What the SDL stream points to: the standard stream it reads.
struct InputAdapter {
    std::istream &stream;
};

std::int64_t SDLCALL seekInput(void *userdata, std::int64_t offset, SDL_IOWhence whence) noexcept {
    std::istream &stream = static_cast<InputAdapter *>(userdata)->stream;
    std::ios_base::seekdir direction;
    switch (whence) {
    case SDL_IO_SEEK_SET:
        direction = std::ios_base::beg;
        break;
    case SDL_IO_SEEK_CUR:
        direction = std::ios_base::cur;
        break;
    case SDL_IO_SEEK_END:
        direction = std::ios_base::end;
        break;
    default:
        SDL_SetError("Unknown value for 'whence'");
        return -1;
    }
    try {
        if (stream.bad()) {
            SDL_SetError("The stream is in an error state");
            return -1;
        }
        // A read that reached the end set eofbit and failbit, which would make the seek fail.
        stream.clear();
        stream.seekg(static_cast<std::streamoff>(offset), direction);
        std::streampos const position = stream.tellg();
        if (stream.fail() || position == std::streampos(-1)) {
            stream.clear();
            SDL_SetError("The stream cannot seek there");
            return -1;
        }
        return static_cast<std::int64_t>(static_cast<std::streamoff>(position));
    } catch (...) {
        SDL_SetError("The stream threw an exception");
        return -1;
    }
}

std::size_t SDLCALL readInput(void *userdata, void *buffer, std::size_t size, SDL_IOStatus *status) noexcept {
    std::istream &stream = static_cast<InputAdapter *>(userdata)->stream;
    if (size == 0) {
        return 0;
    }
    std::streamsize constexpr MAX_COUNT = std::numeric_limits<std::streamsize>::max();
    std::streamsize const wanted =
        size > static_cast<std::size_t>(MAX_COUNT) ? MAX_COUNT : static_cast<std::streamsize>(size);
    try {
        stream.read(static_cast<char *>(buffer), wanted);
    } catch (...) {
        // The stream's exception mask made it throw. What it read before that is still counted.
        *status = SDL_IO_STATUS_ERROR;
        SDL_SetError("The stream threw an exception");
        return static_cast<std::size_t>(stream.gcount());
    }
    std::size_t const count = static_cast<std::size_t>(stream.gcount());
    if (count < size) {
        if (stream.eof() && !stream.bad()) {
            *status = SDL_IO_STATUS_EOF;
        } else {
            *status = SDL_IO_STATUS_ERROR;
            SDL_SetError("Failed to read from the stream");
        }
    }
    return count;
}

bool SDLCALL closeInput(void *userdata) noexcept {
    delete static_cast<InputAdapter *>(userdata);
    return true;
}

} // namespace

//! @details The SDL stream reads and seeks through the standard stream, from its current position, and doesn't own it.
//! The standard stream must be seekable (a file or string stream is), because SDL's loaders seek, and it must outlive
//! the handle. Closing the handle leaves the standard stream open, positioned after what SDL read. A failure of the
//! standard stream is reported to SDL as an error; the standard stream's own state bits are changed only by the reads
//! and seeks it is asked to do, and a seek clears them first.
//!
//! @param stream The standard stream
//! @return The handle, empty on failure; call SDL_GetError for the reason.
IOHandle openInput(std::istream &stream) noexcept {
    auto *adapter = new (std::nothrow) InputAdapter{stream};
    if (adapter == nullptr) {
        SDL_OutOfMemory();
        return nullptr;
    }
    SDL_IOStreamInterface iface;
    SDL_INIT_INTERFACE(&iface);
    iface.seek = seekInput;
    iface.read = readInput;
    iface.close = closeInput;
    SDL_IOStream *io = SDL_OpenIO(&iface, adapter);
    if (io == nullptr) {
        delete adapter;
        return nullptr;
    }
    return IOHandle(io);
}

//! @details The stream is read-write, on memory that grows as it is written. Use it to collect what an SDL function
//! saves, then copy that to a standard stream with drainCollector.
//!
//! @return The handle, empty on failure; call SDL_GetError for the reason.
IOHandle openCollector() noexcept { return IOHandle(SDL_IOFromDynamicMem()); }

//! @details Everything the collector holds is written to the standard stream, at its current position. The collector
//! keeps its contents and stays open.
//!
//! @param collector A stream from openCollector
//! @param destination The standard stream
//! @return true if all of it was written; otherwise false, and SDL_GetError gives the reason.
bool drainCollector(SDL_IOStream *collector, std::ostream &destination) noexcept {
    std::int64_t const size = SDL_GetIOSize(collector);
    void const *data =
        SDL_GetPointerProperty(SDL_GetIOProperties(collector), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, nullptr);
    if (size < 0 || (size > 0 && data == nullptr)) {
        SDL_SetError("Failed to get the saved data");
        return false;
    }
    try {
        destination.write(static_cast<char const *>(data), static_cast<std::streamsize>(size));
        if (!destination.good()) {
            SDL_SetError("Failed to write to the stream");
            return false;
        }
    } catch (...) {
        SDL_SetError("The stream threw an exception");
        return false;
    }
    return true;
}

} // namespace Sdlx::detail
