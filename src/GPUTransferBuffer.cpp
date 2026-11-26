#include "GPUTransferBuffer.h"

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
    if (SDL_GPUTransferBuffer *transferBuffer = get())
    {
        SDL_ReleaseGPUTransferBuffer(device_.get(), transferBuffer);
    }
}

GPUTransferBuffer::GPUTransferBuffer(GPUTransferBuffer &&other) noexcept
    : device_(std::move(other.device_)), transferBuffer_(std::exchange(other.transferBuffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTransferBufferCreateInfo{}))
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
    SDL_GPUTransferBuffer *result = get();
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
}

GPUTransferBuffer::Map::Map(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle)
    : data_(SDL_MapGPUTransferBuffer(device.get(), transferBuffer, cycle))
{
    if (data_ != nullptr)
    {
        device_ = device;
        transferBuffer_ = transferBuffer;
        size_ = size;
    }
}

GPUTransferBuffer::Map::~Map()
{
    SDL_GPUTransferBuffer *transferBuffer = transferBuffer_;
    if (data_ != nullptr && device_.get() != nullptr)
    {
        SDL_UnmapGPUTransferBuffer(device_.get(), transferBuffer);
    }
}

} // namespace Sdlx
