// A wrapper of an SDL I/O stream, and a base class for custom streams.

#pragma once

#include "Memory.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <cstddef>
#include <memory>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
} // namespace detail

//! The operations of a custom I/O stream. Subclass it, override what the stream supports, and open it with
//! IOStream::open.
//!
//! SDL calls these functions on the thread that calls the IOStream function. An exception that escapes one
//! terminates the program. close is called once, when SDL closes the stream; then SDL deletes the object.
//! Every default behaves exactly as SDL does when the operation is not provided.
//!
//! @warning    A function that throws terminates the program. Catch inside it.
class IOStreamInterface
{
  public:
    //! Creates the interface.
    IOStreamInterface() = default;

    //! An IOStreamInterface cannot be copied.
    IOStreamInterface(IOStreamInterface const &) = delete;

    //! An IOStreamInterface cannot be copy-assigned.
    IOStreamInterface &operator=(IOStreamInterface const &) = delete;

    //! Destroys the interface. It is pure, so the class is abstract.
    virtual ~IOStreamInterface() = 0;

    //! Returns the total size of the stream.
    virtual Sint64 size();

    //! Seeks in the stream.
    virtual Sint64 seek(Sint64 offset, SDL_IOWhence whence);

    //! Reads from the stream.
    virtual std::size_t read(void *buffer, std::size_t size, SDL_IOStatus &status);

    //! Writes to the stream.
    virtual std::size_t write(void const *data, std::size_t size, SDL_IOStatus &status);

    //! Flushes written data.
    virtual bool flush(SDL_IOStatus &status);

    //! Releases what the stream holds.
    virtual bool close();
};

//! A wrapper for an SDL_IOStream: an owner, a borrowed handle, or empty.
//!
//! An empty IOStream (default-constructed, moved-from, reset, closed, or a failed factory) refers to no stream. An
//! owner refers to a stream and closes it with SDL_CloseIO when it is destroyed, reset, move-assigned or close()d.
//! A borrowed handle (see borrow) observes a stream it never closes.
//!
//! Streams survive SDL_Quit.
//!
//! The functions that take a stream by reference (IOStream &) leave it open. The ones that take it by rvalue
//! reference (IOStream &&) close it afterwards, even on failure; a borrowed stream is left open.
//!
//! No exception crosses the API: a failed factory gives an empty IOStream, and the other functions return SDL's
//! bool or sentinel; the reason is in SDL_GetError.
//!
//! @warning    Use a stream from one thread at a time.
class IOStream
{
  public:
    //! Takes ownership of a stream.
    explicit IOStream(SDL_IOStream *stream = nullptr) noexcept;

    //! Opens a file.
    [[nodiscard]] static IOStream fromFile(char const *file, char const *mode) noexcept;

    //! Opens a read-write stream on memory.
    [[nodiscard]] static IOStream fromMemory(void *memory, std::size_t size) noexcept;

    //! Opens a read-only stream on memory.
    [[nodiscard]] static IOStream fromConstMemory(void const *memory, std::size_t size) noexcept;

    //! Opens a read-write stream on a buffer that the stream owns and frees when it is closed.
    [[nodiscard]] static IOStream fromBuffer(std::vector<Uint8> buffer) noexcept;

    //! Opens a read-write stream on memory that grows as it is written.
    [[nodiscard]] static IOStream dynamic() noexcept;

    //! Opens a stream with custom operations.
    [[nodiscard]] static IOStream open(std::unique_ptr<IOStreamInterface> iface) noexcept;

    //! Observes a stream without owning it.
    [[nodiscard]] static IOStream borrow(SDL_IOStream *stream) noexcept;

    //! Closes the stream if this IOStream owns it; the result is ignored.
    ~IOStream();

    //! An IOStream cannot be copied.
    IOStream(IOStream const &) = delete;

    //! An IOStream cannot be copy-assigned.
    IOStream &operator=(IOStream const &) = delete;

    //! Moves an IOStream. The source is left empty.
    IOStream(IOStream &&other) noexcept;

    //! Move-assigns an IOStream. The stream this IOStream owned is closed.
    IOStream &operator=(IOStream &&other) noexcept;

    //! Returns the stream, or nullptr if the IOStream is empty or a borrowed stream is gone.
    SDL_IOStream *get() const noexcept;

