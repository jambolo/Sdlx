// A wrapper of an SDL I/O stream, and a base class for custom streams.

#pragma once

#include "Lifetime.h"
#include "Memory.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdarg>
#include <cstddef>
#include <memory>
#include <vector>

namespace Sdlx
{

//! The operations of a custom I/O stream. Subclass it, override what the stream supports, and open it with
//! IOStream::open.
//
//! SDL calls these functions on the thread that calls the IOStream function. They run behind noexcept trampolines, so
//! an exception that escapes one terminates the program. close is called once, when SDL closes the stream; then SDL
//! deletes the object. Every default behaves exactly as SDL does when the operation is not provided.
//!
//! @warning    A function that throws terminates the program. Catch inside it.
class IOStreamInterface
{
  public:
    //! Creates the interface.
    IOStreamInterface() = default;

    IOStreamInterface(IOStreamInterface const &) = delete;
    IOStreamInterface &operator=(IOStreamInterface const &) = delete;

    //! Destructor. Pure, so the class is abstract; it is defined, as the default.
    virtual ~IOStreamInterface() = 0;

    //! Returns the total size of the stream. The default finds it with seek: it remembers the position, seeks to the
    //! end, seeks back, and returns the end.
    //!
    //! @return The size in bytes, or -1 if unknown (set the reason with SDL_SetError).
    virtual Sint64 size();

    //! Seeks in the stream. The default sets the error "That operation is not supported" and returns -1.
    //!
    //! @param	offset	The offset in bytes, relative to whence
    //! @param	whence	SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR or SDL_IO_SEEK_END
    //! @return The new position from the start of the stream, or -1 on error.
    virtual Sint64 seek(Sint64 offset, SDL_IOWhence whence);

    //! Reads from the stream. The default sets status to SDL_IO_STATUS_WRITEONLY and the error "That operation is not
    //! supported", and returns 0.
    //!
    //! @param	buffer	The buffer to read into
    //! @param	size	The number of bytes to read
    //! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_EOF on a short read at the
    //!                 end, SDL_IO_STATUS_ERROR on an error, SDL_IO_STATUS_NOT_READY for non-blocking I/O.
    //! @return The number of bytes read.
    virtual std::size_t read(void *buffer, std::size_t size, SDL_IOStatus &status);

    //! Writes to the stream. The default sets status to SDL_IO_STATUS_READONLY and the error "That operation is not
    //! supported", and returns 0.
    //!
    //! @param	data	The bytes to write
    //! @param	size	The number of bytes to write
    //! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_ERROR on an error,
    //!                 SDL_IO_STATUS_NOT_READY for non-blocking I/O.
    //! @return The number of bytes written.
    virtual std::size_t write(void const *data, std::size_t size, SDL_IOStatus &status);

    //! Flushes written data. The default does nothing and returns true.
    //!
    //! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_ERROR on an error,
    //!                 SDL_IO_STATUS_NOT_READY for non-blocking I/O.
    //! @return true on success.
    virtual bool flush(SDL_IOStatus &status);

    //! Releases what the stream holds. Called once, when SDL closes the stream; SDL deletes the object right after.
    //! The default does nothing and returns true.
    //!
    //! @return true on success; SDL_CloseIO returns it.
    virtual bool close();
};

//! A wrapper for an SDL_IOStream: an owner, a borrowed handle, or empty.
//
//! An empty IOStream (default-constructed, moved-from, reset, closed, or a failed factory) refers to no stream. An
//! owner refers to a stream and closes it with SDL_CloseIO when it is destroyed, reset, move-assigned or close()d.
//! A borrowed handle (see borrow) observes a stream it never closes.
//!
//! Nothing else closes a stream, and streams survive SDL_Quit, so an owner needs no observation.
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
    //! Takes ownership of a stream. The IOStream is empty if stream is nullptr.
    //!
    //! @param	stream	The stream to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseIO.
    explicit IOStream(SDL_IOStream *stream = nullptr) noexcept;

    //! Opens a file. On failure, the IOStream is empty; call SDL_GetError for the reason.
    //!
    //! @param	file	The path of the file, in UTF-8
    //! @param	mode	The mode, as fopen takes it ("rb", "wb", ...)
    [[nodiscard]] static IOStream fromFile(char const *file, char const *mode) noexcept;

