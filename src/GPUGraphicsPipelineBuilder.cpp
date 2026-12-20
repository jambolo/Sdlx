#include "GPUGraphicsPipelineBuilder.h"

#include <cstdint>
#include <utility>

namespace Sdlx {

GPUGraphicsPipelineBuilder::GPUGraphicsPipelineBuilder() = default;

GPUGraphicsPipelineBuilder::GPUGraphicsPipelineBuilder(GPUGraphicsPipelineBuilder &&) noexcept = default;

//! @details The shaders held before, if any, are released. The source is left with no shaders or lists.
//!
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::operator=(GPUGraphicsPipelineBuilder &&) noexcept = default;

//! @details The builder takes ownership of the shader and keeps it until it is replaced or the builder is destroyed.
//! The shader set before, if any, is released.
//!
//! @param shader The vertex shader, created from the device that build will be given
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexShader(GPUShader &&shader) {
    vertexShader_ = std::move(shader);
    return *this;
}

//! @details The builder takes ownership of the shader and keeps it until it is replaced or the builder is destroyed.
//! The shader set before, if any, is released.
//!
//! @param shader The fragment shader, created from the device that build will be given
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::fragmentShader(GPUShader &&shader) {
    fragmentShader_ = std::move(shader);
    return *this;
}

//! @details The primitive type says how the vertices form points, lines or triangles. The default is
//! GPUGraphicsPipelineBuilder::PrimitiveType::TRIANGLE_LIST.
//!
//! @param type The primitive type
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::primitiveType(GPUGraphicsPipelineBuilder::PrimitiveType type) {
    info_.primitive_type = static_cast<SDL_GPUPrimitiveType>(type);
    return *this;
}

//! @details A vertex buffer description gives the slot of a vertex buffer that the pipeline reads, the distance
//! between its elements, and whether it advances per vertex or per instance. Bind the buffers at these slots in the
//! render pass (see GPURenderPass::bindVertexBuffer). Each call adds one description.
//!
//! @param description The vertex buffer description
//! @return This builder.
GPUGraphicsPipelineBuilder &
GPUGraphicsPipelineBuilder::vertexBuffer(SDL_GPUVertexBufferDescription const &description) {
    vertexBuffers_.push_back(description);
    return *this;
}

//! @details It does the same as the other overload, with an instance step rate of 0. Each call adds one description.
//!
//! @param slot The binding slot of the buffer
//! @param pitch The size in bytes of one element
//! @param inputRate Whether the buffer advances per vertex or per instance
//! @return This builder.
GPUGraphicsPipelineBuilder &
GPUGraphicsPipelineBuilder::vertexBuffer(std::uint32_t slot, std::uint32_t pitch,
                                         GPUGraphicsPipelineBuilder::VertexInputRate inputRate) {
    SDL_GPUVertexBufferDescription description{};
    description.slot = slot;
    description.pitch = pitch;
    description.input_rate = static_cast<SDL_GPUVertexInputRate>(inputRate);
    description.instance_step_rate = 0;
    vertexBuffers_.push_back(description);
    return *this;
}

//! @details A vertex attribute is one input of the vertex shader: its location, the slot of the vertex buffer it is
//! read from, its format, and its offset in the buffer's elements. Each call adds one attribute.
//!
//! @param attribute The vertex attribute
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexAttribute(SDL_GPUVertexAttribute const &attribute) {
    vertexAttributes_.push_back(attribute);
    return *this;
}

//! @details It does the same as the other overload. Each call adds one attribute.
//!
//! @param location The shader input location
//! @param bufferSlot The slot of the vertex buffer the attribute reads
//! @param format The element format
//! @param offset The byte offset of the attribute in the element
//! @return This builder.
GPUGraphicsPipelineBuilder &
GPUGraphicsPipelineBuilder::vertexAttribute(std::uint32_t location, std::uint32_t bufferSlot,
                                            GPUGraphicsPipelineBuilder::VertexElementFormat format,
                                            std::uint32_t offset) {
    SDL_GPUVertexAttribute attribute{};
    attribute.location = location;
    attribute.buffer_slot = bufferSlot;
    attribute.format = static_cast<SDL_GPUVertexElementFormat>(format);
    attribute.offset = offset;
    vertexAttributes_.push_back(attribute);
    return *this;
}

//! @details The rasterizer state sets the fill mode, the culling, the front face, the depth bias and depth clipping.
//! The default fills polygons, culls nothing and treats counter-clockwise triangles as front-facing.
//!
//! @param state The rasterizer state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::rasterizer(SDL_GPURasterizerState const &state) {
    info_.rasterizer_state = state;
    return *this;
}

