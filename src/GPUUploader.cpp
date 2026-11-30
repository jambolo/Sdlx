#include "GPUUploader.h"

#include "GPUBuffer.h"
#include "GPUCommandBuffer.h"
#include "GPUCopyPass.h"
#include "GPUTexture.h"

#include <algorithm>
#include <cstring>
#include <numeric>
#include <utility>

namespace Sdlx
{

namespace
{

Uint64 alignUp(Uint64 value, Uint64 alignment) noexcept
{
    return (value + alignment - 1) / alignment * alignment;
}

Uint32 shifted(Uint32 value, Uint32 level) noexcept
{
    return level >= 32 ? 1u : std::max(1u, value >> level);
}

} // anonymous namespace

GPUUploader::GPUUploader(GPUDevice const &device, Uint32 chunkSize) : device_(device), chunkSize_(chunkSize) {}

GPUUploader::GPUUploader() noexcept = default;

GPUUploader::~GPUUploader() = default;

GPUUploader::GPUUploader(GPUUploader &&other) noexcept
    : device_(std::move(other.device_)), chunkSize_(other.chunkSize_),
      transferBuffers_(std::move(other.transferBuffers_)), used_(other.used_), uploads_(std::move(other.uploads_))
{
    other.device_ = GPUDevice();
    other.transferBuffers_.clear();
    other.uploads_.clear();
    other.used_ = 0;
}

GPUUploader &GPUUploader::operator=(GPUUploader &&other) noexcept
{
    if (this != &other)
    {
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

bool GPUUploader::reserve(Uint64 size, Uint32 alignment, std::size_t &index, Uint32 &offset, bool &created)
{
    created = false;
    if (!transferBuffers_.empty())
    {
        Uint64 const aligned = alignUp(used_, alignment);
        if (aligned + size <= Uint64(transferBuffers_.back().getInfo().size))
        {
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
    if (!transferBuffer)
    {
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
                        Uint32 size, Uint32 srcPitch, Uint32 rowBytes, Uint32 rows)
{
    bool ok = false;
    {
        auto map = transferBuffers_[index].map(false);
        if (map)
        {
            Uint8 *destination = static_cast<Uint8 *>(map.data()) + offset;
            if (rows == 0)
            {
                std::memcpy(destination, source, size);
            }
            else
            {
                for (Uint32 r = 0; r < rows; ++r)
                {
                    std::memcpy(destination + std::size_t(r) * rowBytes,
                                static_cast<Uint8 const *>(source) + std::size_t(r) * srcPitch, rowBytes);
                }
            }
            ok = true;
        }
    }
    if (!ok)
    {
        if (created)
        {
            transferBuffers_.pop_back();
        }
        used_ = previousUsed;
    }
    return ok;
}

bool GPUUploader::queueBuffer(GPUBuffer const &destination, Uint32 destinationOffset, void const *data, Uint32 size,
                              bool cycle)
{
    if (!device_)
    {
        return SDL_SetError("Invalid GPU device");
    }
    if (!destination)
    {
        return SDL_InvalidParamError("destination");
    }
    if (destination.getDevice().get() != device_.get())
    {
        return SDL_SetError("The buffer belongs to another GPU device");
    }
    if (size == 0)
    {
        return true;
    }
    if (data == nullptr)
    {
        return SDL_InvalidParamError("data");
    }
    SDL_GPUBufferCreateInfo const info = destination.getInfo();
    if (info.size != 0 && Uint64(destinationOffset) + size > info.size)
    {
        return SDL_SetError("The upload doesn't fit in the buffer");
    }
    Uint32 const previousUsed = used_;
    std::size_t index = 0;
    Uint32 offset = 0;
    bool created = false;
    if (!reserve(size, 16, index, offset, created))
    {
        return false;
    }
    if (!write(index, offset, created, previousUsed, data, size, 0, 0, 0))
    {
        return false;
    }
    uploads_.push_back(Upload{false, index, offset, destination.get(), destinationOffset, size, nullptr, {}, cycle});
    return true;
}

bool GPUUploader::queueTexture(GPUTexture const &destination, SDL_GPUTextureRegion const &region, void const *pixels,
                               Uint32 pitch, bool cycle)
{
    if (!device_)
    {
        return SDL_SetError("Invalid GPU device");
    }
    if (!destination)
    {
        return SDL_InvalidParamError("destination");
    }
    if (destination.getDevice().get() != device_.get())
    {
        return SDL_SetError("The texture belongs to another GPU device");
    }
    SDL_GPUTextureCreateInfo const info = destination.getInfo();
    SDL_GPUTextureFormat const format = info.format;
    if (format == SDL_GPU_TEXTUREFORMAT_INVALID)
    {
        return SDL_SetError("The texture's format is unknown");
    }
    if (region.w == 0 || region.h == 0 || region.d == 0)
    {
        return SDL_SetError("The region is empty");
    }
    if (pixels == nullptr)
    {
        return SDL_InvalidParamError("pixels");
    }
    Uint32 const mipW = shifted(info.width, region.mip_level);
    Uint32 const mipH = shifted(info.height, region.mip_level);
    Uint32 const mipD = info.type == SDL_GPU_TEXTURETYPE_3D ? shifted(info.layer_count_or_depth, region.mip_level) : 1u;
    bool outside = region.mip_level >= info.num_levels || Uint64(region.x) + region.w > mipW ||
                   Uint64(region.y) + region.h > mipH || Uint64(region.z) + region.d > mipD;
    if (info.type == SDL_GPU_TEXTURETYPE_2D_ARRAY || info.type == SDL_GPU_TEXTURETYPE_CUBE ||
        info.type == SDL_GPU_TEXTURETYPE_CUBE_ARRAY)
    {
        outside = outside || region.layer >= info.layer_count_or_depth;
    }
    else
    {
        outside = outside || region.layer != 0;
    }
    if (outside)
    {
        return SDL_SetError("The region is outside the texture");
    }
    Uint32 const rowBytes = GPUTexture::calculateFormatSize(format, region.w, 1, 1);
    // Block rows, computed from one column of blocks so that the product can not overflow Uint32
    Uint32 const rows =
        GPUTexture::calculateFormatSize(format, 1, region.h, 1) / GPUTexture::getFormatTexelBlockSize(format);
    Uint64 const size = Uint64(rowBytes) * rows * region.d;
    if (size > SDL_MAX_UINT32)
    {
        return SDL_SetError("The upload is too large");
    }
    Uint32 const srcPitch = pitch ? pitch : rowBytes;
    if (pitch != 0 && pitch < rowBytes)
    {
        return SDL_InvalidParamError("pitch");
    }
    Uint32 const alignment = std::lcm(GPUTexture::getFormatTexelBlockSize(format), 512u);
    Uint32 const previousUsed = used_;
    std::size_t index = 0;
    Uint32 offset = 0;
    bool created = false;
    if (!reserve(size, alignment, index, offset, created))
    {
        return false;
    }
    if (!write(index, offset, created, previousUsed, pixels, static_cast<Uint32>(size), srcPitch, rowBytes,
               rows * region.d))
    {
        return false;
    }
    SDL_GPUTextureRegion stored = region;
    stored.texture = destination.get();
    uploads_.push_back(
        Upload{true, index, offset, nullptr, 0, static_cast<Uint32>(size), destination.get(), stored, cycle});
    return true;
}

bool GPUUploader::record(GPUCommandBuffer &commandBuffer)
{
    if (!device_)
    {
        return SDL_SetError("Invalid GPU device");
    }
    if (!commandBuffer)
    {
        return SDL_InvalidParamError("commandBuffer");
    }
    if (commandBuffer.getDevice().get() != device_.get())
    {
        return SDL_SetError("The command buffer belongs to another GPU device");
    }
    if (uploads_.empty())
    {
        return true;
    }
    GPUCopyPass pass(commandBuffer);
    if (!pass)
    {
        return false;
    }
    for (Upload const &u : uploads_)
    {
        GPUTransferBuffer const &tb = transferBuffers_[u.transferBuffer];
        if (u.isTexture)
        {
            pass.uploadToTexture(SDL_GPUTextureTransferInfo{tb.get(), u.offset, u.region.w, u.region.h}, u.region,
                                 u.cycle);
        }
        else
        {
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

bool GPUUploader::submit()
{
    if (!device_)
    {
        return SDL_SetError("Invalid GPU device");
    }
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    if (!commands || !record(commands))
    {
        return false;
    }
    return commands.submit();
}

GPUFence GPUUploader::submitAndAcquireFence()
{
    if (!device_)
    {
        SDL_SetError("Invalid GPU device");
        return GPUFence();
    }
    GPUCommandBuffer commands = device_.acquireCommandBuffer();
    if (!commands || !record(commands))
    {
        return GPUFence();
    }
    return commands.submitAndAcquireFence();
}

bool GPUUploader::submitAndWait()
{
    GPUFence fence = submitAndAcquireFence();
    return fence && fence.wait();
}

void GPUUploader::clear() noexcept
{
    uploads_.clear();
    transferBuffers_.clear();
    used_ = 0;
}

} // namespace Sdlx
