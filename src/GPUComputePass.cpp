#include "GPUComputePass.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the pass alone: release returns the pass, and reset does nothing when given the pass it already
// holds.
GPUComputePass &GPUComputePass::operator=(GPUComputePass &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GPUComputePass *GPUComputePass::release() noexcept
{
    SDL_GPUComputePass *computePass = computePass_;
    computePass_ = nullptr;
    return computePass;
}

void GPUComputePass::reset(SDL_GPUComputePass *computePass /* = nullptr */) noexcept
{
    if (computePass != computePass_)
    {
        SDL_GPUComputePass *old = computePass_;
        computePass_ = computePass;
        finish(old);
    }
}

void GPUComputePass::swap(GPUComputePass &other) noexcept
{
    std::swap(computePass_, other.computePass_);
}

void GPUComputePass::finish(SDL_GPUComputePass *computePass) noexcept
{
    if (computePass != nullptr)
    {
        SDL_EndGPUComputePass(computePass);
    }
}

} // namespace Sdlx
