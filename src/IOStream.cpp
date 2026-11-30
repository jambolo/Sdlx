#include "IOStream.h"

#include "Lifetime.h"

#include <cstring>
#include <new>
#include <utility>

namespace Sdlx
{

//! @details The destructor is pure, so the class is abstract.
IOStreamInterface::~IOStreamInterface() = default;

//! @details The default finds the size by seeking: it remembers the position, seeks to the end, seeks back, and
//! returns the end.
//!
//! @return The size in bytes, or -1 if unknown (set the reason with SDL_SetError).
Sint64 IOStreamInterface::size()
{
    Sint64 const position = seek(0, SDL_IO_SEEK_CUR);
    if (position < 0)
    {
        return -1;
    }
    Sint64 const end = seek(0, SDL_IO_SEEK_END);
    seek(position, SDL_IO_SEEK_SET);
    return end;
}

//! @details The default sets the error "That operation is not supported" and returns -1.
//!
//! @param	offset	The offset in bytes, relative to whence
//! @param	whence	SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR or SDL_IO_SEEK_END
//! @return The new position from the start of the stream, or -1 on error.
Sint64 IOStreamInterface::seek(Sint64, SDL_IOWhence)
{
    SDL_Unsupported();
    return -1;
}

//! @details The default sets status to SDL_IO_STATUS_WRITEONLY and the error "That operation is not supported",
//! and returns 0.
//!
//! @param	buffer	The buffer to read into
//! @param	size	The number of bytes to read
//! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_EOF on a short read at the
//!                 end, SDL_IO_STATUS_ERROR on an error, SDL_IO_STATUS_NOT_READY for non-blocking I/O.
//! @return The number of bytes read.
std::size_t IOStreamInterface::read(void *, std::size_t, SDL_IOStatus &status)
{
    status = SDL_IO_STATUS_WRITEONLY;
    SDL_Unsupported();
    return 0;
}

//! @details The default sets status to SDL_IO_STATUS_READONLY and the error "That operation is not supported", and
//! returns 0.
//!
//! @param	data	The bytes to write
//! @param	size	The number of bytes to write
//! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_ERROR on an error,
//!                 SDL_IO_STATUS_NOT_READY for non-blocking I/O.
//! @return The number of bytes written.
std::size_t IOStreamInterface::write(void const *, std::size_t, SDL_IOStatus &status)
{
    status = SDL_IO_STATUS_READONLY;
    SDL_Unsupported();
    return 0;
}

//! @details The default does nothing and returns true.
//!
//! @param	status	SDL sets it to SDL_IO_STATUS_READY before the call. Set SDL_IO_STATUS_ERROR on an error,
//!                 SDL_IO_STATUS_NOT_READY for non-blocking I/O.
//! @return true on success.
bool IOStreamInterface::flush(SDL_IOStatus &)
{
    return true;
}

//! @details Called once, when SDL closes the stream; SDL deletes the object right after. The default does nothing
//! and returns true.
//!
//! @return true on success; SDL_CloseIO returns it.
bool IOStreamInterface::close()
{
    return true;
}

namespace
{

// A stream on a vector it owns.
class BufferInterface final : public IOStreamInterface
{
  public:
    explicit BufferInterface(std::vector<Uint8> buffer) : buffer_(std::move(buffer)) {}

    Sint64 size() override { return static_cast<Sint64>(buffer_.size()); }

    Sint64 seek(Sint64 offset, SDL_IOWhence whence) override
    {
        Sint64 base = 0;
        switch (whence)
        {
        case SDL_IO_SEEK_SET:
            base = 0;
            break;
        case SDL_IO_SEEK_CUR:
            base = static_cast<Sint64>(position_);
            break;
        case SDL_IO_SEEK_END:
            base = static_cast<Sint64>(buffer_.size());
            break;
        default:
            SDL_SetError("Unknown value for 'whence'");
            return -1;
        }
        Sint64 const length = static_cast<Sint64>(buffer_.size());
        Sint64 target;
        // Avoid signed overflow of base + offset
        if (offset > 0 && base > SDL_MAX_SINT64 - offset)
        {
            target = length;
        }
        else if (offset < 0 && base < SDL_MIN_SINT64 - offset)
        {
            target = 0;
        }
        else
        {
            target = base + offset;
        }
        if (target < 0)
        {
            target = 0;
        }
        if (target > length)
        {
            target = length;
        }
        position_ = static_cast<std::size_t>(target);
        return target;
    }

    std::size_t read(void *buffer, std::size_t size, SDL_IOStatus &status) override
    {
        std::size_t const remaining = buffer_.size() - position_;
        std::size_t const count = size < remaining ? size : remaining;
        if (count != 0)
        {
            std::memcpy(buffer, buffer_.data() + position_, count);
        }
        position_ += count;
        if (count < size && position_ == buffer_.size())
        {
            status = SDL_IO_STATUS_EOF;
        }
        return count;
    }

