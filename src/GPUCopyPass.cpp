#include "GPUCopyPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

GPUCopyPass::GPUCopyPass(GPUCommandBuffer &commandBuffer)
{
    commandBuffer.endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();
    if (commandBuffer.get() != nullptr && state == nullptr)
    {
        return;
    }
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commandBuffer.get());
    if (pass == nullptr)
    {
        return;
    }
    state->copyPass = pass;
    state->openToken = ++state->lastToken;
    token_ = state->openToken;
    copyPass_ = pass;
    state_ = std::move(state);
}

GPUCopyPass::~GPUCopyPass()
{
    if (SDL_GPUCopyPass *pass = get())
    {
        SDL_EndGPUCopyPass(pass);
    }
    untrack();
}

GPUCopyPass::GPUCopyPass(GPUCopyPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      copyPass_(std::exchange(other.copyPass_, nullptr))
{
}

// The moved copy takes the tracking with it, then swaps; self-move leaves the pass alone.
GPUCopyPass &GPUCopyPass::operator=(GPUCopyPass &&other) noexcept
{
    if (this != &other)
    {
        GPUCopyPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUCopyPass *GPUCopyPass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return copyPass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? copyPass_ : nullptr;
}

SDL_GPUCopyPass *GPUCopyPass::release() noexcept
{
    SDL_GPUCopyPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    copyPass_ = nullptr;
    return result;
}

void GPUCopyPass::reset(SDL_GPUCopyPass *copyPass /* = nullptr */) noexcept
{
    if (copyPass != nullptr && copyPass == get())
    {
        return;
    }
    GPUCopyPass taken(copyPass);
    swap(taken);
}

void GPUCopyPass::swap(GPUCopyPass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(copyPass_, other.copyPass_);
}

bool GPUCopyPass::uploadToBuffer(GPUTransferBuffer const &source, Uint32 sourceOffset, GPUBuffer const &destination,
                                 Uint32 destinationOffset, Uint32 size, bool cycle)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr)
    {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr)
    {
        return SDL_InvalidParamError("destination");
    }
    if (source.isMapped())
    {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTransferBufferLocation const location{source.get(), sourceOffset};
    SDL_GPUBufferRegion const bufferRegion{destination.get(), destinationOffset, size};
    SDL_UploadToGPUBuffer(get(), &location, &bufferRegion, cycle);
    return true;
}

bool GPUCopyPass::uploadToTexture(GPUTransferBuffer const &source, SDL_GPUTextureTransferInfo const &layout,
                                  GPUTexture const &destination, SDL_GPUTextureRegion const &region, bool cycle)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr)
    {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr)
    {
        return SDL_InvalidParamError("destination");
    }
    if (source.isMapped())
    {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTextureTransferInfo layoutCopy = layout;
    layoutCopy.transfer_buffer = source.get();
    SDL_GPUTextureRegion regionCopy = region;
    regionCopy.texture = destination.get();
    SDL_UploadToGPUTexture(get(), &layoutCopy, &regionCopy, cycle);
    return true;
}

bool GPUCopyPass::downloadFromBuffer(GPUBuffer const &source, Uint32 sourceOffset, Uint32 size,
                                     GPUTransferBuffer const &destination, Uint32 destinationOffset)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr)
    {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr)
    {
        return SDL_InvalidParamError("destination");
    }
    if (destination.isMapped())
    {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUBufferRegion const bufferRegion{source.get(), sourceOffset, size};
    SDL_GPUTransferBufferLocation const location{destination.get(), destinationOffset};
    SDL_DownloadFromGPUBuffer(get(), &bufferRegion, &location);
    return true;
}

bool GPUCopyPass::downloadFromTexture(GPUTexture const &source, SDL_GPUTextureRegion const &region,
                                      GPUTransferBuffer const &destination, SDL_GPUTextureTransferInfo const &layout)
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr)
    {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr)
    {
        return SDL_InvalidParamError("destination");
    }
    if (destination.isMapped())
    {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTextureRegion regionCopy = region;
    regionCopy.texture = source.get();
    SDL_GPUTextureTransferInfo layoutCopy = layout;
    layoutCopy.transfer_buffer = destination.get();
    SDL_DownloadFromGPUTexture(get(), &regionCopy, &layoutCopy);
    return true;
}

void GPUCopyPass::untrack() noexcept
{
    if (state_ != nullptr && state_->openToken == token_)
    {
        state_->openToken = 0;
        state_->copyPass = nullptr;
    }
}

} // namespace Sdlx
