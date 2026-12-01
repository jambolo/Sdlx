#pragma once

#include "GPUDevice.h"
#include "GPUGraphicsPipeline.h"
#include "GPUShader.h"

#include <SDL3/SDL.h>

#include <vector>

namespace Sdlx {

//! A fluent builder of graphics pipelines.
//!
//! The builder collects the description of a graphics pipeline: two shaders, the vertex layout, the fixed-function
//! state and the target formats. build then creates the pipeline on a device. The builder is move-only: it owns its
//! two shaders, and the arrays the description points to (vertex buffers, vertex attributes and color targets).
//!
//! The defaults are those of a value-initialized SDL_GPUGraphicsPipelineCreateInfo: a triangle list, filled polygons,
//! no culling, a counter-clockwise front face, a sample count of 1, depth and stencil tests off, no vertex input and
//! no targets. Add at least one color target (or a depth-stencil format) before building.
//!
//! Every setter returns the builder, so calls can be chained. A temporary builder can be chained to build:
//! GPUGraphicsPipelineBuilder().vertexShader(...).fragmentShader(...).colorTarget(...).build(device). The setters
//! return an lvalue reference, though, so `auto b = GPUGraphicsPipelineBuilder().vertexShader(...);` does not
//! compile, because copying is deleted. Declare the builder first, then call the setters.
//!
//! A pipeline description is validated only on a device created in debug mode, so build checks the shaders itself.
//!
//! @warning    Both shaders must have the same format on Direct3D 12: DXIL and DXBC can't be mixed.

class GPUGraphicsPipelineBuilder {
  public:
    //! Creates a builder with the default description and no shaders.
    GPUGraphicsPipelineBuilder();

    //! Moves a builder, with its shaders and arrays.
    GPUGraphicsPipelineBuilder(GPUGraphicsPipelineBuilder &&) noexcept;

    //! Moves a builder, with its shaders and arrays, replacing this one's.
    GPUGraphicsPipelineBuilder &operator=(GPUGraphicsPipelineBuilder &&) noexcept;

    //! Sets the vertex shader, replacing (and releasing) the previous one.
    GPUGraphicsPipelineBuilder &vertexShader(GPUShader &&shader);

    //! Sets the fragment shader, replacing (and releasing) the previous one.
    GPUGraphicsPipelineBuilder &fragmentShader(GPUShader &&shader);

    //! Sets the primitive type.
    GPUGraphicsPipelineBuilder &primitiveType(SDL_GPUPrimitiveType type);

    //! Appends a vertex buffer description.
    GPUGraphicsPipelineBuilder &vertexBuffer(SDL_GPUVertexBufferDescription const &description);

    //! Appends a vertex buffer description, with an instance step rate of 0.
    GPUGraphicsPipelineBuilder &vertexBuffer(Uint32 slot, Uint32 pitch,
                                             SDL_GPUVertexInputRate inputRate = SDL_GPU_VERTEXINPUTRATE_VERTEX);

    //! Appends a vertex attribute.
    GPUGraphicsPipelineBuilder &vertexAttribute(SDL_GPUVertexAttribute const &attribute);

    //! Appends a vertex attribute.
    GPUGraphicsPipelineBuilder &vertexAttribute(Uint32 location, Uint32 bufferSlot, SDL_GPUVertexElementFormat format,
                                                Uint32 offset);

    //! Sets the rasterizer state.
    GPUGraphicsPipelineBuilder &rasterizer(SDL_GPURasterizerState const &state);

    //! Sets the multisample state.
    GPUGraphicsPipelineBuilder &multisample(SDL_GPUMultisampleState const &state);

    //! Sets the depth and stencil state.
    GPUGraphicsPipelineBuilder &depthStencil(SDL_GPUDepthStencilState const &state);

    //! Appends a color target.
    GPUGraphicsPipelineBuilder &colorTarget(SDL_GPUTextureFormat format,
                                            SDL_GPUColorTargetBlendState const &blend = {});

    //! Sets the depth-stencil target format, and marks the pipeline as having a depth-stencil target.
    GPUGraphicsPipelineBuilder &depthStencilFormat(SDL_GPUTextureFormat format);

    //! Returns the vertex shader, which is empty when none has been set.
    GPUShader const &getVertexShader() const noexcept;

    //! Returns the fragment shader, which is empty when none has been set.
    GPUShader const &getFragmentShader() const noexcept;

    //! Returns the description build creates the pipeline with.
    SDL_GPUGraphicsPipelineCreateInfo getInfo() const noexcept;

    //! Creates the pipeline.
    //!
    //! @see SDL_CreateGPUGraphicsPipeline
    [[nodiscard]] GPUGraphicsPipeline build(GPUDevice const &device) const;

  private:
    GPUShader vertexShader_;
    GPUShader fragmentShader_;
    std::vector<SDL_GPUVertexBufferDescription> vertexBuffers_;
    std::vector<SDL_GPUVertexAttribute> vertexAttributes_;
    std::vector<SDL_GPUColorTargetDescription> colorTargets_;
    SDL_GPUGraphicsPipelineCreateInfo info_{}; // non-pointer state only
};

} // namespace Sdlx