    //! Returns true if this IOStream owns its stream.
    //!
    //! @return true for an owner; false if empty or borrowed.
    bool owns() const noexcept { return stream_ != nullptr && state_ == nullptr; }

    //! Releases the stream and returns it, or nullptr if there is none. The IOStream is left empty and does not close
    //! it.
    SDL_IOStream *release() noexcept;

    //! Gains ownership of a new stream, closing the old one if there is one.
    void reset(SDL_IOStream *stream = nullptr) noexcept;

    //! Closes the stream if this IOStream owns it, and leaves the IOStream empty.
    bool close() noexcept;

    //! Exchanges the streams of two IOStreams.
    void swap(IOStream &other) noexcept;

    //! Exchanges the streams of two IOStreams. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a	The first IOStream
    //! @param	b	The second IOStream
    friend void swap(IOStream &a, IOStream &b) noexcept { a.swap(b); }

    //! Returns true if the IOStream refers to a stream.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns the properties of the stream, as a borrowed handle (SDL_GetIOProperties).
    //!
    //! @return The properties.
    Properties getProperties() const { return Properties::borrow(SDL_GetIOProperties(get())); }

    //! Returns the status of the stream (SDL_GetIOStatus).
    //!
    //! @return The status.
    SDL_IOStatus getStatus() const { return SDL_GetIOStatus(get()); }

    //! Returns the size of the stream in bytes, or -1 if unknown (SDL_GetIOSize).
    //!
    //! @return The size, or -1.
    Sint64 getSize() const { return SDL_GetIOSize(get()); }

    //! Seeks in the stream (SDL_SeekIO).
    //!
    //! @param	offset	The offset in bytes, relative to whence
    //! @param	whence	SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR or SDL_IO_SEEK_END
    //! @return The new position from the start of the stream, or -1 on error.
    Sint64 seek(Sint64 offset, SDL_IOWhence whence) { return SDL_SeekIO(get(), offset, whence); }

    //! Returns the current position in the stream, or -1 on error (SDL_TellIO).
    //!
    //! @return The position, or -1.
    Sint64 tell() const { return SDL_TellIO(get()); }

    //! Flushes written data (SDL_FlushIO).
    //!
    //! @return true on success.
    bool flush() { return SDL_FlushIO(get()); }

    //! Reads from the stream.
    std::size_t read(void *buffer, std::size_t size);

    //! Writes to the stream.
    std::size_t write(void const *data, std::size_t size);

    //! Writes a string, without its terminator.
    std::size_t print(char const *text);

    //! Writes formatted text, as printf does.
    std::size_t printf(SDL_PRINTF_FORMAT_STRING char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);

    //! Writes formatted text, as vprintf does.
    std::size_t vprintf(SDL_PRINTF_FORMAT_STRING char const *fmt, va_list args) SDL_PRINTF_VARARG_FUNCV(2);

    //! @name Typed reads
    //! Read one value in the byte order named: LE is little-endian and BE is big-endian.
    //! @{

    //! Reads one Uint8 (wraps SDL_ReadU8).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU8(Uint8 &value) { return SDL_ReadU8(get(), &value); }
    //! Reads one Sint8 (wraps SDL_ReadS8).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS8(Sint8 &value) { return SDL_ReadS8(get(), &value); }
    //! Reads one Uint16 (wraps SDL_ReadU16LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU16LE(Uint16 &value) { return SDL_ReadU16LE(get(), &value); }
    //! Reads one Sint16 (wraps SDL_ReadS16LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS16LE(Sint16 &value) { return SDL_ReadS16LE(get(), &value); }
    //! Reads one Uint16 (wraps SDL_ReadU16BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU16BE(Uint16 &value) { return SDL_ReadU16BE(get(), &value); }
    //! Reads one Sint16 (wraps SDL_ReadS16BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS16BE(Sint16 &value) { return SDL_ReadS16BE(get(), &value); }
    //! Reads one Uint32 (wraps SDL_ReadU32LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU32LE(Uint32 &value) { return SDL_ReadU32LE(get(), &value); }
    //! Reads one Sint32 (wraps SDL_ReadS32LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS32LE(Sint32 &value) { return SDL_ReadS32LE(get(), &value); }
    //! Reads one Uint32 (wraps SDL_ReadU32BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU32BE(Uint32 &value) { return SDL_ReadU32BE(get(), &value); }
    //! Reads one Sint32 (wraps SDL_ReadS32BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS32BE(Sint32 &value) { return SDL_ReadS32BE(get(), &value); }
    //! Reads one Uint64 (wraps SDL_ReadU64LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU64LE(Uint64 &value) { return SDL_ReadU64LE(get(), &value); }
    //! Reads one Sint64 (wraps SDL_ReadS64LE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS64LE(Sint64 &value) { return SDL_ReadS64LE(get(), &value); }
    //! Reads one Uint64 (wraps SDL_ReadU64BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readU64BE(Uint64 &value) { return SDL_ReadU64BE(get(), &value); }
    //! Reads one Sint64 (wraps SDL_ReadS64BE).
    //! @param	value	The value read.
    //! @return true only for a full read; call SDL_GetError for the reason otherwise.
    bool readS64BE(Sint64 &value) { return SDL_ReadS64BE(get(), &value); }
    //! @}

