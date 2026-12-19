#include "GPURenderPass.h"

#include "GPUCommandBuffer.h"
#include "GPUCommandBufferState.h"
#include "Lifetime.h"

#include <cstdint>
#include <utility>

namespace Sdlx {

//! @details The same as GPUCommandBuffer::beginRenderPass. The buffer's open pass is ended first. At the start of the
//! pass, each target is cleared, kept or left undefined as its load operation says; at the end, it is stored or
//! discarded as its store operation says. The viewport and scissor are set to the whole of the targets.
//!
//! The pass ends when the GPURenderPass is destroyed or end is called, or earlier, when the command buffer begins
//! another pass or is finished; the GPURenderPass is empty from then on.
//!
//! On failure (for example, when the command buffer is empty), the GPURenderPass is empty; call SDL_GetError for the
//! reason.
//!
//! @param commandBuffer The command buffer
//! @param colorTargets The color targets, with their load and store operations, or nullptr if there are none
//! @param count The number of color targets
//! @param depthStencilTarget The depth-stencil target, or nullptr if there is none
//! @note   Loading a target (SDL_GPU_LOADOP_LOAD) whose contents were never written gives undefined results.
GPURenderPass::GPURenderPass(GPUCommandBuffer &commandBuffer, SDL_GPUColorTargetInfo const *colorTargets,
                             std::uint32_t count, SDL_GPUDepthStencilTargetInfo const *depthStencilTarget) {
    commandBuffer.endPass();
    std::shared_ptr<detail::GPUCommandBufferState> state = commandBuffer.track();
    if (commandBuffer.get() != nullptr && state == nullptr) {
        return;
    }
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commandBuffer.get(), colorTargets, count, depthStencilTarget);
    if (pass == nullptr) {
        return;
    }
    state->renderPass = pass;
    state->openToken = ++state->lastToken;
    token_ = state->openToken;
    renderPass_ = pass;
    state_ = std::move(state);
}

//! @details Use it for a pass begun with SDL_BeginGPURenderPass. The GPURenderPass ends the pass when it is destroyed,
//! but the command buffer does not end this pass for it: end it before another pass begins on the buffer or the buffer
//! is finished. With nullptr, which is the default, the GPURenderPass is empty. After SDL_Quit the GPURenderPass is
//! empty and no longer ends the pass.
//!
//! @param renderPass The render pass to end. It may be nullptr.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass on it afterward.
GPURenderPass::GPURenderPass(SDL_GPURenderPass *renderPass /* = nullptr */) noexcept {
    if (renderPass == nullptr) {
        return;
    }
    std::uint64_t const session = detail::currentSession();
    if (session == 0) {
        SDL_EndGPURenderPass(renderPass); // The duty to end it was transferred
        return;
    }
    renderPass_ = renderPass;
    session_ = session;
}

//! @details It ends the pass if the pass is still open. A pass that its command buffer has already ended is not ended
//! again, and no pass is ended after SDL_Quit.
GPURenderPass::~GPURenderPass() {
    if (SDL_GPURenderPass *pass = get()) {
        SDL_EndGPURenderPass(pass);
    }
    untrack();
}

//! @details The new GPURenderPass takes over the pass of other, and other is left empty. The command buffer still ends
//! the pass before another pass begins or the buffer is finished.
//!
//! @param other The GPURenderPass to move from
GPURenderPass::GPURenderPass(GPURenderPass &&other) noexcept
    : state_(std::move(other.state_)), token_(std::exchange(other.token_, 0)),
      renderPass_(std::exchange(other.renderPass_, nullptr)), session_(std::exchange(other.session_, 0)) {}

