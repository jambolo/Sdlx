#include "IOStream.h"

#include "Lifetime.h"

#include <cstring>
#include <new>
#include <utility>

namespace Sdlx
{

IOStreamInterface::~IOStreamInterface() = default;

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

Sint64 IOStreamInterface::seek(Sint64, SDL_IOWhence)
{
    SDL_Unsupported();
    return -1;
}

std::size_t IOStreamInterface::read(void *, std::size_t, SDL_IOStatus &status)
{
    status = SDL_IO_STATUS_WRITEONLY;
    SDL_Unsupported();
    return 0;
}

std::size_t IOStreamInterface::write(void const *, std::size_t, SDL_IOStatus &status)
{
    status = SDL_IO_STATUS_READONLY;
    SDL_Unsupported();
    return 0;
}

bool IOStreamInterface::flush(SDL_IOStatus &)
{
    return true;
}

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

IOStream::IOStream(SDL_IOStream *stream) noexcept : stream_(stream) {}

IOStream::IOStream(SDL_IOStream *stream, std::shared_ptr<detail::ObjectState> state) noexcept
    : stream_(stream), state_(std::move(state))
{
}

IOStream IOStream::fromFile(char const *file, char const *mode) noexcept
{
    return IOStream(SDL_IOFromFile(file, mode));
}

IOStream IOStream::fromMemory(void *memory, std::size_t size) noexcept
{
    return IOStream(SDL_IOFromMem(memory, size));
}

IOStream IOStream::fromConstMemory(void const *memory, std::size_t size) noexcept
{
    return IOStream(SDL_IOFromConstMem(memory, size));
}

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

IOStream IOStream::dynamic() noexcept
{
    return IOStream(SDL_IOFromDynamicMem());
}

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

IOStream::~IOStream()
{
    close();
}

IOStream::IOStream(IOStream &&other) noexcept
    : stream_(std::exchange(other.stream_, nullptr)), state_(std::move(other.state_))
{
    other.state_.reset();
}

IOStream &IOStream::operator=(IOStream &&other) noexcept
{
    if (this != &other)
    {
        IOStream moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_IOStream *IOStream::get() const noexcept
{
    return state_ != nullptr ? (state_->alive() ? stream_ : nullptr) : stream_;
}

SDL_IOStream *IOStream::release() noexcept
{
    SDL_IOStream *stream = get();
    stream_ = nullptr;
    state_.reset();
    return stream;
}

void IOStream::reset(SDL_IOStream *stream) noexcept
{
    if (stream != nullptr && owns() && stream == stream_)
    {
        return;
    }
    IOStream adopted(stream);
    swap(adopted);
}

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

void IOStream::swap(IOStream &other) noexcept
{
    std::swap(stream_, other.stream_);
    state_.swap(other.state_);
}

std::size_t IOStream::read(void *buffer, std::size_t size)
{
    if (buffer == nullptr && size != 0)
    {
        SDL_InvalidParamError("buffer");
        return 0;
    }
    return SDL_ReadIO(get(), buffer, size);
}

std::size_t IOStream::write(void const *data, std::size_t size)
{
    if (data == nullptr && size != 0)
    {
        SDL_InvalidParamError("data");
        return 0;
    }
    return SDL_WriteIO(get(), data, size);
}

std::size_t IOStream::print(char const *text)
{
    if (text == nullptr)
    {
        SDL_InvalidParamError("text");
        return 0;
    }
    return SDL_IOprintf(get(), "%s", text);
}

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

std::size_t IOStream::vprintf(char const *fmt, va_list args)
{
    if (fmt == nullptr)
    {
        SDL_InvalidParamError("fmt");
        return 0;
    }
    return SDL_IOvprintf(get(), fmt, args);
}

SdlPtr<Uint8[]> IOStream::loadFile(char const *file, std::size_t &size) noexcept
{
    size = 0;
    return SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_LoadFile(file, &size)));
}

SdlPtr<Uint8[]> IOStream::loadFile(IOStream &src, std::size_t &size) noexcept
{
    size = 0;
    return SdlPtr<Uint8[]>(static_cast<Uint8 *>(SDL_LoadFile_IO(src.get(), &size, false)));
}

SdlPtr<Uint8[]> IOStream::loadFile(IOStream &&src, std::size_t &size) noexcept
{
    IOStream stream(std::move(src));
    SdlPtr<Uint8[]> data = loadFile(stream, size);
    stream.close();
    return data;
}

bool IOStream::saveFile(char const *file, void const *data, std::size_t size) noexcept
{
    return SDL_SaveFile(file, data, size);
}

bool IOStream::saveFile(IOStream &dst, void const *data, std::size_t size) noexcept
{
    if (dst.get() == nullptr)
    {
        SDL_InvalidParamError("dst");
        return false;
    }
    return SDL_SaveFile_IO(dst.get(), data, size, false);
}

bool IOStream::saveFile(IOStream &&dst, void const *data, std::size_t size) noexcept
{
    IOStream stream(std::move(dst));
    bool const saved = saveFile(stream, data, size);
    bool const closed = stream.close();
    return saved && closed;
}

} // namespace Sdlx
