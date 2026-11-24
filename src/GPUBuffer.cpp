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

GPUBuffer::GPUBuffer(SDL_GPUDevice *device, SDL_GPUBufferCreateInfo const &info)
    : device_(device), buffer_(SDL_CreateGPUBuffer(device, &info)), info_(withoutProperties(info))
{
    if (buffer_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUBufferCreateInfo{};
    }
}

GPUBuffer::GPUBuffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept
    : device_(buffer != nullptr ? device : nullptr), buffer_(buffer),
      info_(buffer != nullptr ? withoutProperties(info) : SDL_GPUBufferCreateInfo{})
{
}

GPUBuffer::GPUBuffer(GPUBuffer &&other) noexcept : device_(other.device_), buffer_(other.buffer_), info_(other.info_)
{
    other.device_ = nullptr;
    other.buffer_ = nullptr;
    other.info_ = SDL_GPUBufferCreateInfo{};
}

// Self-move leaves the buffer alone: reset does nothing when given the buffer it already holds.
GPUBuffer &GPUBuffer::operator=(GPUBuffer &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUBufferCreateInfo const info = other.info_;
        SDL_GPUBuffer *buffer = other.release();
        reset(device, buffer, info);
    }
    return *this;
}

SDL_GPUBuffer *GPUBuffer::release() noexcept
{
    SDL_GPUBuffer *buffer = buffer_;
    device_ = nullptr;
    buffer_ = nullptr;
    info_ = SDL_GPUBufferCreateInfo{};
    return buffer;
}

void GPUBuffer::reset(SDL_GPUDevice *device /* = nullptr */, SDL_GPUBuffer *buffer /* = nullptr */,
                      SDL_GPUBufferCreateInfo const &info /* = {} */) noexcept
{
    if (buffer != buffer_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUBuffer *oldBuffer = buffer_;
        device_ = buffer != nullptr ? device : nullptr;
        buffer_ = buffer;
        info_ = buffer != nullptr ? withoutProperties(info) : SDL_GPUBufferCreateInfo{};
        destroy(oldDevice, oldBuffer);
    }
}

void GPUBuffer::swap(GPUBuffer &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(buffer_, other.buffer_);
    std::swap(info_, other.info_);
}

void GPUBuffer::setName(char const *name)
{
    if (buffer_ != nullptr)
    {
        SDL_SetGPUBufferName(device_, buffer_, name);
    }
}

void GPUBuffer::destroy(SDL_GPUDevice *device, SDL_GPUBuffer *buffer) noexcept
{
    if (buffer != nullptr)
    {
        SDL_ReleaseGPUBuffer(device, buffer);
    }
}

} // namespace Sdlx