//! @details The pass this GPURenderPass held before is ended, if it is still open. Then this GPURenderPass takes over
//! the pass of other, and other is left empty.
//!
//! @param other The GPURenderPass to move from
//! @return This GPURenderPass.
GPURenderPass &GPURenderPass::operator=(GPURenderPass &&other) noexcept {
    // The moved pass takes the tracking with it, then swaps; self-move leaves the pass alone.
    if (this != &other) {
        GPURenderPass moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer with SDL functions that GPURenderPass doesn't provide. It is nullptr for an empty
//! GPURenderPass, including one whose pass its command buffer has ended (see operator bool).
//!
//! @return The render pass, or nullptr if the GPURenderPass is empty.
//! @note   Do not call SDL_EndGPURenderPass on the returned pointer; use end or release.
SDL_GPURenderPass *GPURenderPass::get() const noexcept {
    if (state_ == nullptr) {
        // An untracked pass has no command buffer state to learn of SDL_Quit from
        return renderPass_ != nullptr && detail::isCurrentSession(session_) ? renderPass_ : nullptr;
    }
    return state_->openToken == token_ && state_->device.get() != nullptr ? renderPass_ : nullptr;
}

//! @details The GPURenderPass is left empty, and the command buffer no longer ends the pass.
//!
//! @return The render pass, or nullptr if the GPURenderPass is empty.
//! @warning   The duty to end the pass passes to the caller: end it with SDL_EndGPURenderPass before another pass
//!            begins on the buffer or the buffer is finished.
SDL_GPURenderPass *GPURenderPass::release() noexcept {
    SDL_GPURenderPass *result = get();
    untrack();
    state_.reset();
    token_ = 0;
    renderPass_ = nullptr;
    session_ = 0;
    return result;
}

//! @details The pass held before is ended, if it is still open. A new pass is handled as by the constructor that takes
//! an SDL_GPURenderPass: the GPURenderPass ends it, but the command buffer does not. Resetting to the pass already held
//! does nothing.
//!
//! @param renderPass The render pass to end later. It may be nullptr, which leaves the GPURenderPass empty.
//! @warning   The duty to end the pass is transferred. Do not call SDL_EndGPURenderPass on it afterward.
//! @see SDL_EndGPURenderPass
void GPURenderPass::reset(SDL_GPURenderPass *renderPass /* = nullptr */) noexcept {
    if (renderPass != nullptr && renderPass == get()) {
        return;
    }
    GPURenderPass taken(renderPass);
    swap(taken);
}

//! @details Each GPURenderPass ends up with the pass of the other.
//!
//! @param other The GPURenderPass to exchange with
void GPURenderPass::swap(GPURenderPass &other) noexcept {
    state_.swap(other.state_);
    std::swap(token_, other.token_);
    std::swap(renderPass_, other.renderPass_);
    std::swap(session_, other.session_);
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param buffer The buffer
//! @param offset The offset of the data in the buffer, in bytes
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindVertexBuffer(std::uint32_t slot, GPUBuffer const &buffer, std::uint32_t offset) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr) {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBufferBinding binding{buffer.get(), offset};
    SDL_BindGPUVertexBuffers(get(), slot, &binding, 1);
    return true;
}

//! @details The indexed draws that follow (drawIndexedPrimitives and drawIndexedPrimitivesIndirect) read their indices
//! from the buffer. It fails if the GPURenderPass or the buffer is empty.
//!
//! @param buffer The buffer
//! @param elementSize The size of each index
//! @param offset The offset of the data in the buffer, in bytes
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindIndexBuffer(GPUBuffer const &buffer, GPURenderPass::IndexElementSize elementSize,
                                    std::uint32_t offset) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr) {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBufferBinding binding{buffer.get(), offset};
    SDL_BindGPUIndexBuffer(get(), &binding, static_cast<SDL_GPUIndexElementSize>(elementSize));
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param texture The texture, created with GPUTextureUsageFlags::SAMPLER
//! @param sampler The sampler
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindVertexSampler(std::uint32_t slot, GPUTexture const &texture, GPUSampler const &sampler) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr) {
        return SDL_InvalidParamError("texture");
    }
    if (sampler.get() == nullptr) {
        return SDL_InvalidParamError("sampler");
    }
    SDL_GPUTextureSamplerBinding binding{texture.get(), sampler.get()};
    SDL_BindGPUVertexSamplers(get(), slot, &binding, 1);
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param texture The texture, created with GPUTextureUsageFlags::GRAPHICS_STORAGE_READ
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindVertexStorageTexture(std::uint32_t slot, GPUTexture const &texture) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr) {
        return SDL_InvalidParamError("texture");
    }
    SDL_GPUTexture *raw = texture.get();
    SDL_BindGPUVertexStorageTextures(get(), slot, &raw, 1);
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param buffer The buffer, created with GPUBuffer::UsageFlags::GRAPHICS_STORAGE_READ
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindVertexStorageBuffer(std::uint32_t slot, GPUBuffer const &buffer) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr) {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBuffer *raw = buffer.get();
    SDL_BindGPUVertexStorageBuffers(get(), slot, &raw, 1);
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param texture The texture, created with GPUTextureUsageFlags::SAMPLER
//! @param sampler The sampler
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindFragmentSampler(std::uint32_t slot, GPUTexture const &texture, GPUSampler const &sampler) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr) {
        return SDL_InvalidParamError("texture");
    }
    if (sampler.get() == nullptr) {
        return SDL_InvalidParamError("sampler");
    }
    SDL_GPUTextureSamplerBinding binding{texture.get(), sampler.get()};
    SDL_BindGPUFragmentSamplers(get(), slot, &binding, 1);
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param texture The texture, created with GPUTextureUsageFlags::GRAPHICS_STORAGE_READ
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindFragmentStorageTexture(std::uint32_t slot, GPUTexture const &texture) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (texture.get() == nullptr) {
        return SDL_InvalidParamError("texture");
    }
    SDL_GPUTexture *raw = texture.get();
    SDL_BindGPUFragmentStorageTextures(get(), slot, &raw, 1);
    return true;
}

//! @details It binds one resource, at the slot, for the draws that follow. It fails if the GPURenderPass or an
//! argument is empty.
//!
//! @param slot The slot to bind
//! @param buffer The buffer, created with GPUBuffer::UsageFlags::GRAPHICS_STORAGE_READ
//! @return true if the binding was recorded, false if the GPURenderPass or an argument is empty; call SDL_GetError
//! for the reason.
bool GPURenderPass::bindFragmentStorageBuffer(std::uint32_t slot, GPUBuffer const &buffer) {
    if (get() == nullptr) {
        return SDL_InvalidParamError("render_pass");
    }
    if (buffer.get() == nullptr) {
        return SDL_InvalidParamError("buffer");
    }
    SDL_GPUBuffer *raw = buffer.get();
    SDL_BindGPUFragmentStorageBuffers(get(), slot, &raw, 1);
    return true;
}

void GPURenderPass::untrack() noexcept {
    if (state_ != nullptr && state_->openToken == token_) {
        state_->openToken = 0;
        state_->renderPass = nullptr;
    }
}

} // namespace Sdlx
