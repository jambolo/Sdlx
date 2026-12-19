#pragma once

#include "GPUDevice.h"
#include "GPUGraphicsPipeline.h"
#include "GPUShader.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <vector>

namespace Sdlx {

//! A builder that describes a graphics pipeline step by step, then creates it.
//!
//! The builder collects the description of a GPUGraphicsPipeline: its two shaders, the vertex layout, the
//! fixed-function state and the formats of the render targets. Set them in any order, then call build to create the
//! pipeline on a device. The calls that append (vertexBuffer, vertexAttribute and colorTarget) add to a list, so the
//! order of colorTarget calls gives the color targets their indices.
//!
//! @code{.cpp}
//! GPUGraphicsPipelineBuilder builder;
//! builder.vertexShader(GPUShader::load(device, "shaders", "sprite.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, 0, 1))
//!     .fragmentShader(GPUShader::load(device, "shaders", "sprite.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1))
//!     .vertexBuffer(0, sizeof(Vertex))
//!     .vertexAttribute(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0)
//!     .vertexAttribute(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 8)
//!     .colorTarget(device.getSwapchainTextureFormat(window));
//! GPUGraphicsPipeline pipeline = builder.build(device);
//! if (!pipeline) {
//!     SDL_Log("Pipeline creation failed: %s", SDL_GetError());
//! }
//! @endcode
//!
//! The defaults are those of a value-initialized SDL_GPUGraphicsPipelineCreateInfo: a triangle list, filled polygons,
//! no culling, a counter-clockwise front face, a sample count of 1, depth and stencil tests off, no vertex input and
//! no targets. Add at least one color target (or a depth-stencil format) before building.
//!
//! Every setter returns the builder, so calls can be chained, as above. A temporary builder can be chained up to
//! build too. The setters return an lvalue reference, though, so
//! `auto b = GPUGraphicsPipelineBuilder().vertexShader(...);` does not compile, because the builder can't be copied.
//! Declare the builder first, then call the setters.
//!
//! The builder is move-only. It owns its two shaders, and keeps them after build, so build can be called again.
//!
//! build checks that both shaders are set and belong to the device. Other mistakes in the description are reported
//! only by a device created in debug mode.
//!
//! @warning    Both shaders must have the same format on Direct3D 12: DXIL and DXBC can't be mixed.

class GPUGraphicsPipelineBuilder {
  public:
    //! Creates a builder with the default description and no shaders.
    GPUGraphicsPipelineBuilder();

    //! Moves a builder, with its shaders and lists.
    GPUGraphicsPipelineBuilder(GPUGraphicsPipelineBuilder &&) noexcept;

    //! Replaces this builder's contents with another's, moving its shaders and lists.
    GPUGraphicsPipelineBuilder &operator=(GPUGraphicsPipelineBuilder &&) noexcept;

    //! Sets the vertex shader.
    GPUGraphicsPipelineBuilder &vertexShader(GPUShader &&shader);

    //! Sets the fragment shader.
    GPUGraphicsPipelineBuilder &fragmentShader(GPUShader &&shader);

    //! Sets the primitive type.
    GPUGraphicsPipelineBuilder &primitiveType(SDL_GPUPrimitiveType type);

    //! Appends a vertex buffer description.
    GPUGraphicsPipelineBuilder &vertexBuffer(SDL_GPUVertexBufferDescription const &description);

    //! Appends a vertex buffer description made from a slot, pitch and input rate.
    GPUGraphicsPipelineBuilder &vertexBuffer(std::uint32_t slot, std::uint32_t pitch,
                                             SDL_GPUVertexInputRate inputRate = SDL_GPU_VERTEXINPUTRATE_VERTEX);

    //! Appends a vertex attribute.
    GPUGraphicsPipelineBuilder &vertexAttribute(SDL_GPUVertexAttribute const &attribute);

    //! Appends a vertex attribute made from a location, buffer slot, format and offset.
    GPUGraphicsPipelineBuilder &vertexAttribute(std::uint32_t location, std::uint32_t bufferSlot,
                                                SDL_GPUVertexElementFormat format, std::uint32_t offset);

    //! Sets the rasterizer state.
    GPUGraphicsPipelineBuilder &rasterizer(SDL_GPURasterizerState const &state);

    //! Sets the multisample state.
    GPUGraphicsPipelineBuilder &multisample(SDL_GPUMultisampleState const &state);

    //! Sets the depth and stencil state.
    GPUGraphicsPipelineBuilder &depthStencil(SDL_GPUDepthStencilState const &state);

    //! Appends a color target.
    GPUGraphicsPipelineBuilder &colorTarget(SDL_GPUTextureFormat format,
                                            SDL_GPUColorTargetBlendState const &blend = {});

    //! Sets the format of the depth-stencil target.
    GPUGraphicsPipelineBuilder &depthStencilFormat(SDL_GPUTextureFormat format);

    //! Returns the vertex shader.
    GPUShader const &getVertexShader() const noexcept;

    //! Returns the fragment shader.
    GPUShader const &getFragmentShader() const noexcept;

    //! Returns the description that build creates the pipeline from.
    SDL_GPUGraphicsPipelineCreateInfo getInfo() const noexcept;

    //! Creates a pipeline from the description.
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