    //! @name Typed writes
    //! Write one value in the byte order named: LE is little-endian and BE is big-endian.
    //! @{

    //! Writes one Uint8 (wraps SDL_WriteU8).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU8(Uint8 value) { return SDL_WriteU8(get(), value); }
    //! Writes one Sint8 (wraps SDL_WriteS8).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS8(Sint8 value) { return SDL_WriteS8(get(), value); }
    //! Writes one Uint16 (wraps SDL_WriteU16LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU16LE(Uint16 value) { return SDL_WriteU16LE(get(), value); }
    //! Writes one Sint16 (wraps SDL_WriteS16LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS16LE(Sint16 value) { return SDL_WriteS16LE(get(), value); }
    //! Writes one Uint16 (wraps SDL_WriteU16BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU16BE(Uint16 value) { return SDL_WriteU16BE(get(), value); }
    //! Writes one Sint16 (wraps SDL_WriteS16BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS16BE(Sint16 value) { return SDL_WriteS16BE(get(), value); }
    //! Writes one Uint32 (wraps SDL_WriteU32LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU32LE(Uint32 value) { return SDL_WriteU32LE(get(), value); }
    //! Writes one Sint32 (wraps SDL_WriteS32LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS32LE(Sint32 value) { return SDL_WriteS32LE(get(), value); }
    //! Writes one Uint32 (wraps SDL_WriteU32BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU32BE(Uint32 value) { return SDL_WriteU32BE(get(), value); }
    //! Writes one Sint32 (wraps SDL_WriteS32BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS32BE(Sint32 value) { return SDL_WriteS32BE(get(), value); }
    //! Writes one Uint64 (wraps SDL_WriteU64LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU64LE(Uint64 value) { return SDL_WriteU64LE(get(), value); }
    //! Writes one Sint64 (wraps SDL_WriteS64LE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS64LE(Sint64 value) { return SDL_WriteS64LE(get(), value); }
    //! Writes one Uint64 (wraps SDL_WriteU64BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeU64BE(Uint64 value) { return SDL_WriteU64BE(get(), value); }
    //! Writes one Sint64 (wraps SDL_WriteS64BE).
    //! @param	value	The value to write.
    //! @return true only for a full write; call SDL_GetError for the reason otherwise.
    bool writeS64BE(Sint64 value) { return SDL_WriteS64BE(get(), value); }
    //! @}

    //! Loads a whole file.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(char const *file, std::size_t &size) noexcept;

    //! Loads a stream from its position to the end, and leaves it open.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(IOStream &src, std::size_t &size) noexcept;

    //! Loads a stream from its position to the end, then closes it.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(IOStream &&src, std::size_t &size) noexcept;

    //! Saves data to a file.
    static bool saveFile(char const *file, void const *data, std::size_t size) noexcept;

    //! Saves data to a stream, and leaves it open.
    static bool saveFile(IOStream &dst, void const *data, std::size_t size) noexcept;

    //! Saves data to a stream, then closes it.
    static bool saveFile(IOStream &&dst, void const *data, std::size_t size) noexcept;

  private:
    IOStream(SDL_IOStream *stream, std::shared_ptr<detail::ObjectState> state) noexcept;

    SDL_IOStream *stream_ = nullptr;             // The stream; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; // Borrowed only: the stream's state block; nullptr for an owner.
};

} // namespace Sdlx
