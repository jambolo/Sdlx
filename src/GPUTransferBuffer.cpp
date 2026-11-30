#include "GPUTransferBuffer.h"

#include <new>
#include <utility>

namespace
{

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUTransferBufferCreateInfo withoutProperties(SDL_GPUTransferBufferCreateInfo info) noexcept
{
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

//! @details Wraps SDL_CreateGPUTransferBuffer. On failure, the GPUTransferBuffer owns nothing; call SDL_GetError
//! for the reason.
//! @param	device	The device that creates the transfer buffer (see also GPUDevice::createTransferBuffer)
//! @param	info	The description of the transfer buffer: SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD or
//!					SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, and its size
GPUTransferBuffer::GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBufferCreateInfo const &info)
    : transferBuffer_(SDL_CreateGPUTransferBuffer(device.get(), &info)), info_{}
{
    if (transferBuffer_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @param	device			The device that created the transfer buffer
//! @param	transferBuffer	The transfer buffer to own. It may be nullptr.
//! @param	info			The description the transfer buffer was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTransferBuffer. The device must be the device
//!            that created the transfer buffer. A non-null transferBuffer with an empty device is not kept and
//!            leaks.
GPUTransferBuffer::GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                                     SDL_GPUTransferBufferCreateInfo const &info) noexcept
    : info_{}
{
    if (transferBuffer != nullptr && device.get() != nullptr)
    {
        device_ = device;
        transferBuffer_ = transferBuffer;
        info_ = withoutProperties(info);
    }
}

GPUTransferBuffer::GPUTransferBuffer() noexcept : info_{} {}

//! @details Wraps SDL_ReleaseGPUTransferBuffer. A live Map is unmapped first (SDL_UnmapGPUTransferBuffer) and then
//! reads as empty.
GPUTransferBuffer::~GPUTransferBuffer()
{
    unmap();
    if (SDL_GPUTransferBuffer *transferBuffer = get())
    {
        SDL_ReleaseGPUTransferBuffer(device_.get(), transferBuffer);
    }
}

//! @param	other	The GPUTransferBuffer to take the transfer buffer from
GPUTransferBuffer::GPUTransferBuffer(GPUTransferBuffer &&other) noexcept
    : device_(std::move(other.device_)), transferBuffer_(std::exchange(other.transferBuffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTransferBufferCreateInfo{})), mapState_(std::move(other.mapState_))
{
}

//! @param	other	The GPUTransferBuffer to take the transfer buffer from
//! @return	This GPUTransferBuffer
GPUTransferBuffer &GPUTransferBuffer::operator=(GPUTransferBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUTransferBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUTransferBuffer on it.
//! @return	The transfer buffer, or nullptr
SDL_GPUTransferBuffer *GPUTransferBuffer::get() const noexcept
{
    return device_.get() != nullptr ? transferBuffer_ : nullptr;
}

//! @return	The device
GPUDevice GPUTransferBuffer::getDevice() const noexcept
{
    return device_;
}

//! @note   Ownership is transferred.
//! @warning    The caller must call SDL_ReleaseGPUTransferBuffer on the returned pointer, with the device: call
//!             getDevice first and keep that GPUDevice until then, because release drops the transfer buffer's
//!             share and may destroy the device.
//! @return	The transfer buffer, or nullptr
SDL_GPUTransferBuffer *GPUTransferBuffer::release() noexcept
{
    unmap();
    SDL_GPUTransferBuffer *result = get();
    mapState_.reset();
    transferBuffer_ = nullptr;
    info_ = SDL_GPUTransferBufferCreateInfo{};
    device_.reset();
    return result;
}

void GPUTransferBuffer::reset() noexcept
{
    GPUTransferBuffer empty;
    swap(empty);
}

//! @param	device			The device that created the transfer buffer
//! @param	transferBuffer	The transfer buffer to own. It may be nullptr.
//! @param	info			The description the transfer buffer was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUTransferBuffer. The device must be the device
//!            that created the transfer buffer. A non-null transferBuffer with an empty device is not kept and
//!            leaks.
void GPUTransferBuffer::reset(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                              SDL_GPUTransferBufferCreateInfo const &info /* = {} */) noexcept
{
    if (transferBuffer != transferBuffer_)
    {
        GPUTransferBuffer adopted(device, transferBuffer, info);
        swap(adopted);
    }
}

//! @param	other	The GPUTransferBuffer to exchange with
void GPUTransferBuffer::swap(GPUTransferBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(transferBuffer_, other.transferBuffer_);
    std::swap(info_, other.info_);
    mapState_.swap(other.mapState_);
}

//! @return	true if the transfer buffer is mapped
bool GPUTransferBuffer::isMapped() const noexcept
{
    return get() != nullptr && mapState_ != nullptr && mapState_->mappedToken != 0;
}

// Unmaps the transfer buffer if a Map of it is live.
void GPUTransferBuffer::unmap() noexcept
{
    if (isMapped())
    {
        SDL_UnmapGPUTransferBuffer(device_.get(), get());
        mapState_->mappedToken = 0;
    }
}

GPUTransferBuffer::Map::Map(GPUTransferBuffer &transferBuffer, bool cycle)
{
    SDL_GPUTransferBuffer *raw = transferBuffer.get();
    if (raw != nullptr && transferBuffer.isMapped())
    {
        SDL_SetError("The transfer buffer is already mapped");
        return;
    }
    if (raw != nullptr && transferBuffer.mapState_ == nullptr)
    {
        try
        {
            transferBuffer.mapState_ = std::make_shared<MapState>();
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return;
        }
    }
    void *data = SDL_MapGPUTransferBuffer(transferBuffer.device_.get(), raw, cycle);
    if (data == nullptr)
    {
        return;
    }
    device_ = transferBuffer.device_;
    state_ = transferBuffer.mapState_;
    token_ = ++state_->lastToken;
    state_->mappedToken = token_;
    transferBuffer_ = raw;
    data_ = data;
    size_ = transferBuffer.info_.size;
}

GPUTransferBuffer::Map::~Map()
{
    if (live())
    {
        SDL_GPUTransferBuffer *transferBuffer = transferBuffer_;
        SDL_UnmapGPUTransferBuffer(device_.get(), transferBuffer);
        state_->mappedToken = 0;
    }
}

// Returns true if the mapping succeeded and neither unmapped nor quit since.
bool GPUTransferBuffer::Map::live() const noexcept
{
    return data_ != nullptr && state_ != nullptr && state_->mappedToken == token_ && device_.get() != nullptr;
}

//! @return	The mapped memory, or nullptr
void *GPUTransferBuffer::Map::data() const noexcept
{
    return live() ? data_ : nullptr;
}

//! @details The size comes from the transfer buffer's description.
//! @return	The size in bytes, or 0
Uint32 GPUTransferBuffer::Map::size() const noexcept
{
    return live() ? size_ : 0;
}

} // namespace Sdlx
