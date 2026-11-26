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

GPUTransferBuffer::GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBufferCreateInfo const &info)
    : transferBuffer_(SDL_CreateGPUTransferBuffer(device.get(), &info)), info_{}
{
    if (transferBuffer_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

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

GPUTransferBuffer::~GPUTransferBuffer()
{
    unmap();
    if (SDL_GPUTransferBuffer *transferBuffer = get())
    {
        SDL_ReleaseGPUTransferBuffer(device_.get(), transferBuffer);
    }
}

GPUTransferBuffer::GPUTransferBuffer(GPUTransferBuffer &&other) noexcept
    : device_(std::move(other.device_)), transferBuffer_(std::exchange(other.transferBuffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTransferBufferCreateInfo{})), mapState_(std::move(other.mapState_))
{
}

GPUTransferBuffer &GPUTransferBuffer::operator=(GPUTransferBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUTransferBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUTransferBuffer *GPUTransferBuffer::get() const noexcept
{
    return device_.get() != nullptr ? transferBuffer_ : nullptr;
}

GPUDevice GPUTransferBuffer::getDevice() const noexcept
{
    return device_;
}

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

void GPUTransferBuffer::reset(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                              SDL_GPUTransferBufferCreateInfo const &info /* = {} */) noexcept
{
    if (transferBuffer != transferBuffer_)
    {
        GPUTransferBuffer adopted(device, transferBuffer, info);
        swap(adopted);
    }
}

void GPUTransferBuffer::swap(GPUTransferBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(transferBuffer_, other.transferBuffer_);
    std::swap(info_, other.info_);
    mapState_.swap(other.mapState_);
}

bool GPUTransferBuffer::isMapped() const noexcept
{
    return get() != nullptr && mapState_ != nullptr && mapState_->mappedToken != 0;
}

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

bool GPUTransferBuffer::Map::live() const noexcept
{
    return data_ != nullptr && state_ != nullptr && state_->mappedToken == token_ && device_.get() != nullptr;
}

void *GPUTransferBuffer::Map::data() const noexcept
{
    return live() ? data_ : nullptr;
}

Uint32 GPUTransferBuffer::Map::size() const noexcept
{
    return live() ? size_ : 0;
}

} // namespace Sdlx
