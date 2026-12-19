#include "GPUCopyPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"
#include "Lifetime.h"

#include <cstdint>
#include <utility>

namespace Sdlx {

//! @details The same as GPUCommandBuffer::beginCopyPass. The buffer's open pass is ended first.
//!
//! The pass ends when the GPUCopyPass is destroyed or end is called, or earlier, when the command buffer begins another
//! pass or is finished; the GPUCopyPass is empty from then on.
//!
//! On failure (for example, when the command buffer is empty), the GPUCopyPass is empty; call SDL_GetError for the
//! reason.
//!
//! @param commandBuffer The command buffer
GPUCopyPass::GPUCopyPass(GPUCommandBuffer &commandBuffer) {
    commandBuffer.endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();
    if (commandBuffer.get() != nullptr && state == nullptr) {
        return;
    }
    SDL_GPUCopyPass *pass = SDL_BeginGPUCopyPass(commandBuffer.get());
    if (pass == nullptr) {
        return;
    }
    state->copyPass = pass;
    state->openToken = ++state->lastToken;
    token_ = state->openToken;
    copyPass_ = pass;
    state_ = std::move(state);
}

//! @details Use it for a pass begun with SDL_BeginGPUCopyPass. The GPUCopyPass ends the pass when it is destroyed, but
//! the command buffer does not end this pass for it: end it before another pass begins on the buffer or the buffer is
//! finished. With nullptr, which is the default, the GPUCopyPass is empty. After SDL_Quit the GPUCopyPass is empty and
//! no longer ends the pass.
//!
//! @param copyPass The copy pass to end. It may be nullptr.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass on it afterward.
GPUCopyPass::GPUCopyPass(SDL_GPUCopyPass *copyPass /* = nullptr */) noexcept {
    if (copyPass == nullptr) {
        return;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        SDL_EndGPUCopyPass(copyPass); // The duty to end it was transferred
        return;
    }
    copyPass_ = copyPass;
    session_ = session;
}

//! @details It ends the pass if the pass is still open. A pass that its command buffer has already ended is not ended
//! again, and no pass is ended after SDL_Quit.
GPUCopyPass::~GPUCopyPass() {
    if (SDL_GPUCopyPass *pass = get()) {
        SDL_EndGPUCopyPass(pass);
    }
    untrack();
}

//! @details The new GPUCopyPass takes over the pass of other, and other is left empty. The command buffer still ends
//! the pass before another pass begins or the buffer is finished.
//!
//! @param other The GPUCopyPass to move from
GPUCopyPass::GPUCopyPass(GPUCopyPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      copyPass_(std::exchange(other.copyPass_, nullptr)), session_(std::exchange(other.session_, 0)) {}

//! @details The pass this GPUCopyPass held before is ended, if it is still open. Then this GPUCopyPass takes over the
//! pass of other, and other is left empty.
//!
//! @param other The GPUCopyPass to move from
//! @return This GPUCopyPass.
GPUCopyPass &GPUCopyPass::operator=(GPUCopyPass &&other) noexcept {
    // The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
    if (this != &other) {
        GPUCopyPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer with SDL functions that GPUCopyPass doesn't provide. It is nullptr for an empty
//! GPUCopyPass, including one whose pass its command buffer has ended (see operator bool).
//!
//! @return The copy pass, or nullptr if the GPUCopyPass is empty.
//! @note   Do not call SDL_EndGPUCopyPass on the returned pointer; use end or release.
SDL_GPUCopyPass *GPUCopyPass::get() const noexcept {
    if (state_ == nullptr) {
        // An untracked pass has no command buffer state to learn of SDL_Quit from
        return copyPass_ != nullptr && detail::isCurrentSession(session_) ? copyPass_ : nullptr;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? copyPass_ : nullptr;
}

//! @details The GPUCopyPass is left empty, and the command buffer no longer ends the pass.
//!
//! @return The copy pass, or nullptr if the GPUCopyPass is empty.
//! @warning   The duty to end the pass passes to the caller: end it with SDL_EndGPUCopyPass before another pass begins
//!            on the buffer or the buffer is finished.
SDL_GPUCopyPass *GPUCopyPass::release() noexcept {
    SDL_GPUCopyPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    copyPass_ = nullptr;
    session_ = 0;
    return result;
}

//! @details The pass held before is ended, if it is still open. A new pass is handled as by the constructor that takes
//! an SDL_GPUCopyPass: the GPUCopyPass ends it, but the command buffer does not. Resetting to the pass already held
//! does nothing.
//!
//! @param copyPass The copy pass to end later. It may be nullptr, which leaves the GPUCopyPass empty.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPUCopyPass on it afterward.
//! @see SDL_EndGPUCopyPass
void GPUCopyPass::reset(SDL_GPUCopyPass *copyPass /* = nullptr */) noexcept {
    if (copyPass != nullptr && copyPass == get()) {
        return;
    }
    GPUCopyPass taken(copyPass);
    swap(taken);
}

//! @details Each GPUCopyPass ends up with the pass of the other.
//!
//! @param other The GPUCopyPass to exchange with
void GPUCopyPass::swap(GPUCopyPass &other) noexcept {
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(copyPass_, other.copyPass_);
    std::swap(session_, other.session_);
}

//! @details It copies size bytes from the transfer buffer to the buffer. It fails if the GPUCopyPass, the source or the
//! destination is empty, or if the transfer buffer is mapped.
//!
//! @param source The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD)
//! @param sourceOffset The offset of the data in the transfer buffer, in bytes
//! @param destination The buffer to fill
//! @param destinationOffset The offset in the buffer to write at, in bytes
//! @param size The number of bytes to copy
//! @param cycle true to cycle the buffer if it is in use
//! @return true if the copy was recorded, false on failure; call SDL_GetError for the reason.
bool GPUCopyPass::uploadToBuffer(GPUTransferBuffer const &source, std::uint32_t sourceOffset,
                                 GPUBuffer const &destination, std::uint32_t destinationOffset, std::uint32_t size,
                                 bool cycle) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr) {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr) {
        return SDL_InvalidParamError("destination");
    }
    if (source.isMapped()) {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTransferBufferLocation const location{source.get(), sourceOffset};
    SDL_GPUBufferRegion const bufferRegion{destination.get(), destinationOffset, size};
    SDL_UploadToGPUBuffer(get(), &location, &bufferRegion, cycle);
    return true;
}

//! @details The pointer fields of layout and region are ignored: the source and destination take their place. The data
//! must be aligned to a multiple of the size of a texel of the texture's format. It fails if the GPUCopyPass, the
//! source or the destination is empty, or if the transfer buffer is mapped.
//!
//! @param source The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD)
//! @param layout The layout of the data in the transfer buffer; its transfer_buffer is ignored
//! @param destination The texture to fill
//! @param region The region of the texture to fill; its texture is ignored
//! @param cycle true to cycle the texture if it is in use
//! @return true if the copy was recorded, false on failure; call SDL_GetError for the reason.
bool GPUCopyPass::uploadToTexture(GPUTransferBuffer const &source, SDL_GPUTextureTransferInfo const &layout,
                                  GPUTexture const &destination, SDL_GPUTextureRegion const &region, bool cycle) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr) {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr) {
        return SDL_InvalidParamError("destination");
    }
    if (source.isMapped()) {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTextureTransferInfo layoutCopy = layout;
    layoutCopy.transfer_buffer = source.get();
    SDL_GPUTextureRegion regionCopy = region;
    regionCopy.texture = destination.get();
    SDL_UploadToGPUTexture(get(), &layoutCopy, &regionCopy, cycle);
    return true;
}

//! @details It copies size bytes from the buffer to the transfer buffer. The data is in the transfer buffer only once
//! the command buffer has finished; wait for its fence before mapping the transfer buffer to read it. It fails if the
//! GPUCopyPass, the source or the destination is empty, or if the transfer buffer is mapped.
//!
//! @param source The buffer to download from
//! @param sourceOffset The offset in the buffer to read at, in bytes
//! @param size The number of bytes to copy
//! @param destination The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD)
//! @param destinationOffset The offset in the transfer buffer to write at, in bytes
//! @return true if the copy was recorded, false on failure; call SDL_GetError for the reason.
bool GPUCopyPass::downloadFromBuffer(GPUBuffer const &source, std::uint32_t sourceOffset, std::uint32_t size,
                                     GPUTransferBuffer const &destination, std::uint32_t destinationOffset) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr) {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr) {
        return SDL_InvalidParamError("destination");
    }
    if (destination.isMapped()) {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUBufferRegion const bufferRegion{source.get(), sourceOffset, size};
    SDL_GPUTransferBufferLocation const location{destination.get(), destinationOffset};
    SDL_DownloadFromGPUBuffer(get(), &bufferRegion, &location);
    return true;
}

//! @details The pointer fields of region and layout are ignored: the source and destination take their place. The data
//! is in the transfer buffer only once the command buffer has finished; wait for its fence before mapping the transfer
//! buffer to read it. It fails if the GPUCopyPass, the source or the destination is empty, or if the transfer buffer is
//! mapped.
//!
//! @param source The texture to download from
//! @param region The region of the texture to download; its texture is ignored
//! @param destination The transfer buffer (with SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD)
//! @param layout The layout to write the data in; its transfer_buffer is ignored
//! @return true if the copy was recorded, false on failure; call SDL_GetError for the reason.
bool GPUCopyPass::downloadFromTexture(GPUTexture const &source, SDL_GPUTextureRegion const &region,
                                      GPUTransferBuffer const &destination, SDL_GPUTextureTransferInfo const &layout) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("copy_pass");
    }
    if (source.get() == nullptr) {
        return SDL_InvalidParamError("source");
    }
    if (destination.get() == nullptr) {
        return SDL_InvalidParamError("destination");
    }
    if (destination.isMapped()) {
        return SDL_SetError("The transfer buffer is mapped");
    }
    SDL_GPUTextureRegion regionCopy = region;
    regionCopy.texture = source.get();
    SDL_GPUTextureTransferInfo layoutCopy = layout;
    layoutCopy.transfer_buffer = destination.get();
    SDL_DownloadFromGPUTexture(get(), &regionCopy, &layoutCopy);
    return true;
}

void GPUCopyPass::untrack() noexcept {
    if (state_ != nullptr && state_->openToken == token_) {
        state_->openToken = 0;
        state_->copyPass = nullptr;
    }
}

} // namespace Sdlx
