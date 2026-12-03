#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx {

//! A complete description of how to draw: shaders and the state around them.
//!
//! A graphics pipeline combines a vertex shader and a fragment shader with the fixed-function state used to draw: the
//! vertex layout, primitive type, rasterizer, multisampling, depth and stencil tests, and the formats and blending of
//! the render targets. Create one from a GPUDevice, from a description with the constructor or
//! GPUDevice::createGraphicsPipeline, or with a GPUGraphicsPipelineBuilder, and bind it in a render pass with
//! GPURenderPass::bindGraphicsPipeline before drawing. getInfo returns the description the pipeline was created with,
//! without its pointers.
//!
//! A GPUGraphicsPipeline is move-only, and releases its pipeline when it is destroyed. The pipeline is freed once the
//! GPU has finished with it. A GPUGraphicsPipeline keeps its device alive: the device is not destroyed while a
//! pipeline created from it exists.
//!
//! A default-constructed or moved-from GPUGraphicsPipeline is empty: get returns nullptr. A GPUGraphicsPipeline also
//! becomes empty after SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is
//! destroyed. A pipeline that still exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUGraphicsPipeline empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPUGraphicsPipeline, for the SDL functions that take one.
//!
//! @warning    A pipeline created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUGraphicsPipeline on the pointer that get returns.
//! @see SDL_GPUGraphicsPipeline, SDL_ReleaseGPUGraphicsPipeline

class GPUGraphicsPipeline {
  public:
    //! Creates a graphics pipeline from a description.
    GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipelineCreateInfo const &info);

    //! Takes ownership of an existing graphics pipeline.
    GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                        SDL_GPUGraphicsPipelineCreateInfo const &info = {}) noexcept;

    //! Creates an empty GPUGraphicsPipeline.
    GPUGraphicsPipeline() noexcept;

    //! Destroys the GPUGraphicsPipeline.
    ~GPUGraphicsPipeline();

    GPUGraphicsPipeline(GPUGraphicsPipeline const &) = delete;

    //! Not allowed: a GPUGraphicsPipeline can be moved but not copied.
    GPUGraphicsPipeline &operator=(GPUGraphicsPipeline const &) = delete;

    //! Moves a pipeline from another GPUGraphicsPipeline.
    GPUGraphicsPipeline(GPUGraphicsPipeline &&other) noexcept;

    //! Replaces the pipeline with one moved from another GPUGraphicsPipeline.
    GPUGraphicsPipeline &operator=(GPUGraphicsPipeline &&other) noexcept;

    //! Returns the pipeline.
    SDL_GPUGraphicsPipeline *get() const noexcept;

    //! Returns the device that created the pipeline.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the pipeline was created with.
    //!
    //! Its pointers (the shaders, the vertex buffer descriptions and attributes, and the color target descriptions)
    //! are always nullptr, and its props field 0, because what they pointed to may no longer exist; the counts are
    //! kept. Every field is 0 for a pipeline that the GPUGraphicsPipeline was given without its description, and for a
    //! default-constructed, reset or moved-from GPUGraphicsPipeline.
    //!
    //! @return The description.
    SDL_GPUGraphicsPipelineCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the pipeline and returns it.
    SDL_GPUGraphicsPipeline *release() noexcept;

    //! Releases the pipeline, leaving the GPUGraphicsPipeline empty.
    void reset() noexcept;

    //! Takes ownership of a different pipeline.
    void reset(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
               SDL_GPUGraphicsPipelineCreateInfo const &info = {}) noexcept;

    //! Exchanges the pipelines of two GPUGraphicsPipelines.
    void swap(GPUGraphicsPipeline &other) noexcept;

    //! Exchanges the pipelines of two GPUGraphicsPipelines.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUGraphicsPipelines to exchange
    friend void swap(GPUGraphicsPipeline &a, GPUGraphicsPipeline &b) noexcept { a.swap(b); }

    //! Tests whether the GPUGraphicsPipeline holds a pipeline.
    //!
    //! A GPUGraphicsPipeline is empty if it was default-constructed, moved from, reset or released. It is also empty
    //! after SDL_Quit and, if it was created from a borrowed GPUDevice, after that device is destroyed.
    //!
    //! @return true if the GPUGraphicsPipeline holds a pipeline.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                            // A copy of the device that created the pipeline; empty if none
    SDL_GPUGraphicsPipeline *pipeline_ = nullptr; // The owned pipeline
    SDL_GPUGraphicsPipelineCreateInfo info_;      // Its description, without its pointers and props
};

} // namespace Sdlx
