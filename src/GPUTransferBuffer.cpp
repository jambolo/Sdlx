#include "GPUTransferBuffer.h"

#include <cstdint>
#include <new>
#include <utility>

namespace {

// Returns a copy of a description without its properties, which the caller may destroy.
SDL_GPUTransferBufferCreateInfo withoutProperties(SDL_GPUTransferBufferCreateInfo info) noexcept {
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx {

//! @details An upload transfer buffer is written by the application and read by copies to the GPU; a download
//! transfer buffer is written by copies from the GPU and read by the application. GPUDevice::createTransferBuffer does
//! the same.
//!
//! On failure, the GPUTransferBuffer is empty; call SDL_GetError for the reason.
//!
//! @param device The device that creates the transfer buffer
//! @param info The description of the transfer buffer: its usage, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD or
//! SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, and its size in bytes
//! @see SDL_CreateGPUTransferBuffer
GPUTransferBuffer::GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBufferCreateInfo const &info)
    : transferBuffer_(SDL_CreateGPUTransferBuffer(device.get(), &info)), info_{} {
    if (transferBuffer_ != nullptr) {
        device_ = device;
        info_ = withoutProperties(info);
    }
}

//! @details The GPUTransferBuffer releases the transfer buffer when it is destroyed. If the transfer buffer is nullptr
//! or the device is empty, the GPUTransferBuffer is empty; a transfer buffer given with an empty device is never
//! released.
//!
//! @param device The device that created the transfer buffer
//! @param transferBuffer The transfer buffer to own, or nullptr
//! @param info The description the transfer buffer was created with, returned by getInfo; leave it out if it isn't
//! known. Map::size returns its size.
//! @warning   Do not call SDL_ReleaseGPUTransferBuffer on the transfer buffer afterward.
//! @warning   The device must be the one that created the transfer buffer.
GPUTransferBuffer::GPUTransferBuffer(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                                     SDL_GPUTransferBufferCreateInfo const &info) noexcept
    : info_{} {
    if (transferBuffer != nullptr && device.get() != nullptr) {
        device_ = device;
        transferBuffer_ = transferBuffer;
        info_ = withoutProperties(info);
    }
}

//! @details get returns nullptr, and every field of getInfo is 0.
GPUTransferBuffer::GPUTransferBuffer() noexcept : info_{} {}

//! @details It releases the transfer buffer, if it holds one; the transfer buffer is freed once the GPU has finished
//! with it. If a Map of it holds a mapping, the transfer buffer is unmapped first and the Map becomes empty.
//! @see SDL_ReleaseGPUTransferBuffer, SDL_UnmapGPUTransferBuffer
GPUTransferBuffer::~GPUTransferBuffer() {
    unmap();
    if (SDL_GPUTransferBuffer *transferBuffer = get()) {
        SDL_ReleaseGPUTransferBuffer(device_.get(), transferBuffer);
    }
}

//! @details other is left empty. A Map of the transfer buffer is unaffected.
//! @param other The GPUTransferBuffer to move from
GPUTransferBuffer::GPUTransferBuffer(GPUTransferBuffer &&other) noexcept
    : device_(std::move(other.device_)), transferBuffer_(std::exchange(other.transferBuffer_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUTransferBufferCreateInfo{})), mapState_(std::move(other.mapState_)) {}

//! @details The transfer buffer this GPUTransferBuffer held before is released, as by the destructor, and other is
//! left empty. Moving a GPUTransferBuffer to itself keeps its transfer buffer.
//! @param other The GPUTransferBuffer to move from
//! @return This GPUTransferBuffer.
GPUTransferBuffer &GPUTransferBuffer::operator=(GPUTransferBuffer &&other) noexcept {
    if (this != &other) {
        GPUTransferBuffer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUTransferBuffer keeps ownership of the transfer buffer, so do not call SDL_ReleaseGPUTransferBuffer
//! on the pointer.
//! @return The transfer buffer, or nullptr if the GPUTransferBuffer is empty.
SDL_GPUTransferBuffer *GPUTransferBuffer::get() const noexcept {
    return device_.get() != nullptr ? transferBuffer_ : nullptr;
}

//! @details The result shares the device with the GPUTransferBuffer. It is empty if the GPUTransferBuffer is empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUTransferBuffer::getDevice() const noexcept { return device_; }

//! @details The GPUTransferBuffer becomes empty and no longer releases the transfer buffer; the caller must release
//! it with SDL_ReleaseGPUTransferBuffer. If a Map of it holds a mapping, the transfer buffer is unmapped first and the
//! Map becomes empty.
//! @warning    SDL_ReleaseGPUTransferBuffer needs the device. Call getDevice before release and keep that GPUDevice
//!             until the transfer buffer is released, because the device may be destroyed when the
//!             GPUTransferBuffer lets go of it.
//! @return The transfer buffer, or nullptr if the GPUTransferBuffer was empty.
SDL_GPUTransferBuffer *GPUTransferBuffer::release() noexcept {
    unmap();
    SDL_GPUTransferBuffer *result = get();
    mapState_.reset();
    transferBuffer_ = nullptr;
    info_ = SDL_GPUTransferBufferCreateInfo{};
    device_.reset();
    return result;
}

//! @details The transfer buffer is released as by the destructor: a Map of it becomes empty, and the transfer buffer is
//! freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUTransferBuffer
void GPUTransferBuffer::reset() noexcept {
    GPUTransferBuffer empty;
    swap(empty);
}

//! @details The transfer buffer held before is released, as by the destructor. Giving the transfer buffer that the
//! GPUTransferBuffer already holds does nothing. If the new transfer buffer is nullptr or the device is empty, the
//! GPUTransferBuffer becomes empty; a transfer buffer given with an empty device is never released.
//!
//! @param device The device that created the transfer buffer
//! @param transferBuffer The transfer buffer to own, or nullptr
//! @param info The description the transfer buffer was created with, returned by getInfo; leave it out if it isn't
//! known. Map::size returns its size.
//! @warning   Do not call SDL_ReleaseGPUTransferBuffer on the transfer buffer afterward.
//! @warning   The device must be the one that created the transfer buffer.
void GPUTransferBuffer::reset(GPUDevice const &device, SDL_GPUTransferBuffer *transferBuffer,
                              SDL_GPUTransferBufferCreateInfo const &info /* = {} */) noexcept {
    if (transferBuffer != transferBuffer_) {
        GPUTransferBuffer adopted(device, transferBuffer, info);
        swap(adopted);
    }
}

//! @details Their devices, descriptions and mappings are exchanged too: a Map stays with its transfer buffer.
//! @param other The GPUTransferBuffer to exchange with
void GPUTransferBuffer::swap(GPUTransferBuffer &other) noexcept {
    device_.swap(other.device_);
    std::swap(transferBuffer_, other.transferBuffer_);
    std::swap(info_, other.info_);
    mapState_.swap(other.mapState_);
}

//! @details The transfer buffer is mapped while a Map made by map holds a mapping of it. It returns false if the
//! GPUTransferBuffer is empty.
//! @return true if the transfer buffer is mapped.
bool GPUTransferBuffer::isMapped() const noexcept {
    return get() != nullptr && mapState_ != nullptr && mapState_->mappedToken != 0;
}

// Unmaps the transfer buffer if a Map of it is live.
void GPUTransferBuffer::unmap() noexcept {
    if (isMapped()) {
        SDL_UnmapGPUTransferBuffer(device_.get(), get());
        mapState_->mappedToken = 0;
    }
}

GPUTransferBuffer::Map::Map(GPUTransferBuffer &transferBuffer, bool cycle) {
    SDL_GPUTransferBuffer *raw = transferBuffer.get();
    if (raw != nullptr && transferBuffer.isMapped()) {
        SDL_SetError("The transfer buffer is already mapped");
        return;
    }
    if (raw != nullptr && transferBuffer.mapState_ == nullptr) {
        try {
            transferBuffer.mapState_ = std::make_shared<MapState>();
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            return;
        }
    }
    void *data = SDL_MapGPUTransferBuffer(transferBuffer.device_.get(), raw, cycle);
    if (data == nullptr) {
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

//! @details The transfer buffer is unmapped, unless the Map is empty.
GPUTransferBuffer::Map::~Map() {
    if (live()) {
        SDL_GPUTransferBuffer *transferBuffer = transferBuffer_;
        SDL_UnmapGPUTransferBuffer(device_.get(), transferBuffer);
        state_->mappedToken = 0;
    }
}

// Returns true if the mapping succeeded and neither unmapped nor quit since.
bool GPUTransferBuffer::Map::live() const noexcept {
    return data_ != nullptr && state_ != nullptr && state_->mappedToken == token_ && device_.get() != nullptr;
}

//! @details The memory is the whole transfer buffer: write to it for an upload transfer buffer, and read from it for a
//! download transfer buffer. The pointer is valid only while the Map holds a mapping.
//! @return The mapped memory, or nullptr if the Map is empty.
void *GPUTransferBuffer::Map::data() const noexcept { return live() ? data_ : nullptr; }

//! @details The size is the one in the transfer buffer's description (see GPUTransferBuffer::getInfo), so it is 0 for
//! a transfer buffer that the GPUTransferBuffer was given without its description.
//! @return The size in bytes, or 0 if it isn't known or the Map is empty.
std::uint32_t GPUTransferBuffer::Map::size() const noexcept { return live() ? size_ : 0; }

} // namespace Sdlx
