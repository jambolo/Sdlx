#pragma once

#include "Enums.h"
#include "GPUDevice.h"
#include "GPUGraphicsPipeline.h"
#include "GPUShader.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <type_traits>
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
//! builder.vertexShader(GPUShader::load(device, "shaders", "sprite.vert", GPUShader::Stage::VERTEX, 0, 0, 0, 1))
//!     .fragmentShader(GPUShader::load(device, "shaders", "sprite.frag", GPUShader::Stage::FRAGMENT, 1))
//!     .vertexBuffer(0, sizeof(Vertex))
//!     .vertexAttribute(0, 0, GPUGraphicsPipelineBuilder::VertexElementFormat::FLOAT2, 0)
//!     .vertexAttribute(1, 0, GPUGraphicsPipelineBuilder::VertexElementFormat::FLOAT2, 8)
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
    //! A kind of primitive that a GPU draws.
    //!
    //! @see SDL_GPUPrimitiveType
    enum class PrimitiveType : std::underlying_type_t<SDL_GPUPrimitiveType> {
        //! A series of separate triangles.
        TRIANGLE_LIST = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        //! A series of connected triangles.
        TRIANGLE_STRIP = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        //! A series of separate lines.
        LINE_LIST = SDL_GPU_PRIMITIVETYPE_LINELIST,
        //! A series of connected lines.
        LINE_STRIP = SDL_GPU_PRIMITIVETYPE_LINESTRIP,
        //! A series of separate points.
        POINT_LIST = SDL_GPU_PRIMITIVETYPE_POINTLIST,
    };

    //! A format of a vertex attribute.
    //!
    //! @see SDL_GPUVertexElementFormat
    enum class VertexElementFormat : std::underlying_type_t<SDL_GPUVertexElementFormat> {
        //! No format.
        INVALID = SDL_GPU_VERTEXELEMENTFORMAT_INVALID,
        //! One 32-bit signed integer.
        INT = SDL_GPU_VERTEXELEMENTFORMAT_INT,
        //! Two 32-bit signed integers.
        INT2 = SDL_GPU_VERTEXELEMENTFORMAT_INT2,
        //! Three 32-bit signed integers.
        INT3 = SDL_GPU_VERTEXELEMENTFORMAT_INT3,
        //! Four 32-bit signed integers.
        INT4 = SDL_GPU_VERTEXELEMENTFORMAT_INT4,
        //! One 32-bit unsigned integer.
        UINT = SDL_GPU_VERTEXELEMENTFORMAT_UINT,
        //! Two 32-bit unsigned integers.
        UINT2 = SDL_GPU_VERTEXELEMENTFORMAT_UINT2,
        //! Three 32-bit unsigned integers.
        UINT3 = SDL_GPU_VERTEXELEMENTFORMAT_UINT3,
        //! Four 32-bit unsigned integers.
        UINT4 = SDL_GPU_VERTEXELEMENTFORMAT_UINT4,
        //! One 32-bit float.
        FLOAT = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,
        //! Two 32-bit floats.
        FLOAT2 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
        //! Three 32-bit floats.
        FLOAT3 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
        //! Four 32-bit floats.
        FLOAT4 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4,
        //! Two 8-bit signed integers.
        BYTE2 = SDL_GPU_VERTEXELEMENTFORMAT_BYTE2,
        //! Four 8-bit signed integers.
        BYTE4 = SDL_GPU_VERTEXELEMENTFORMAT_BYTE4,
        //! Two 8-bit unsigned integers.
        UBYTE2 = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE2,
        //! Four 8-bit unsigned integers.
        UBYTE4 = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4,
        //! Two 8-bit signed integers, normalized to the range -1 to 1.
        BYTE2_NORM = SDL_GPU_VERTEXELEMENTFORMAT_BYTE2_NORM,
        //! Four 8-bit signed integers, normalized to the range -1 to 1.
        BYTE4_NORM = SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM,
        //! Two 8-bit unsigned integers, normalized to the range 0 to 1.
        UBYTE2_NORM = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE2_NORM,
        //! Four 8-bit unsigned integers, normalized to the range 0 to 1.
        UBYTE4_NORM = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
        //! Two 16-bit signed integers.
        SHORT2 = SDL_GPU_VERTEXELEMENTFORMAT_SHORT2,
        //! Four 16-bit signed integers.
        SHORT4 = SDL_GPU_VERTEXELEMENTFORMAT_SHORT4,
        //! Two 16-bit unsigned integers.
        USHORT2 = SDL_GPU_VERTEXELEMENTFORMAT_USHORT2,
        //! Four 16-bit unsigned integers.
        USHORT4 = SDL_GPU_VERTEXELEMENTFORMAT_USHORT4,
        //! Two 16-bit signed integers, normalized to the range -1 to 1.
        SHORT2_NORM = SDL_GPU_VERTEXELEMENTFORMAT_SHORT2_NORM,
        //! Four 16-bit signed integers, normalized to the range -1 to 1.
        SHORT4_NORM = SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM,
        //! Two 16-bit unsigned integers, normalized to the range 0 to 1.
        USHORT2_NORM = SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM,
        //! Four 16-bit unsigned integers, normalized to the range 0 to 1.
        USHORT4_NORM = SDL_GPU_VERTEXELEMENTFORMAT_USHORT4_NORM,
        //! Two 16-bit floats.
        HALF2 = SDL_GPU_VERTEXELEMENTFORMAT_HALF2,
        //! Four 16-bit floats.
        HALF4 = SDL_GPU_VERTEXELEMENTFORMAT_HALF4,
    };

    //! How often a vertex buffer advances.
    //!
    //! @see SDL_GPUVertexInputRate
    enum class VertexInputRate : std::underlying_type_t<SDL_GPUVertexInputRate> {
        //! Attribute addressing is a function of the vertex index.
        VERTEX = SDL_GPU_VERTEXINPUTRATE_VERTEX,
        //! Attribute addressing is a function of the instance index.
        INSTANCE = SDL_GPU_VERTEXINPUTRATE_INSTANCE,
    };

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
    GPUGraphicsPipelineBuilder &primitiveType(PrimitiveType type);

    //! Appends a vertex buffer description.
    GPUGraphicsPipelineBuilder &vertexBuffer(SDL_GPUVertexBufferDescription const &description);

    //! Appends a vertex buffer description made from a slot, pitch and input rate.
    GPUGraphicsPipelineBuilder &vertexBuffer(std::uint32_t slot, std::uint32_t pitch,
                                             VertexInputRate inputRate = VertexInputRate::VERTEX);

    //! Appends a vertex attribute.
    GPUGraphicsPipelineBuilder &vertexAttribute(SDL_GPUVertexAttribute const &attribute);

    //! Appends a vertex attribute made from a location, buffer slot, format and offset.
    GPUGraphicsPipelineBuilder &vertexAttribute(std::uint32_t location, std::uint32_t bufferSlot,
                                                VertexElementFormat format, std::uint32_t offset);

    //! Sets the rasterizer state.
    GPUGraphicsPipelineBuilder &rasterizer(SDL_GPURasterizerState const &state);

    //! Sets the multisample state.
    GPUGraphicsPipelineBuilder &multisample(SDL_GPUMultisampleState const &state);

    //! Sets the depth and stencil state.
    GPUGraphicsPipelineBuilder &depthStencil(SDL_GPUDepthStencilState const &state);

    //! Appends a color target.
    GPUGraphicsPipelineBuilder &colorTarget(GPUTextureFormat format, SDL_GPUColorTargetBlendState const &blend = {});

    //! Sets the format of the depth-stencil target.
    GPUGraphicsPipelineBuilder &depthStencilFormat(GPUTextureFormat format);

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