    //! Opens a read-write stream on memory. On failure, the IOStream is empty.
    //!
    //! @param	memory	The memory
    //! @param	size	The size of the memory in bytes
    //! @warning   The memory is not copied, and must outlive the stream. Use fromBuffer to own a copy.
    [[nodiscard]] static IOStream fromMemory(void *memory, std::size_t size) noexcept;

    //! Opens a read-only stream on memory. On failure, the IOStream is empty.
    //!
    //! @param	memory	The memory
    //! @param	size	The size of the memory in bytes
    //! @warning   The memory is not copied, and must outlive the stream. Use fromBuffer to own a copy.
    [[nodiscard]] static IOStream fromConstMemory(void const *memory, std::size_t size) noexcept;

    //! Opens a read-write stream on a buffer that the stream owns and frees when it is closed. Reads and writes stay
    //! within the size of the buffer. It is the owning alternative to fromMemory. On failure, the IOStream is empty.
    //!
    //! @param	buffer	The buffer, moved into the stream
    [[nodiscard]] static IOStream fromBuffer(std::vector<Uint8> buffer) noexcept;

    //! Opens a read-write stream on memory that grows as it is written. On failure, the IOStream is empty.
    //!
    //! The data is at getProperties().getPointer(SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER), valid until the next write
    //! or the close. The chunk size is set with SDL_PROP_IOSTREAM_DYNAMIC_CHUNKSIZE_NUMBER.
    //!
    //! @note   SDL keeps the data pointer only in the stream's properties, which SDL_Quit destroys. Afterwards the
    //!         stream can still be read and written within its current capacity, but a write that must grow fails, the
    //!         data pointer can't be read, and closing leaks the buffer.
    [[nodiscard]] static IOStream dynamic() noexcept;

    //! Opens a stream with custom operations. The stream owns the object; SDL deletes it after calling close. If
    //! iface is nullptr, or SDL fails to open the stream, the IOStream is empty (the object is then deleted without
    //! close being called).
    //!
    //! @param	iface	The operations of the stream
    [[nodiscard]] static IOStream open(std::unique_ptr<IOStreamInterface> iface) noexcept;

    //! Observes a stream without owning it. The IOStream never closes the stream; it reads as empty once the owner
    //! closes the stream. It is empty if stream is nullptr or invalid.
    //!
    //! @param	stream	The stream to observe. It may be nullptr.
    //! @note   It observes the stream's properties, which SDL_Quit destroys, so it also reads as empty after SDL_Quit
    //!         although the stream is still open, and borrowing after SDL_Quit a stream created before it gives an
    //!         empty handle.
    //! @warning   The stream must be open.
    [[nodiscard]] static IOStream borrow(SDL_IOStream *stream) noexcept;

    //! Destructor. Closes the stream if this IOStream owns it; the result is ignored.
    ~IOStream();

    IOStream(IOStream const &) = delete;
    IOStream &operator=(IOStream const &) = delete;

    //! Move constructor. The source is left empty.
    //!
    //! @param	other	The IOStream to move from
    IOStream(IOStream &&other) noexcept;

    //! Move-assignment operator. The stream this IOStream owned is closed.
    //!
    //! @param	other	The IOStream to move from
    IOStream &operator=(IOStream &&other) noexcept;

    //! Returns the stream, or nullptr if the IOStream is empty or a borrowed stream is gone.
    //!
    //! @warning   The returned pointer is borrowed. Do not close it.
    SDL_IOStream *get() const noexcept { return state_ != nullptr ? (state_->alive() ? stream_ : nullptr) : stream_; }

    //! Returns true if this IOStream owns its stream.
    bool owns() const noexcept { return stream_ != nullptr && state_ == nullptr; }

    //! Releases the stream and returns it, or nullptr if there is none. The IOStream is left empty and does not close
    //! it.
    //!
    //! @warning   The caller must close the returned stream.
    SDL_IOStream *release() noexcept;

    //! Gains ownership of a new stream, closing the old one if there is one.
    //!
    //! @param	stream	The stream to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseIO.
    void reset(SDL_IOStream *stream = nullptr) noexcept;

