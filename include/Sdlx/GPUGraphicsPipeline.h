#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUGraphicsPipeline.
//
//! A graphics pipeline combines a vertex shader and a fragment shader with the fixed-function state used to draw:
//! the vertex layout, primitive type, rasterizer, multisampling, depth and stencil tests, and the formats and
//! blending of the render targets. It is bound in a render pass with SDL_BindGPUGraphicsPipeline.
//!
//! A GPUGraphicsPipeline owns at most one SDL_GPUGraphicsPipeline, and keeps a copy of the GPUDevice that created it.
//! It releases the pipeline with SDL_ReleaseGPUGraphicsPipeline when the GPUGraphicsPipeline is destroyed or given a
//! different pipeline. SDL frees the pipeline once the GPU has finished with it. A default-constructed or moved-from
//! GPUGraphicsPipeline owns nothing.
//!
//! Because the GPUGraphicsPipeline keeps a copy of its GPUDevice, the device lives at least as long as the pipeline.
//! The pipeline reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device) and, for
//! a pipeline of a borrowed GPUDevice, once SDL destroys that device.
//!
//! An SDL_GPUGraphicsPipeline has no reference count, so a GPUGraphicsPipeline can be moved but not copied.
//!
//! An SDL_GPUGraphicsPipeline can't be asked for its description, so a GPUGraphicsPipeline keeps a copy of the
//! description it was created with (see getInfo), without the pointers in it.
//!
//! The wrapper never converts implicitly to SDL_GPUGraphicsPipeline *. Call get to pass the pipeline to an SDL
//! function, or release to give up ownership of it.
//!
//! @warning    A pipeline of a borrowed GPUDevice does not keep the device alive.

class GPUGraphicsPipeline
{
  public:
    //! Creates a graphics pipeline. On failure, the GPUGraphicsPipeline owns nothing; call SDL_GetError for the
    //! reason.
    //!
    //! @param	device	The device that creates the pipeline (see also GPUDevice::createGraphicsPipeline)
    //! @param	info	The description of the pipeline. The shaders and the arrays it points to are needed only
    //!					while the pipeline is created; the shaders can be released afterward (see GPUShader).
    GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipelineCreateInfo const &info);

    //! Takes ownership of a graphics pipeline.
    //!
    //! @param	device		The device that created the pipeline
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUGraphicsPipeline. The device must be the device
    //!            that created the pipeline; a non-null pipeline with an empty device is not kept and leaks.
    GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                        SDL_GPUGraphicsPipelineCreateInfo const &info = {}) noexcept;

    //! Creates a GPUGraphicsPipeline that owns nothing.
    GPUGraphicsPipeline() noexcept;

    //! Destructor.
    ~GPUGraphicsPipeline();

    GPUGraphicsPipeline(GPUGraphicsPipeline const &) = delete;
    GPUGraphicsPipeline &operator=(GPUGraphicsPipeline const &) = delete;

    //! Move constructor.
    //!
    //! @param	other	The GPUGraphicsPipeline to take the pipeline from
    GPUGraphicsPipeline(GPUGraphicsPipeline &&other) noexcept;

    //! Move-assignment operator.
    //!
    //! @param	other	The GPUGraphicsPipeline to take the pipeline from
    GPUGraphicsPipeline &operator=(GPUGraphicsPipeline &&other) noexcept;

    //! Returns the owned pipeline, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUGraphicsPipeline on it.
    SDL_GPUGraphicsPipeline *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned pipeline (a share), or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the pipeline was created with, or a description of zeros if it isn't known. Its
    //! pointers (the shaders, the vertex buffer descriptions and attributes, and the color target descriptions) are
    //! always nullptr, and its props field 0, since what they pointed to may no longer exist; the counts are kept.
    SDL_GPUGraphicsPipelineCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUGraphicsPipeline and returns it, or nullptr if there is none.
    //!
    //! @warning    Ownership is transferred. The caller must call SDL_ReleaseGPUGraphicsPipeline on the returned
    //!             pointer, with the device: call getDevice first and keep that GPUDevice until then, because release
    //!             drops the pipeline's share and may destroy the device.
    SDL_GPUGraphicsPipeline *release() noexcept;

    //! Releases the owned pipeline, if any, leaving the GPUGraphicsPipeline empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUGraphicsPipeline, releasing the old one if there is one.
    //!
    //! @param	device		The device that created the pipeline
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUGraphicsPipeline. The device must be the device
    //!            that created the pipeline; a non-null pipeline with an empty device is not kept and leaks.
    void reset(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
               SDL_GPUGraphicsPipelineCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUGraphicsPipelines of two GPUGraphicsPipelines.
    //!
    //! @param	other	The GPUGraphicsPipeline to exchange with
    void swap(GPUGraphicsPipeline &other) noexcept;

    //! Exchanges the SDL_GPUGraphicsPipelines of two GPUGraphicsPipelines. Found by argument-dependent lookup, so call
    //! it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUGraphicsPipelines to exchange
    friend void swap(GPUGraphicsPipeline &a, GPUGraphicsPipeline &b) noexcept { a.swap(b); }

    //! Returns true if a pipeline is owned.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                            //!< A copy of the device that created the pipeline; empty if none
    SDL_GPUGraphicsPipeline *pipeline_ = nullptr; //!< The owned pipeline
    SDL_GPUGraphicsPipelineCreateInfo info_;      //!< Its description, with props 0
};

} // namespace Sdlx