    std::size_t write(void const *data, std::size_t size, SDL_IOStatus &status) override
    {
        std::size_t const remaining = buffer_.size() - position_;
        std::size_t const count = size < remaining ? size : remaining;
        if (count != 0)
        {
            std::memcpy(buffer_.data() + position_, data, count);
        }
        position_ += count;
        if (count < size && position_ == buffer_.size())
        {
            SDL_SetError("Memory buffer is full");
            status = SDL_IO_STATUS_ERROR;
        }
        return count;
    }

  private:
    std::vector<Uint8> buffer_; // The bytes
    std::size_t position_ = 0;  // The current position
};

// The SDL_IOStreamInterface functions: each forwards to the IOStreamInterface that userdata points to.
Sint64 SDLCALL sizeTrampoline(void *userdata) noexcept
{
    return static_cast<IOStreamInterface *>(userdata)->size();
}

Sint64 SDLCALL seekTrampoline(void *userdata, Sint64 offset, SDL_IOWhence whence) noexcept
{
    return static_cast<IOStreamInterface *>(userdata)->seek(offset, whence);
}

std::size_t SDLCALL readTrampoline(void *userdata, void *ptr, std::size_t size, SDL_IOStatus *status) noexcept
{
    return static_cast<IOStreamInterface *>(userdata)->read(ptr, size, *status);
}

std::size_t SDLCALL writeTrampoline(void *userdata, void const *ptr, std::size_t size, SDL_IOStatus *status) noexcept
{
    return static_cast<IOStreamInterface *>(userdata)->write(ptr, size, *status);
}

bool SDLCALL flushTrampoline(void *userdata, SDL_IOStatus *status) noexcept
{
    return static_cast<IOStreamInterface *>(userdata)->flush(*status);
}

bool SDLCALL closeTrampoline(void *userdata) noexcept
{
    auto *object = static_cast<IOStreamInterface *>(userdata);
    bool const result = object->close();
    delete object;
    return result;
}

} // namespace

//! @details The IOStream is empty if stream is nullptr.
//!
//! @param	stream	The stream to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseIO.
IOStream::IOStream(SDL_IOStream *stream) noexcept : stream_(stream) {}

// Makes a borrowed handle that observes the stream through its state block.
IOStream::IOStream(SDL_IOStream *stream, std::shared_ptr<detail::ObjectState> state) noexcept
    : stream_(stream), state_(std::move(state))
{
}

//! @details Wraps SDL_IOFromFile. On failure, the IOStream is empty; call SDL_GetError for the reason.
//!
//! @param	file	The path of the file, in UTF-8
//! @param	mode	The mode, as fopen takes it ("rb", "wb", ...)
//! @return The stream.
IOStream IOStream::fromFile(char const *file, char const *mode) noexcept
{
    return IOStream(SDL_IOFromFile(file, mode));
}

//! @details Wraps SDL_IOFromMem. On failure, the IOStream is empty.
//!
//! @param	memory	The memory
//! @param	size	The size of the memory in bytes
//! @return The stream.
//! @warning   The memory is not copied, and must outlive the stream. Use fromBuffer to own a copy.
IOStream IOStream::fromMemory(void *memory, std::size_t size) noexcept
{
    return IOStream(SDL_IOFromMem(memory, size));
}

//! @details Wraps SDL_IOFromConstMem. On failure, the IOStream is empty.
//!
//! @param	memory	The memory
//! @param	size	The size of the memory in bytes
//! @return The stream.
//! @warning   The memory is not copied, and must outlive the stream. Use fromBuffer to own a copy.
IOStream IOStream::fromConstMemory(void const *memory, std::size_t size) noexcept
{
    return IOStream(SDL_IOFromConstMem(memory, size));
}

//! @details Reads and writes stay within the size of the buffer. It is the owning alternative to fromMemory. It is
//! opened with SDL_OpenIO. On failure, the IOStream is empty.
//!
//! @param	buffer	The buffer, moved into the stream
//! @return The stream.
IOStream IOStream::fromBuffer(std::vector<Uint8> buffer) noexcept
{
    std::unique_ptr<IOStreamInterface> iface;
    try
    {
        iface = std::make_unique<BufferInterface>(std::move(buffer));
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return IOStream();
    }
    return open(std::move(iface));
}

//! @details Wraps SDL_IOFromDynamicMem. On failure, the IOStream is empty.
//!
//! The data is at getProperties().getPointer(SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER), valid until the next write
//! or the close. The chunk size is set with SDL_PROP_IOSTREAM_DYNAMIC_CHUNKSIZE_NUMBER.
//!
//! @return The stream.
//! @note   SDL keeps the data pointer only in the stream's properties, which SDL_Quit destroys. Afterwards the
//!         stream can still be read and written within its current capacity, but a write that must grow fails, the
//!         data pointer can't be read, and closing leaks the buffer.
IOStream IOStream::dynamic() noexcept
{
    return IOStream(SDL_IOFromDynamicMem());
}

//! @details Wraps SDL_OpenIO. The stream owns the object; SDL deletes it after calling close. If iface is nullptr,
//! or SDL fails to open the stream, the IOStream is empty (the object is then deleted without close being called).
//!
//! @param	iface	The operations of the stream
//! @return The stream.
IOStream IOStream::open(std::unique_ptr<IOStreamInterface> iface) noexcept
{
    if (iface == nullptr)
    {
        SDL_InvalidParamError("iface");
        return IOStream();
    }
    SDL_IOStreamInterface adapter;
    SDL_INIT_INTERFACE(&adapter);
    adapter.size = sizeTrampoline;
    adapter.seek = seekTrampoline;
    adapter.read = readTrampoline;
    adapter.write = writeTrampoline;
    adapter.flush = flushTrampoline;
    adapter.close = closeTrampoline;
    SDL_IOStream *stream = SDL_OpenIO(&adapter, iface.get());
    if (stream == nullptr)
    {
        return IOStream();
    }
    iface.release();
    return IOStream(stream);
}

//! @details The IOStream never closes the stream; it reads as empty once the owner closes the stream. It is empty
//! if stream is nullptr or invalid.
//!
//! @param	stream	The stream to observe. It may be nullptr.
//! @return A borrowed handle.
//! @note   It observes the stream's properties (SDL_GetIOProperties), which SDL_Quit destroys, so it also reads as
//!         empty after SDL_Quit although the stream is still open, and borrowing after SDL_Quit a stream created
//!         before it gives an empty handle.
//! @warning   The stream must be open.
IOStream IOStream::borrow(SDL_IOStream *stream) noexcept
{
    if (stream == nullptr)
    {
        return IOStream();
    }
    SDL_PropertiesID props = SDL_GetIOProperties(stream);
    if (props == 0)
    {
        return IOStream();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr)
    {
        return IOStream();
    }
    return IOStream(stream, std::move(state));
}

//! @details Wraps SDL_CloseIO if the stream is owned.
IOStream::~IOStream()
{
    close();
}

//! @details The other IOStream is left empty.
//!
//! @param	other	The IOStream to move from
IOStream::IOStream(IOStream &&other) noexcept
    : stream_(std::exchange(other.stream_, nullptr)), state_(std::move(other.state_))
{
    other.state_.reset();
}

//! @details Closes the stream this IOStream owned with SDL_CloseIO, ignoring the result. The other IOStream is left
//! empty.
//!
//! @param	other	The IOStream to move from
//! @return This IOStream.
IOStream &IOStream::operator=(IOStream &&other) noexcept
{
    if (this != &other)
    {
        IOStream moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @return The stream, or nullptr.
//! @warning   The returned pointer is borrowed. Do not close it.
SDL_IOStream *IOStream::get() const noexcept
{
    return state_ != nullptr ? (state_->alive() ? stream_ : nullptr) : stream_;
}

//! @details The IOStream is left empty and does not close the stream.
//!
//! @return The stream, or nullptr.
//! @warning   The caller must close the returned stream.
SDL_IOStream *IOStream::release() noexcept
{
    SDL_IOStream *stream = get();
    stream_ = nullptr;
    state_.reset();
    return stream;
}

//! @details Wraps SDL_CloseIO for the old stream if this IOStream owned it, ignoring the result. Resetting an owner to
//! its own stream does nothing.
//!
//! @param	stream	The stream to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseIO.
void IOStream::reset(SDL_IOStream *stream) noexcept
{
    if (stream != nullptr && owns() && stream == stream_)
    {
        return;
    }
    IOStream adopted(stream);
    swap(adopted);
}

//! @details Wraps SDL_CloseIO. An empty or borrowed IOStream makes no SDL call.
//!
//! @return The result of SDL_CloseIO; true if nothing was closed.
bool IOStream::close() noexcept
{
    bool result = true;
    if (owns())
    {
        result = SDL_CloseIO(get());
    }
    stream_ = nullptr;
    state_.reset();
    return result;
}

//! @param	other	The IOStream to exchange with
void IOStream::swap(IOStream &other) noexcept
{
    std::swap(stream_, other.stream_);
    state_.swap(other.state_);
}

//! @details Wraps SDL_ReadIO.
//!
//! @param	buffer	The buffer to read into. It may be nullptr only if size is 0.
//! @param	size	The number of bytes to read
//! @return The number of bytes read. A short count is explained by getStatus().
std::size_t IOStream::read(void *buffer, std::size_t size)
{
    if (buffer == nullptr && size != 0)
    {
        SDL_InvalidParamError("buffer");
        return 0;
    }
    return SDL_ReadIO(get(), buffer, size);
}

//! @details Wraps SDL_WriteIO.
//!
//! @param	data	The bytes to write. It may be nullptr only if size is 0.
//! @param	size	The number of bytes to write
//! @return The number of bytes written. A short count is explained by getStatus().
std::size_t IOStream::write(void const *data, std::size_t size)
{
    if (data == nullptr && size != 0)
    {
        SDL_InvalidParamError("data");
        return 0;
    }
    return SDL_WriteIO(get(), data, size);
}

//! @details Wraps SDL_IOprintf.
//!
//! @param	text	The string
//! @return The number of bytes written.
std::size_t IOStream::print(char const *text)
{
    if (text == nullptr)
    {
        SDL_InvalidParamError("text");
        return 0;
    }
    return SDL_IOprintf(get(), "%s", text);
}

//! @details Wraps SDL_IOvprintf.
//!
//! @param	fmt		The format string
//! @param	...		The values for the format string
//! @return The number of bytes written.
std::size_t IOStream::printf(char const *fmt, ...)
{
    if (fmt == nullptr)
    {
        SDL_InvalidParamError("fmt");
        return 0;
    }
    va_list args;
    va_start(args, fmt);
    std::size_t const result = SDL_IOvprintf(get(), fmt, args);
    va_end(args);
    return result;
}

//! @details Wraps SDL_IOvprintf.
//!
//! @param	fmt		The format string
//! @param	args	The arguments
//! @return The number of bytes written.
std::size_t IOStream::vprintf(char const *fmt, va_list args)
{
    if (fmt == nullptr)
    {
        SDL_InvalidParamError("fmt");
        return 0;
    }
    return SDL_IOvprintf(get(), fmt, args);
}

//! @details Wraps SDL_LoadFile. The data has a terminating zero byte that size does not count.
//!
//! @param	file	The path of the file, in UTF-8
//! @param	size	Set to the size of the data in bytes, 0 on failure
//! @return The data, or nullptr on failure.
SdlPtr<Uint8[]> IOStream::loadFile(char const *file, std::size_t &size) noexcept
{
    size = 0;
    return SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_LoadFile(file, &size)));
}

//! @details Wraps SDL_LoadFile_IO. Leaves src open, positioned at the end. The data has a terminating zero byte that
//! size does not count.
//!
//! @param	src		The stream
//! @param	size	Set to the size of the data in bytes, 0 on failure
//! @return The data, or nullptr on failure.
SdlPtr<Uint8[]> IOStream::loadFile(IOStream &src, std::size_t &size) noexcept
{
    size = 0;
    return SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_LoadFile_IO(src.get(), &size, false)));
}

