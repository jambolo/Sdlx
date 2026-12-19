#include "GPUBuffer.h"

#include "GPUUploader.h"

#include <cstdint>
#include <utility>

namespace {

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUBufferCreateInfo withoutProperties(SDL_GPUBufferCreateInfo info) noexcept {
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx {

//! @details The buffer is exactly as large as the data. The data is copied before the function returns, so it can be
//! freed afterward. The upload is submitted to the GPU but not waited for: command buffers acquired afterward see the
//! data.
//!
//! @param device The device that creates the buffer
//! @param usage The usage flags of the buffer, combined with |
//! @param data The data to copy into the buffer; it must not be nullptr
//! @param size The size of the buffer and of the data, in bytes; it must not be 0
//! @return The buffer, or an empty GPUBuffer on failure; call SDL_GetError for the reason.
//! @see SDL_CreateGPUBuffer, SDL_UploadToGPUBuffer
GPUBuffer GPUBuffer::createWithData(GPUDevice const &device, GPUBuffer::UsageFlags usage, void const *data,
                                    std::uint32_t size) {
    if (!device) {
        SDL_SetError("Invalid GPU device");
        return GPUBuffer();
    }
    if (size == 0) {
        SDL_InvalidParamError("size");
        return GPUBuffer();
    }
    if (data == nullptr) {
        SDL_InvalidParamError("data");
        return GPUBuffer();
    }
    GPUBuffer buffer(device, SDL_GPUBufferCreateInfo{static_cast<SDL_GPUBufferUsageFlags>(usage), size, 0});
    if (!buffer) {
        return GPUBuffer();
    }
    GPUUploader uploader(device, size);
    if (!uploader.queueBuffer(buffer, 0, data, size) || !uploader.submit()) {
        return GPUBuffer();
    }
    return buffer;
}

//! @details The contents of the buffer are undefined until they are written. Some combinations of usage flags are
//! invalid; for example, a buffer can't be both a vertex and an index buffer. GPUDevice::createBuffer does the same.
//!
//! On failure, the GPUBuffer is empty; call SDL_GetError for the reason.
//!
//! @param device The device that creates the buffer
//! @param info The description of the buffer: its usage flags and its size in bytes
//! @note   The data in a storage buffer must follow the std140 layout rules: vec3 and vec4 fields are aligned to 16
//!         bytes.
//! @see SDL_CreateGPUBuffer
GPUBuffer::GPUBuffer(GPUDevice const &device, SDL_GPUBufferCreateInfo const &info) : info_{} {
    buffer_ = SDL_CreateGPUBuffer(device.get(), &info);
    if (buffer_ != nullptr) {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @details The GPUBuffer releases the buffer when it is destroyed. If the buffer is nullptr or the device is empty,
//! the GPUBuffer is empty; a buffer given with an empty device is never released.
//!
//! @param device The device that created the buffer
//! @param buffer The buffer to own, or nullptr
//! @param info The description the buffer was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUBuffer on the buffer afterward.
//! @warning   The device must be the one that created the buffer.
GPUBuffer::GPUBuffer(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept
    : info_{} {
    if (buffer != nullptr && device.get() != nullptr) {
        device_ = device;
        buffer_ = buffer;
        info_ = withoutProperties(info);
    }
}

//! @details get returns nullptr, and every field of getInfo is 0.
GPUBuffer::GPUBuffer() noexcept : info_{} {}

//! @details It releases the buffer, if it holds one. The buffer is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUBuffer
GPUBuffer::~GPUBuffer() {
    if (SDL_GPUBuffer *buffer = get()) {
        SDL_ReleaseGPUBuffer(device_.get(), buffer);
    }
}

//! @details other is left empty.
//! @param other The GPUBuffer to move from
GPUBuffer::GPUBuffer(GPUBuffer &&other) noexcept
    : device_(std::move(other.device_)), buffer_(std::exchange(other.buffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUBufferCreateInfo{})) {}

//! @details The buffer this GPUBuffer held before is released, and other is left empty. Moving a GPUBuffer to itself
//! keeps its buffer.
//! @param other The GPUBuffer to move from
//! @return This GPUBuffer.
GPUBuffer &GPUBuffer::operator=(GPUBuffer &&other) noexcept {
    if (this != &other) {
        GPUBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUBuffer keeps ownership of the buffer, so do not call SDL_ReleaseGPUBuffer on the pointer.
//! @return The buffer, or nullptr if the GPUBuffer is empty.
SDL_GPUBuffer *GPUBuffer::get() const noexcept { return device_.get() != nullptr ? buffer_ : nullptr; }

//! @details The result shares the device with the GPUBuffer. It is empty if the GPUBuffer is empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUBuffer::getDevice() const noexcept { return device_; }

//! @details The GPUBuffer becomes empty and no longer releases the buffer; the caller must release it with
//! SDL_ReleaseGPUBuffer.
//! @warning   SDL_ReleaseGPUBuffer needs the device. Call getDevice before release and keep that GPUDevice until the
//!            buffer is released, because the device may be destroyed when the GPUBuffer lets go of it.
//! @return The buffer, or nullptr if the GPUBuffer was empty.
SDL_GPUBuffer *GPUBuffer::release() noexcept {
    SDL_GPUBuffer *result = get();
    buffer_ = nullptr;
    info_ = SDL_GPUBufferCreateInfo{};
    device_.reset();
    return result;
}

//! @details The buffer is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUBuffer
void GPUBuffer::reset() noexcept {
    GPUBuffer empty;
    swap(empty);
}

//! @details The buffer held before is released. Giving the buffer that the GPUBuffer already holds does nothing. If the
//! new buffer is nullptr or the device is empty, the GPUBuffer becomes empty; a buffer given with an empty device is
//! never released.
//!
//! @param device The device that created the buffer
//! @param buffer The buffer to own, or nullptr
//! @param info The description the buffer was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUBuffer on the buffer afterward.
//! @warning   The device must be the one that created the buffer.
//! @see SDL_ReleaseGPUBuffer
void GPUBuffer::reset(GPUDevice const &device, SDL_GPUBuffer *buffer, SDL_GPUBufferCreateInfo const &info) noexcept {
    if (buffer != buffer_) {
        GPUBuffer adopted(device, buffer, info);
        swap(adopted);
    }
}

//! @details Their devices and descriptions are exchanged too.
//! @param other The GPUBuffer to exchange with
void GPUBuffer::swap(GPUBuffer &other) noexcept {
    device_.swap(other.device_);
    std::swap(buffer_, other.buffer_);
    std::swap(info_, other.info_);
}

//! @details It does nothing if the GPUBuffer is empty.
//! @param name The name, in UTF-8
//! @note   The name may be slow to set, and is ignored by some drivers. Set it once, not every frame.
//! @see SDL_SetGPUBufferName
void GPUBuffer::setName(char const *name) {
    if (SDL_GPUBuffer *buffer = get()) {
        SDL_SetGPUBufferName(device_.get(), buffer, name);
    }
}

} // namespace Sdlx