    //! Closes the stream if this IOStream owns it, and leaves the IOStream empty. An empty or borrowed IOStream makes
    //! no SDL call.
    //!
    //! @return The result of SDL_CloseIO; true if nothing was closed.
    bool close() noexcept;

    //! Exchanges the streams of two IOStreams.
    //!
    //! @param	other	The IOStream to exchange with
    void swap(IOStream &other) noexcept;

    //! Exchanges the streams of two IOStreams. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The IOStreams to exchange
    friend void swap(IOStream &a, IOStream &b) noexcept { a.swap(b); }

    //! Returns true if the IOStream refers to a stream.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Returns the properties of the stream, as a borrowed handle.
    Properties getProperties() const { return Properties::borrow(SDL_GetIOProperties(get())); }

    //! Returns the status of the stream.
    SDL_IOStatus getStatus() const { return SDL_GetIOStatus(get()); }

    //! Returns the size of the stream in bytes, or -1 if unknown.
    Sint64 getSize() const { return SDL_GetIOSize(get()); }

    //! Seeks in the stream.
    //!
    //! @param	offset	The offset in bytes, relative to whence
    //! @param	whence	SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR or SDL_IO_SEEK_END
    //! @return The new position from the start of the stream, or -1 on error.
    Sint64 seek(Sint64 offset, SDL_IOWhence whence) { return SDL_SeekIO(get(), offset, whence); }

    //! Returns the current position in the stream, or -1 on error.
    Sint64 tell() const { return SDL_TellIO(get()); }

    //! Flushes written data. Returns true on success.
    bool flush() { return SDL_FlushIO(get()); }

    //! Reads from the stream.
    //!
    //! @param	buffer	The buffer to read into. It may be nullptr only if size is 0.
    //! @param	size	The number of bytes to read
    //! @return The number of bytes read. A short count is explained by getStatus().
    std::size_t read(void *buffer, std::size_t size);

    //! Writes to the stream.
    //!
    //! @param	data	The bytes to write. It may be nullptr only if size is 0.
    //! @param	size	The number of bytes to write
    //! @return The number of bytes written. A short count is explained by getStatus().
    std::size_t write(void const *data, std::size_t size);

    //! Writes a string, without its terminator.
    //!
    //! @param	text	The string
    //! @return The number of bytes written.
    std::size_t print(char const *text);

