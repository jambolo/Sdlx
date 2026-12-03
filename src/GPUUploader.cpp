#include "GPUUploader.h"

#include "GPUBuffer.h"
#include "GPUCommandBuffer.h"
#include "GPUCopyPass.h"
#include "GPUTexture.h"

#include <algorithm>
#include <cstring>
#include <numeric>
#include <utility>

namespace Sdlx {

namespace {

Uint64 alignUp(Uint64 value, Uint64 alignment) noexcept { return (value + alignment - 1) / alignment * alignment; }

Uint32 shifted(Uint32 value, Uint32 level) noexcept { return level >= 32 ? 1u : std::max(1u, value >> level); }

} // anonymous namespace

//! @details No transfer buffer is created until data is queued. A larger chunk size means fewer transfer buffers for
//! many small uploads, but more memory held while they are queued.
//!
//! @param device The device that the destinations belong to. If it is empty, so is the uploader.
//! @param chunkSize The size of each transfer buffer, in bytes; 0 sizes each to its first upload
GPUUploader::GPUUploader(GPUDevice const &device, Uint32 chunkSize) : device_(device), chunkSize_(chunkSize) {}

GPUUploader::GPUUploader() noexcept = default;

//! @details The uploads that were queued but never recorded are discarded.
GPUUploader::~GPUUploader() = default;

//! @details other is left empty.
//! @param other The GPUUploader to move from
GPUUploader::GPUUploader(GPUUploader &&other) noexcept
    : device_(std::move(other.device_)), chunkSize_(other.chunkSize_),
      transferBuffers_(std::move(other.transferBuffers_)), used_(other.used_), uploads_(std::move(other.uploads_)) {
    other.device_ = GPUDevice();
    other.transferBuffers_.clear();
    other.uploads_.clear();
    other.used_ = 0;
}

//! @details The uploads queued before, if any, are discarded, and other is left empty. Moving a GPUUploader to itself
//! keeps its uploads.
//!
//! @param other The GPUUploader to move from
//! @return This GPUUploader.
GPUUploader &GPUUploader::operator=(GPUUploader &&other) noexcept {
    if (this != &other) {
        uploads_.clear();
        transferBuffers_.clear();
        device_ = std::move(other.device_);
        chunkSize_ = other.chunkSize_;
        transferBuffers_ = std::move(other.transferBuffers_);
        used_ = other.used_;
        uploads_ = std::move(other.uploads_);
        other.device_ = GPUDevice();
        other.transferBuffers_.clear();
        other.uploads_.clear();
        other.used_ = 0;
    }
    return *this;
}

bool GPUUploader::reserve(Uint64 size, Uint32 alignment, std::size_t &index, Uint32 &offset, bool &created) {
    created = false;
    if (!transferBuffers_.empty()) {
        Uint64 const aligned = alignUp(used_, alignment);
        if (aligned + size <= Uint64(transferBuffers_.back().getInfo().size)) {
            index = transferBuffers_.size() - 1;
            offset = static_cast<Uint32>(aligned);
            used_ = static_cast<Uint32>(aligned + size);
            return true;
        }
    }
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = static_cast<Uint32>(std::max<Uint64>(chunkSize_, size));
    GPUTransferBuffer transferBuffer(device_, info);
    if (!transferBuffer) {
        return false;
    }
    transferBuffers_.push_back(std::move(transferBuffer));
    created = true;
    index = transferBuffers_.size() - 1;
    offset = 0;
    used_ = static_cast<Uint32>(size);
    return true;
}

bool GPUUploader::write(std::size_t index, Uint32 offset, bool created, Uint32 previousUsed, void const *source,
                        Uint32 size, Uint32 srcPitch, Uint32 rowBytes, Uint32 rows) {
    bool ok = false;
    {
        auto map = transferBuffers_[index].map(false);
        if (map) {
            Uint8 *destination = static_cast<Uint8 *>(map.data()) + offset;
            if (rows == 0) {
                std::memcpy(destination, source, size);
            } else {
                for (Uint32 r = 0; r < rows; ++r) {
                    std::memcpy(destination + std::size_t(r) * rowBytes,
                                static_cast<Uint8 const *>(source) + std::size_t(r) * srcPitch, rowBytes);
                }
            }
            ok = true;
        }
    }
    if (!ok) {
        if (created) {
            transferBuffers_.pop_back();
        }
        used_ = previousUsed;
    }
    return ok;
}

//! @details The data is copied into a transfer buffer before the function returns, so it can be reused or freed
//! afterward. It reaches the buffer when the uploads are recorded and their command buffer runs.
//!
//! It fails if the uploader or the destination is empty, if the buffer belongs to another device, if data is nullptr,
//! or if the upload doesn't fit in the buffer (when the buffer's size is known; see GPUBuffer::getInfo). On failure,
//! nothing is queued.
//!
//! @param destination The buffer
//! @param destinationOffset The offset in the buffer, in bytes
//! @param data The data
//! @param size The size of the data in bytes; 0 queues nothing and succeeds
//! @param cycle true to give the buffer new memory if commands submitted earlier still use it, so they keep the old
//! contents; the parts of the buffer that the upload doesn't cover are then undefined
//! @return true if the upload was queued (or size is 0), false on failure; call SDL_GetError for the reason.
//! @see SDL_MapGPUTransferBuffer
bool GPUUploader::queueBuffer(GPUBuffer const &destination, Uint32 destinationOffset, void const *data, Uint32 size,
                              bool cycle) {
    if (!device_) {
        return SDL_SetError("Invalid GPU device");
    }
    if (!destination) {
        return SDL_InvalidParamError("destination");
    }
    if (destination.getDevice().get() != device_.get()) {
        return SDL_SetError("The buffer belongs to another GPU device");
    }
    if (size == 0) {
        return true;
    }
    if (data == nullptr) {
        return SDL_InvalidParamError("data");
    }
    SDL_GPUBufferCreateInfo const info = destination.getInfo();
    if (info.size != 0 && Uint64(destinationOffset) + size > info.size) {
        return SDL_SetError("The upload doesn't fit in the buffer");
    }
    Uint32 const previousUsed = used_;
    std::size_t index = 0;
    Uint32 offset = 0;
    bool created = false;
    if (!reserve(size, 16, index, offset, created)) {
        return false;
    }
    if (!write(index, offset, created, previousUsed, data, size, 0, 0, 0)) {
        return false;
    }
    uploads_.push_back(Upload{false, index, offset, destination.get(), destinationOffset, size, nullptr, {}, cycle});
    return true;
}

//! @details The pixels are copied into a transfer buffer before the function returns, so they can be reused or freed
//! afterward. They reach the texture when the uploads are recorded and their command buffer runs. The pixels must be
//! in the texture's format.
//!
//! It fails if the uploader or the destination is empty, if the texture belongs to another device, if its format isn't
//! known (a texture that the GPUTexture was given without its description), if the region is empty or outside the
//! texture, if pixels is nullptr, if the upload is 4 GiB or more, or if the pitch is smaller than a row. On failure,
//! nothing is queued.
//!
//! @param destination The texture
//! @param region The region to fill: the mip level, the layer, and the position and size in texels; its texture field
//! is ignored
//! @param pixels The pixels
//! @param pitch The size of a row of pixels (or of texel blocks) in bytes, or 0 for tightly packed rows
//! @param cycle true to give the texture new memory if commands submitted earlier still use it, so they keep the old
//! contents; the parts of the texture that the upload doesn't cover are then undefined
//! @return true if the upload was queued, false on failure; call SDL_GetError for the reason.
//! @see SDL_MapGPUTransferBuffer
bool GPUUploader::queueTexture(GPUTexture const &destination, SDL_GPUTextureRegion const &region, void const *pixels,
                               Uint32 pitch, bool cycle) {
    if (!device_) {
        return SDL_SetError("Invalid GPU device");
    }
    if (!destination) {
        return SDL_InvalidParamError("destination");
    }
    if (destination.getDevice().get() != device_.get()) {
        return SDL_SetError("The texture belongs to another GPU device");
    }
    SDL_GPUTextureCreateInfo const info = destination.getInfo();
    SDL_GPUTextureFormat const format = info.format;
    if (format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        return SDL_SetError("The texture's format is unknown");
    }
    if (region.w == 0 || region.h == 0 || region.d == 0) {
        return SDL_SetError("The region is empty");
    }
    if (pixels == nullptr) {
        return SDL_InvalidParamError("pixels");
    }
    Uint32 const mipW = shifted(info.width, region.mip_level);
    Uint32 const mipH = shifted(info.height, region.mip_level);
    Uint32 const mipD = info.type == SDL_GPU_TEXTURETYPE_3D ? shifted(info.layer_count_or_depth, region.mip_level) : 1u;
    bool outside = region.mip_level >= info.num_levels || Uint64(region.x) + region.w > mipW ||
                   Uint64(region.y) + region.h > mipH || Uint64(region.z) + region.d > mipD;
    if (info.type == SDL_GPU_TEXTURETYPE_2D_ARRAY || info.type == SDL_GPU_TEXTURETYPE_CUBE ||
        info.type == SDL_GPU_TEXTURETYPE_CUBE_ARRAY) {
        outside = outside || region.layer >= info.layer_count_or_depth;
    } else {
        outside = outside || region.layer != 0;
    }
    if (outside) {
        return SDL_SetError("The region is outside the texture");
    }
    Uint32 const rowBytes = GPUTexture::calculateFormatSize(format, region.w, 1, 1);
    // Block rows, computed from one column of blocks so that the product can not overflow Uint32
    Uint32 const rows =
        GPUTexture::calculateFormatSize(format, 1, region.h, 1) / GPUTexture::getFormatTexelBlockSize(format);
    Uint64 const size = Uint64(rowBytes) * rows * region.d;
    if (size > SDL_MAX_UINT32) {
        return SDL_SetError("The upload is too large");
    }
    Uint32 const srcPitch = pitch ? pitch : rowBytes;
    if (pitch != 0 && pitch < rowBytes) {
        return SDL_InvalidParamError("pitch");
    }
    Uint32 const alignment = std::lcm(GPUTexture::getFormatTexelBlockSize(format), 512u);
    Uint32 const previousUsed = used_;
    std::size_t index = 0;
    Uint32 offset = 0;
    bool created = false;
    if (!reserve(size, alignment, index, offset, created)) {
        return false;
    }
    if (!write(index, offset, created, previousUsed, pixels, static_cast<Uint32>(size), srcPitch, rowBytes,
               rows * region.d)) {
        return false;
    }
    SDL_GPUTextureRegion stored = region;
    stored.texture = destination.get();
    uploads_.push_back(
        Upload{true, index, offset, nullptr, 0, static_cast<Uint32>(size), destination.get(), stored, cycle});
    return true;
}

//! @details The uploads are recorded, in the order they were queued, in one copy pass at the current point of the
//! command buffer; the GPURenderPass or GPUCopyPass that is open on it, if any, is ended first. Record them before the
//! drawing that uses the data. With nothing queued, nothing is recorded. The data reaches the destinations when the
//! command buffer is submitted and runs.
//!
//! On success, the queue is emptied and the uploader is ready for the next batch. It fails if the uploader or the
//! command buffer is empty, or if the command buffer belongs to another device; the queue is then kept.
//!
//! @code{.cpp}
//! GPUCommandBuffer commands = device.acquireCommandBuffer();
//! uploader.record(commands); // before the render pass that uses the data
//! GPURenderPass pass = commands.beginRenderPass(&colorTarget, 1);
//! @endcode
//!
//! @param commandBuffer The command buffer to record in
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning   Every destination must stay alive until record has returned.
//! @see SDL_UploadToGPUBuffer, SDL_UploadToGPUTexture
bool GPUUploader::record(GPUCommandBuffer &commandBuffer) {
    if (!device_) {
        return SDL_SetError("Invalid GPU device");
    }
    if (!commandBuffer) {
        return SDL_InvalidParamError("commandBuffer");
    }
    if (commandBuffer.getDevice().get() != device_.get()) {
        return SDL_SetError("The command buffer belongs to another GPU device");
    }
    if (uploads_.empty()) {
        return true;
    }
    GPUCopyPass pass(commandBuffer);
    if (!pass) {
        return false;
    }
    for (Upload const &u : uploads_) {
        GPUTransferBuffer const &tb = transferBuffers_[u.transferBuffer];
        if (u.isTexture) {
            pass.uploadToTexture(SDL_GPUTextureTransferInfo{tb.get(), u.offset, u.region.w, u.region.h}, u.region,
                                 u.cycle);
        } else {
            pass.uploadToBuffer(SDL_GPUTransferBufferLocation{tb.get(), u.offset},
                                SDL_GPUBufferRegion{u.buffer, u.bufferOffset, u.size}, u.cycle);
        }
    }
    pass.end();
    uploads_.clear();
    transferBuffers_.clear();
    used_ = 0;
    return true;
}

//! @details It acquires a command buffer from the uploader's device, records the uploads in it as record does, and
//! submits it, even with nothing queued. It doesn't wait for the GPU: command buffers acquired afterward see the
//! uploaded data. If recording fails, the queue is kept and nothing is submitted.
//!
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @see SDL_AcquireGPUCommandBuffer, SDL_SubmitGPUCommandBuffer
bool GPUUploader::submit() {
    if (!device_) {
        return SDL_SetError("Invalid GPU device");
    }
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    if (!commands || !record(commands)) {
        return false;
    }
    return commands.submit();
}

//! @details It does what submit does, and returns the fence of the command buffer, which is signaled when the GPU has
//! finished the uploads. Wait for the fence (see GPUFence) before relying on the uploads being complete, for example
//! before reading the data back.
//!
//! @return The fence, or an empty GPUFence on failure; call SDL_GetError for the reason.
//! @see SDL_AcquireGPUCommandBuffer, SDL_SubmitGPUCommandBufferAndAcquireFence
GPUFence GPUUploader::submitAndAcquireFence() {
    if (!device_) {
        SDL_SetError("Invalid GPU device");
        return GPUFence();
    }
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    if (!commands || !record(commands)) {
        return GPUFence();
    }
    return commands.submitAndAcquireFence();
}

//! @details It does what submit does, then blocks the calling thread until the GPU has finished the uploads.
//!
//! @return true once the GPU has finished, false on failure; call SDL_GetError for the reason.
//! @see SDL_SubmitGPUCommandBufferAndAcquireFence, SDL_WaitForGPUFences
bool GPUUploader::submitAndWait() {
    GPUFence fence = submitAndAcquireFence();
    return fence && fence.wait();
}

//! @details The data copied for them is dropped and the transfer buffers are released. Nothing is uploaded, and the
//! destinations no longer need to stay alive. The uploader keeps its device and can be used for the next batch.
void GPUUploader::clear() noexcept {
    uploads_.clear();
    transferBuffers_.clear();
    used_ = 0;
}

} // namespace Sdlx