//! @details The multisample state sets the number of samples per pixel, and alpha-to-coverage. The default is a sample
//! count of 1.
//!
//! @param state The multisample state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::multisample(SDL_GPUMultisampleState const &state) {
    info_.multisample_state = state;
    return *this;
}

//! @details The depth and stencil state turns the depth and stencil tests on or off and sets how they compare and
//! write. The default turns both tests off. The tests use the depth-stencil target, whose format is set with
//! depthStencilFormat.
//!
//! @param state The depth and stencil state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::depthStencil(SDL_GPUDepthStencilState const &state) {
    info_.depth_stencil_state = state;
    return *this;
}

//! @details Each call adds one color target, so the first call describes target 0, the next target 1, and so on, in
//! the order of the color targets given when a render pass begins.
//!
//! @param format The texture format of the target, such as GPUDevice::getSwapchainTextureFormat for a window
//! @param blend The blend state of the target; the default does not blend
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::colorTarget(GPUTextureFormat format,
                                                                    SDL_GPUColorTargetBlendState const &blend) {
    SDL_GPUColorTargetDescription description{};
    description.format = static_cast<SDL_GPUTextureFormat>(format);
    description.blend_state = blend;
    colorTargets_.push_back(description);
    return *this;
}

//! @details By default the pipeline has no depth-stencil target; this gives it one, of the given format.
//!
//! @param format The texture format of the depth-stencil target
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::depthStencilFormat(GPUTextureFormat format) {
    info_.target_info.depth_stencil_format = static_cast<SDL_GPUTextureFormat>(format);
    info_.target_info.has_depth_stencil_target = true;
    return *this;
}

//! @details The builder keeps ownership of the shader.
//!
//! @return The vertex shader, which is empty if none has been set.
GPUShader const &GPUGraphicsPipelineBuilder::getVertexShader() const noexcept { return vertexShader_; }

//! @details The builder keeps ownership of the shader.
//!
//! @return The fragment shader, which is empty if none has been set.
GPUShader const &GPUGraphicsPipelineBuilder::getFragmentShader() const noexcept { return fragmentShader_; }

//! @details Its pointers point into this builder and stay valid until the builder is modified, moved from or
//! destroyed. Its props field is 0.
//!
//! @return The description.
SDL_GPUGraphicsPipelineCreateInfo GPUGraphicsPipelineBuilder::getInfo() const noexcept {
    SDL_GPUGraphicsPipelineCreateInfo info = info_;
    info.vertex_shader = vertexShader_.get();
    info.fragment_shader = fragmentShader_.get();
    info.vertex_input_state.vertex_buffer_descriptions = vertexBuffers_.empty() ? nullptr : vertexBuffers_.data();
    info.vertex_input_state.num_vertex_buffers = static_cast<std::uint32_t>(vertexBuffers_.size());
    info.vertex_input_state.vertex_attributes = vertexAttributes_.empty() ? nullptr : vertexAttributes_.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<std::uint32_t>(vertexAttributes_.size());
    info.target_info.color_target_descriptions = colorTargets_.empty() ? nullptr : colorTargets_.data();
    info.target_info.num_color_targets = static_cast<std::uint32_t>(colorTargets_.size());
    info.props = 0;
    return info;
}

//! @details The builder keeps its shaders, so build can be called again. It fails if the device is empty, if a shader
//! is missing, or if a shader belongs to another device. Other mistakes in the description are reported only by a
//! device created in debug mode.
//!
//! @param device The device that creates the pipeline; it must be the device of both shaders
//! @return The pipeline, or an empty GPUGraphicsPipeline on failure; call SDL_GetError for the reason.
GPUGraphicsPipeline GPUGraphicsPipelineBuilder::build(GPUDevice const &device) const {
    if (device.get() == nullptr) {
        SDL_SetError("Invalid GPU device");
        return GPUGraphicsPipeline();
    }
    if (!vertexShader_) {
        SDL_SetError("The pipeline has no vertex shader");
        return GPUGraphicsPipeline();
    }
    if (!fragmentShader_) {
        SDL_SetError("The pipeline has no fragment shader");
        return GPUGraphicsPipeline();
    }
    if (vertexShader_.getDevice().get() != device.get()) {
        SDL_SetError("The vertex shader belongs to another GPU device");
        return GPUGraphicsPipeline();
    }
    if (fragmentShader_.getDevice().get() != device.get()) {
        SDL_SetError("The fragment shader belongs to another GPU device");
        return GPUGraphicsPipeline();
    }
    return GPUGraphicsPipeline(device, getInfo());
}

} // namespace Sdlx
