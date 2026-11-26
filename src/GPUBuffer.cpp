#include "GPUBuffer.h"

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

GPUBuffer::GPUBuffer(GPUDevice const &device, SDL_GPUBufferCreateInfo const &info) : info_{}
{
    buffer_ = SDL_CreateGPUBuffer(device.get(), &info);
    if (buffer_ != nullptr)
    {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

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

GPUBuffer::~GPUBuffer()
{
    if (SDL_GPUBuffer *buffer = get())
    {
        SDL_ReleaseGPUBuffer(device_.get(), buffer);
    }
}

GPUBuffer::GPUBuffer(GPUBuffer &&other) noexcept
    : device_(std::move(other.device_)), buffer_(std::exchange(other.buffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUBufferCreateInfo{}))
{
}

// Self-move keeps the buffer.
GPUBuffer &GPUBuffer::operator=(GPUBuffer &&other) noexcept
{
    if (this != &other)
    {
        GPUBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUBuffer *GPUBuffer::get() const noexcept
{
    return device_.get() != nullptr ? buffer_ : nullptr;
}

GPUDevice GPUBuffer::getDevice() const noexcept
{
    return device_;
}

SDL_GPUBuffer *GPUBuffer::release() noexcept
{
    SDL_GPUBuffer *result = get();
    buffer_ = nullptr;
    info_ = SDL_GPUBufferCreateInfo{};
    device_.reset();
    return result;
}

void GPUBuffer::reset() noexcept
{
    GPUBuffer empty;
    swap(empty);
}

void GPUBuffer::reset(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept
{
    if (buffer != buffer_)
    {
        GPUBuffer adopted(device, buffer, info);
        swap(adopted);
    }
}

void GPUBuffer::swap(GPUBuffer &other) noexcept
{
    device_.swap(other.device_);
    std::swap(buffer_, other.buffer_);
    std::swap(info_, other.info_);
}

void GPUBuffer::setName(char const *name)
{
    if (SDL_GPUBuffer *buffer = get())
    {
        SDL_SetGPUBufferName(device_.get(), buffer, name);
    }
}

} // namespace Sdlx
