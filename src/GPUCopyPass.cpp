#include "GPUCopyPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"

#include <utility>

namespace Sdlx
{

//! @details It ends the buffer's open pass first. On failure, the GPUCopyPass holds no pass; call SDL_GetError for
//! the reason.
//!
//! @param	commandBuffer	The command buffer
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

//! @param	other	The GPUCopyPass to take the pass from; it is left empty
GPUCopyPass::GPUCopyPass(GPUCopyPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      copyPass_(std::exchange(other.copyPass_, nullptr))
{
}

//! @details The pass held before, if any, is ended.
//!
//! @param	other	The GPUCopyPass to take the pass from; it is left empty
//! @return This GPUCopyPass.
GPUCopyPass &GPUCopyPass::operator=(GPUCopyPass &&other) noexcept
{
    // The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
    if (this != &other)
    {
        GPUCopyPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_EndGPUCopyPass on it.
//! @return The copy pass, or nullptr.
SDL_GPUCopyPass *GPUCopyPass::get() const noexcept
{
    if (state_ == nullptr)
    {
        return copyPass_;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? copyPass_ : nullptr;
}

//! @details The command buffer no longer tracks the pass.
//!
//! @return The copy pass, or nullptr if there is none.
//! @warning   The duty to end the pass passes to the caller: end it (SDL_EndGPUCopyPass) before another pass begins on
//!            the buffer or the buffer is finished.
SDL_GPUCopyPass *GPUCopyPass::release() noexcept
{
    SDL_GPUCopyPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    copyPass_ = nullptr;
    return result;
}

//! @param	copyPass	The copy pass to end later. It may be nullptr.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass.
void GPUCopyPass::reset(SDL_GPUCopyPass *copyPass /* = nullptr */) noexcept
{
    if (copyPass != nullptr && copyPass == get())
    {
        return;
    }
    GPUCopyPass taken(copyPass);
    swap(taken);
}

//! @param	other	The GPUCopyPass to exchange with
void GPUCopyPass::swap(GPUCopyPass &other) noexcept
{
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(copyPass_, other.copyPass_);
}

//! @details It refuses an empty pass, an empty source or destination, or a mapped transfer buffer, and returns false
//! (call SDL_GetError); otherwise it records the copy and returns true.
//!
//! @param	source				The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD)
//! @param	sourceOffset		The offset of the data in the transfer buffer
//! @param	destination			The buffer to fill
//! @param	destinationOffset	The offset in the buffer to write at
//! @param	size				The number of bytes to copy
//! @param	cycle				true to cycle the buffer if it is in use
//! @return true if the copy was recorded.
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

//! @details The pointer fields of layout and region are ignored (the source and destination supply them). It refuses an
//! empty pass, an empty source or destination, or a mapped transfer buffer, and returns false (call SDL_GetError);
//! otherwise it records the copy and returns true.
//!
//! @param	source		The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD)
//! @param	layout		The layout of the data in the transfer buffer; its transfer_buffer is ignored
//! @param	destination	The texture to fill
//! @param	region		The region of the texture to fill; its texture is ignored
//! @param	cycle		true to cycle the texture if it is in use
//! @return true if the copy was recorded.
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

//! @details It refuses an empty pass, an empty source or destination, or a mapped transfer buffer, and returns false
//! (call SDL_GetError); otherwise it records the copy and returns true.
//!
//! @param	source				The buffer to download from
//! @param	sourceOffset		The offset in the buffer to read at
//! @param	size				The number of bytes to copy
//! @param	destination			The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD)
//! @param	destinationOffset	The offset in the transfer buffer to write at
//! @return true if the copy was recorded.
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

//! @details The pointer fields of region and layout are ignored (the source and destination supply them). It refuses an
//! empty pass, an empty source or destination, or a mapped transfer buffer, and returns false (call SDL_GetError);
//! otherwise it records the copy and returns true.
//!
//! @param	source		The texture to download from
//! @param	region		The region of the texture to download; its texture is ignored
//! @param	destination	The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD)
//! @param	layout		The layout to write the data in; its transfer_buffer is ignored
//! @return true if the copy was recorded.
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
