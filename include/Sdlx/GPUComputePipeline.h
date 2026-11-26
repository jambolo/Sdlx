#pragma once

#include <SDL3/SDL.h>

#include "GPUDevice.h"

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUComputePipeline.
//
//! A compute pipeline is a compute shader, compiled ahead of time in a format the device accepts (see
//! GPUDevice::getShaderFormats), with the numbers of resources it uses and its thread group size. It is bound in a
//! compute pass with SDL_BindGPUComputePipeline and run with SDL_DispatchGPUCompute.
//!
//! A GPUComputePipeline owns at most one SDL_GPUComputePipeline, and keeps a copy of the GPUDevice that created it. It
//! releases the pipeline with SDL_ReleaseGPUComputePipeline when the GPUComputePipeline is destroyed or given a
//! different pipeline. SDL frees the pipeline once the GPU has finished with it. A default-constructed or moved-from
//! GPUComputePipeline owns nothing.
//!
//! An SDL_GPUComputePipeline has no reference count, so a GPUComputePipeline can be moved but not copied.
//!
//! An SDL_GPUComputePipeline can't be asked for its description, so a GPUComputePipeline keeps a copy of the
//! description it was created with (see getInfo), without the pointers in it.
//!
//! The wrapper never converts implicitly to SDL_GPUComputePipeline *. Call get to pass the pipeline to an SDL
//! function, or release to give up ownership of it.
//!
//! The GPUComputePipeline keeps a copy of its GPUDevice, so the device lives at least as long as the pipeline. The
//! GPUComputePipeline reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device)
//! and, for a pipeline of a borrowed GPUDevice, once SDL destroys that device.
//!
//! @warning    A pipeline of a borrowed GPUDevice does not keep the device alive.

class GPUComputePipeline
{
  public:
    //! Creates a compute pipeline. On failure (for example, when the device doesn't accept the code's format), the
    //! GPUComputePipeline owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the pipeline (see also GPUDevice::createComputePipeline)
    //! @param	info	The description of the pipeline: its code, format, entry point, the numbers of resources it
    //!					uses and its thread counts, which must match the code. The shader's resources must be bound
    //!					in the order SDL_CreateGPUComputePipeline describes. The drivers copy or compile the code
    //!					while creating the pipeline, so it can be freed afterward.
    GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipelineCreateInfo const &info);

    //! Takes ownership of a compute pipeline.
    //!
    //! @param	device		The device that created the pipeline
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline. The device must be the device
    //!            that created the pipeline. A non-null pipeline with an empty device is not kept and leaks.
    GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
                       SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Creates a GPUComputePipeline that owns nothing.
    GPUComputePipeline() noexcept;

    //! Destructor. Releases the owned pipeline, if any.
    ~GPUComputePipeline();

    GPUComputePipeline(GPUComputePipeline const &) = delete;
    GPUComputePipeline &operator=(GPUComputePipeline const &) = delete;

    //! Move constructor.
    //!
    //! @param	other	The GPUComputePipeline to take the pipeline from
    GPUComputePipeline(GPUComputePipeline &&other) noexcept;

    //! Move-assignment operator.
    //!
    //! @param	other	The GPUComputePipeline to take the pipeline from
    GPUComputePipeline &operator=(GPUComputePipeline &&other) noexcept;

    //! Returns the owned pipeline, or nullptr if there is none (or after SDL_Quit).
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUComputePipeline on it.
    SDL_GPUComputePipeline *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the pipeline (a share), or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the pipeline was created with, or a description of zeros if it isn't known. Its code,
    //! entrypoint and props fields are always nullptr or 0, since what they pointed to may no longer exist;
    //! code_size, the resource counts and the thread counts are kept.
    SDL_GPUComputePipelineCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUComputePipeline and returns it, or nullptr if there is none.
    //!
    //! @warning   Ownership is transferred. The caller must call SDL_ReleaseGPUComputePipeline on the returned
    //!            pointer, with the device: call getDevice first and keep that GPUDevice until then, because release
    //!            drops the pipeline's share and may destroy the device.
    SDL_GPUComputePipeline *release() noexcept;

    //! Releases the owned pipeline, if any, leaving the GPUComputePipeline empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUComputePipeline, releasing the old one if there is one.
    //!
    //! @param	device		The device that created the pipeline
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline. The device must be the device
    //!            that created the pipeline. A non-null pipeline with an empty device is not kept and leaks.
    void reset(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
               SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines.
    //!
    //! @param	other	The GPUComputePipeline to exchange with
    void swap(GPUComputePipeline &other) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUComputePipelines to exchange
    friend void swap(GPUComputePipeline &a, GPUComputePipeline &b) noexcept { a.swap(b); }

    //! Returns true if a pipeline is owned.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                           //!< A copy of the device that created the pipeline; empty if none
    SDL_GPUComputePipeline *pipeline_ = nullptr; //!< The owned pipeline
    SDL_GPUComputePipelineCreateInfo info_;      //!< Its description, with props 0
};

} // namespace Sdlx