    //! Writes formatted text, as printf does.
    //!
    //! @param	fmt		The format string
    //! @return The number of bytes written.
    std::size_t printf(SDL_PRINTF_FORMAT_STRING char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(2);

    //! Writes formatted text, as vprintf does.
    //!
    //! @param	fmt		The format string
    //! @param	args	The arguments
    //! @return The number of bytes written.
    std::size_t vprintf(SDL_PRINTF_FORMAT_STRING char const *fmt, va_list args) SDL_PRINTF_VARARG_FUNCV(2);

    //! @name Typed reads
    //! Each reads one value, converting from the byte order named (LE little-endian, BE big-endian) to the native
    //! one. They return true only for a full read.
    //! @{
    bool readU8(Uint8 &value) { return SDL_ReadU8(get(), &value); }
    bool readS8(Sint8 &value) { return SDL_ReadS8(get(), &value); }
    bool readU16LE(Uint16 &value) { return SDL_ReadU16LE(get(), &value); }
    bool readS16LE(Sint16 &value) { return SDL_ReadS16LE(get(), &value); }
    bool readU16BE(Uint16 &value) { return SDL_ReadU16BE(get(), &value); }
    bool readS16BE(Sint16 &value) { return SDL_ReadS16BE(get(), &value); }
    bool readU32LE(Uint32 &value) { return SDL_ReadU32LE(get(), &value); }
    bool readS32LE(Sint32 &value) { return SDL_ReadS32LE(get(), &value); }
    bool readU32BE(Uint32 &value) { return SDL_ReadU32BE(get(), &value); }
    bool readS32BE(Sint32 &value) { return SDL_ReadS32BE(get(), &value); }
    bool readU64LE(Uint64 &value) { return SDL_ReadU64LE(get(), &value); }
    bool readS64LE(Sint64 &value) { return SDL_ReadS64LE(get(), &value); }
    bool readU64BE(Uint64 &value) { return SDL_ReadU64BE(get(), &value); }
    bool readS64BE(Sint64 &value) { return SDL_ReadS64BE(get(), &value); }
    //! @}

    //! @name Typed writes
    //! Each writes one value, converting from the native byte order to the one named (LE little-endian, BE
    //! big-endian). They return true only for a full write.
    //! @{
    bool writeU8(Uint8 value) { return SDL_WriteU8(get(), value); }
    bool writeS8(Sint8 value) { return SDL_WriteS8(get(), value); }
    bool writeU16LE(Uint16 value) { return SDL_WriteU16LE(get(), value); }
    bool writeS16LE(Sint16 value) { return SDL_WriteS16LE(get(), value); }
    bool writeU16BE(Uint16 value) { return SDL_WriteU16BE(get(), value); }
    bool writeS16BE(Sint16 value) { return SDL_WriteS16BE(get(), value); }
    bool writeU32LE(Uint32 value) { return SDL_WriteU32LE(get(), value); }
    bool writeS32LE(Sint32 value) { return SDL_WriteS32LE(get(), value); }
    bool writeU32BE(Uint32 value) { return SDL_WriteU32BE(get(), value); }
    bool writeS32BE(Sint32 value) { return SDL_WriteS32BE(get(), value); }
    bool writeU64LE(Uint64 value) { return SDL_WriteU64LE(get(), value); }
    bool writeS64LE(Sint64 value) { return SDL_WriteS64LE(get(), value); }
    bool writeU64BE(Uint64 value) { return SDL_WriteU64BE(get(), value); }
    bool writeS64BE(Sint64 value) { return SDL_WriteS64BE(get(), value); }
    //! @}

    //! Loads a whole file. The data has a terminating zero byte that size does not count.
    //!
    //! @param	file	The path of the file, in UTF-8
    //! @param	size	Set to the size of the data in bytes, 0 on failure
    //! @return The data, or nullptr on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(char const *file, std::size_t &size) noexcept;

    //! Loads a stream from its position to the end. Leaves src open, positioned at the end. The data has a
    //! terminating zero byte that size does not count.
    //!
    //! @param	src		The stream
    //! @param	size	Set to the size of the data in bytes, 0 on failure
    //! @return The data, or nullptr on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(IOStream &src, std::size_t &size) noexcept;

    //! Loads a stream from its position to the end, then closes it, even on failure (a borrowed stream is left
    //! open). The close result is ignored.
    //!
    //! @param	src		The stream
    //! @param	size	Set to the size of the data in bytes, 0 on failure
    //! @return The data, or nullptr on failure.
    [[nodiscard]] static SdlPtr<Uint8[]> loadFile(IOStream &&src, std::size_t &size) noexcept;

    //! Saves data to a file.
    //!
    //! @param	file	The path of the file, in UTF-8
    //! @param	data	The data
    //! @param	size	The size of the data in bytes
    //! @return true on success.
    static bool saveFile(char const *file, void const *data, std::size_t size) noexcept;

    //! Saves data to a stream. Leaves dst open. Fails for an empty dst, which Sdlx checks itself, because
    //! `SDL_SaveFile_IO` returns true for a null stream (SDL 3.4.20).
    //!
    //! @param	dst		The stream
    //! @param	data	The data
    //! @param	size	The size of the data in bytes
    //! @return true on success.
    static bool saveFile(IOStream &dst, void const *data, std::size_t size) noexcept;

    //! Saves data to a stream, then closes it, even on failure (a borrowed stream is left open). It also fails if the
    //! close fails.
    //!
    //! @param	dst		The stream
    //! @param	data	The data
    //! @param	size	The size of the data in bytes
    //! @return true if the data was saved and the stream closed.
    static bool saveFile(IOStream &&dst, void const *data, std::size_t size) noexcept;

  private:
    //! Creates a borrowed handle.
    //!
    //! @param	stream	The stream
    //! @param	state	The state block of the stream
    IOStream(SDL_IOStream *stream, std::shared_ptr<detail::ObjectState> state) noexcept;

    SDL_IOStream *stream_ = nullptr;             //!< The stream; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; //!< Borrowed only: the stream's state block; nullptr for an owner.
};

} // namespace Sdlx