//! @details Wraps SDL_LoadFile_IO. The stream is closed even on failure (a borrowed stream is left open). The close
//! result is ignored.
//!
//! @param	src		The stream
//! @param	size	Set to the size of the data in bytes, 0 on failure
//! @return The data, or nullptr on failure.
SdlPtr<Uint8[]> IOStream::loadFile(IOStream &&src, std::size_t &size) noexcept
{
    IOStream stream(std::move(src));
    SdlPtr<Uint8[]> data = loadFile(stream, size);
    stream.close();
    return data;
}

//! @details Wraps SDL_SaveFile.
//!
//! @param	file	The path of the file, in UTF-8
//! @param	data	The data
//! @param	size	The size of the data in bytes
//! @return true on success.
bool IOStream::saveFile(char const *file, void const *data, std::size_t size) noexcept
{
    return SDL_SaveFile(file, data, size);
}

//! @details Wraps SDL_SaveFile_IO. Leaves dst open. Fails for an empty dst.
//!
//! @param	dst		The stream
//! @param	data	The data
//! @param	size	The size of the data in bytes
//! @return true on success.
bool IOStream::saveFile(IOStream &dst, void const *data, std::size_t size) noexcept
{
    if (dst.get() == nullptr)
    {
        SDL_InvalidParamError("dst");
        return false;
    }
    return SDL_SaveFile_IO(dst.get(), data, size, false);
}

//! @details Wraps SDL_SaveFile_IO. The stream is closed even on failure (a borrowed stream is left open). It also
//! fails if the close fails.
//!
//! @param	dst		The stream
//! @param	data	The data
//! @param	size	The size of the data in bytes
//! @return true if the data was saved and the stream closed.
bool IOStream::saveFile(IOStream &&dst, void const *data, std::size_t size) noexcept
{
    IOStream stream(std::move(dst));
    bool const saved = saveFile(stream, data, size);
    bool const closed = stream.close();
    return saved && closed;
}

} // namespace Sdlx
