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

GPUTransferBuffer::GPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBufferCreateInfo const &info)
    : device_(device), transferBuffer_(SDL_CreateGPUTransferBuffer(device, &info)), info_(withoutProperties(info))
{
    if (transferBuffer_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUTransferBufferCreateInfo{};
    }
}

GPUTransferBuffer::GPUTransferBuffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer,
                                     SDL_GPUTransferBufferCreateInfo const &info) noexcept
    : device_(transferBuffer != nullptr ? device : nullptr), transferBuffer_(transferBuffer),
      info_(transferBuffer != nullptr ? withoutProperties(info) : SDL_GPUTransferBufferCreateInfo{})
{
}

GPUTransferBuffer::GPUTransferBuffer(GPUTransferBuffer &&other) noexcept
    : device_(other.device_), transferBuffer_(other.transferBuffer_), info_(other.info_)
{
    other.device_ = nullptr;
    other.transferBuffer_ = nullptr;
    other.info_ = SDL_GPUTransferBufferCreateInfo{};
}

// Self-move leaves the transfer buffer alone: reset does nothing when given the transfer buffer it already holds.
GPUTransferBuffer &GPUTransferBuffer::operator=(GPUTransferBuffer &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUTransferBufferCreateInfo const info = other.info_;
        SDL_GPUTransferBuffer *transferBuffer = other.release();
        reset(device, transferBuffer, info);
    }
    return *this;
}

SDL_GPUTransferBuffer *GPUTransferBuffer::release() noexcept
{
    SDL_GPUTransferBuffer *transferBuffer = transferBuffer_;
    device_ = nullptr;
    transferBuffer_ = nullptr;
    info_ = SDL_GPUTransferBufferCreateInfo{};
    return transferBuffer;
}

void GPUTransferBuffer::reset(SDL_GPUDevice *device /* = nullptr */,
                              SDL_GPUTransferBuffer *transferBuffer /* = nullptr */,
                              SDL_GPUTransferBufferCreateInfo const &info /* = {} */) noexcept
{
    if (transferBuffer != transferBuffer_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUTransferBuffer *oldTransferBuffer = transferBuffer_;
        device_ = transferBuffer != nullptr ? device : nullptr;
        transferBuffer_ = transferBuffer;
        info_ = transferBuffer != nullptr ? withoutProperties(info) : SDL_GPUTransferBufferCreateInfo{};
        destroy(oldDevice, oldTransferBuffer);
    }
}

void GPUTransferBuffer::swap(GPUTransferBuffer &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(transferBuffer_, other.transferBuffer_);
    std::swap(info_, other.info_);
}

void GPUTransferBuffer::destroy(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer) noexcept
{
    if (transferBuffer != nullptr)
    {
        SDL_ReleaseGPUTransferBuffer(device, transferBuffer);
    }
}

GPUTransferBuffer::Map::Map(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transferBuffer, Uint32 size, bool cycle)
    : data_(SDL_MapGPUTransferBuffer(device, transferBuffer, cycle))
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
    if (data_ != nullptr)
    {
        SDL_UnmapGPUTransferBuffer(device_, transferBuffer_);
    }
}

} // namespace Sdlx
