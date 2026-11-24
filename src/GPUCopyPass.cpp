#include "GPUCopyPass.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the pass alone: release returns the pass, and reset does nothing when given the pass it already
// holds.
GPUCopyPass &GPUCopyPass::operator=(GPUCopyPass &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GPUCopyPass *GPUCopyPass::release() noexcept
{
    SDL_GPUCopyPass *copyPass = copyPass_;
    copyPass_ = nullptr;
    return copyPass;
}

void GPUCopyPass::reset(SDL_GPUCopyPass *copyPass /* = nullptr */) noexcept
{
    if (copyPass != copyPass_)
    {
        SDL_GPUCopyPass *old = copyPass_;
        copyPass_ = copyPass;
        finish(old);
    }
}

void GPUCopyPass::swap(GPUCopyPass &other) noexcept
{
    std::swap(copyPass_, other.copyPass_);
}

void GPUCopyPass::finish(SDL_GPUCopyPass *copyPass) noexcept
{
    if (copyPass != nullptr)
    {
        SDL_EndGPUCopyPass(copyPass);
    }
}

} // namespace Sdlx
