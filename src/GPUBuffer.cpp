#include "GPUBuffer.h"

#include "GPUUploader.h"

#include <utility>

namespace
{

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUBufferCreateInfo withoutProperties(SDL_GPUBufferCreateInfo info) noexcept
{
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

//! @details Wraps SDL_CreateGPUBuffer and SDL_UploadToGPUBuffer.
//! @param	device	The device that creates the buffer
//! @param	usage	The usage flags of the buffer
//! @param	data	The bytes to copy into the buffer; it must not be nullptr
//! @param	size	The size of the buffer and of the data in bytes; it must not be 0
//! @return	The buffer, or an empty GPUBuffer on failure; call SDL_GetError for the reason.
//! @note   The upload is submitted but not waited for. Command buffers acquired afterwards see the data.
GPUBuffer GPUBuffer::createWithData(GPUDevice const &device, SDL_GPUBufferUsageFlags usage, void const *data,
                                    Uint32 size)
{
    if (!device)
    {
        SDL_SetError("Invalid GPU device");
        return GPUBuffer();
    }
    if (size == 0)
    {
        SDL_InvalidParamError("size");
        return GPUBuffer();
    }
    if (data == nullptr)
    {
        SDL_InvalidParamError("data");
        return GPUBuffer();
    }
    GPUBuffer buffer(device, SDL_GPUBufferCreateInfo{usage, size, 0});
    if (!buffer)
    {
        return GPUBuffer();
    }
    GPUUploader uploader(device, size);
    if (!uploader.queueBuffer(buffer, 0, data, size) || !uploader.submit())
    {
        return GPUBuffer();
    }
    return buffer;
}

//! @details Wraps SDL_CreateGPUBuffer. On failure, the GPUBuffer owns nothing; call SDL_GetError for the reason.
//! @param	device	The device that creates the buffer (see also GPUDevice::createBuffer). The GPUBuffer keeps a
//!					copy of it.
//! @param	info	The description of the buffer. Some combinations of usage flags are invalid; for example, a
//!					buffer can't be both a vertex and an index buffer.
//! @note   The contents of the buffer are undefined until they are written. The data in a storage buffer must
//!         follow the std140 layout rules.
GPUBuffer::GPUBuffer(GPUDevice const &device, SDL_GPUBufferCreateInfo const &info) : info_{}
{
    buffer_ = SDL_CreateGPUBuffer(device.get(), &info);
    if (buffer_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @param	device	The device that created the buffer. The GPUBuffer keeps a copy of it.
//! @param	buffer	The buffer to own. It may be nullptr.
//! @param	info	The description the buffer was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUBuffer. The device must be the device that
//!            created the buffer. A non-null buffer with an empty device is not kept and leaks.
GPUBuffer::GPUBuffer(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept
    : info_{}
{
    if (buffer != nullptr && device.get() != nullptr)
    {
        device_ = device;
        buffer_ = buffer;
        info_ = withoutProperties(info);
    }
}

GPUBuffer::GPUBuffer() noexcept : info_{}
{
}

//! @details Wraps SDL_ReleaseGPUBuffer.
GPUBuffer::~GPUBuffer()
{
    if (SDL_GPUBuffer *buffer = get())
    {
        SDL_ReleaseGPUBuffer(device_.get(), buffer);
    }
}

//! @param	other	The GPUBuffer to take the buffer from
GPUBuffer::GPUBuffer(GPUBuffer &&other) noexcept
    : device_(std::move(other.device_)), buffer_(std::exchange(other.buffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUBufferCreateInfo{}))
{
}

//! @details Self-move keeps the buffer.
//! @param	other	The GPUBuffer to take the buffer from
//! @return	This GPUBuffer
GPUBuffer &GPUBuffer::operator=(GPUBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The returned pointer is borrowed. Do not call SDL_ReleaseGPUBuffer on it.
//! @return	The buffer, or nullptr
SDL_GPUBuffer *GPUBuffer::get() const noexcept
{
    return device_.get() != nullptr ? buffer_ : nullptr;
}

//! @return	The device
GPUDevice GPUBuffer::getDevice() const noexcept
{
    return device_;
}

//! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUBuffer on the returned pointer.
//! @warning   The caller must call SDL_ReleaseGPUBuffer with the device: call getDevice first and keep that
//!            GPUDevice until then, because release drops the buffer's share and may destroy the device.
//! @return	The buffer, or nullptr
SDL_GPUBuffer *GPUBuffer::release() noexcept
{
    SDL_GPUBuffer *result = get();
    buffer_ = nullptr;
    info_ = SDL_GPUBufferCreateInfo{};
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUBuffer.
void GPUBuffer::reset() noexcept
{
    GPUBuffer empty;
    swap(empty);
}

//! @param	device	The device that created the buffer. The GPUBuffer keeps a copy of it.
//! @param	buffer	The buffer to own. It may be nullptr.
//! @param	info	The description the buffer was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUBuffer. The device must be the device that
//!            created the buffer. A non-null buffer with an empty device is not kept and leaks.
void GPUBuffer::reset(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept
{
    if (buffer != buffer_)
    {
        GPUBuffer adopted(device, buffer, info);
        swap(adopted);
    }
}

//! @param	other	The GPUBuffer to exchange with
void GPUBuffer::swap(GPUBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(buffer_, other.buffer_);
    std::swap(info_, other.info_);
}

//! @details Wraps SDL_SetGPUBufferName. It does nothing if no buffer is owned.
//! @param	name	The name, in UTF-8
//! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
void GPUBuffer::setName(char const *name)
{
    if (SDL_GPUBuffer *buffer = get())
    {
        SDL_SetGPUBufferName(device_.get(), buffer, name);
    }
}

} // namespace Sdlx
