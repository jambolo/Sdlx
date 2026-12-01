#include "GPUGraphicsPipelineBuilder.h"

#include <utility>

namespace Sdlx
{

GPUGraphicsPipelineBuilder::GPUGraphicsPipelineBuilder() = default;

//! @details The source is left with no shaders or arrays.
GPUGraphicsPipelineBuilder::GPUGraphicsPipelineBuilder(GPUGraphicsPipelineBuilder &&) noexcept = default;

//! @details The shaders held before, if any, are released. The source is left with no shaders or arrays.
//!
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::operator=(GPUGraphicsPipelineBuilder &&) noexcept = default;

//! @param	shader	The shader, whose ownership the builder takes
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexShader(GPUShader &&shader)
{
    vertexShader_ = std::move(shader);
    return *this;
}

//! @param	shader	The shader, whose ownership the builder takes
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::fragmentShader(GPUShader &&shader)
{
    fragmentShader_ = std::move(shader);
    return *this;
}

//! @param	type	The primitive type
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::primitiveType(SDL_GPUPrimitiveType type)
{
    info_.primitive_type = type;
    return *this;
}

//! @param	description	The vertex buffer description
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexBuffer(SDL_GPUVertexBufferDescription const &description)
{
    vertexBuffers_.push_back(description);
    return *this;
}

//! @param	slot		The binding slot of the buffer
//! @param	pitch		The size in bytes of one element
//! @param	inputRate	Whether the buffer advances per vertex or per instance
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexBuffer(Uint32 slot, Uint32 pitch,
                                                                     SDL_GPUVertexInputRate inputRate)
{
    SDL_GPUVertexBufferDescription description{};
    description.slot = slot;
    description.pitch = pitch;
    description.input_rate = inputRate;
    description.instance_step_rate = 0;
    vertexBuffers_.push_back(description);
    return *this;
}

//! @param	attribute	The vertex attribute
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexAttribute(SDL_GPUVertexAttribute const &attribute)
{
    vertexAttributes_.push_back(attribute);
    return *this;
}

//! @param	location	The shader input location
//! @param	bufferSlot	The slot of the vertex buffer the attribute reads
//! @param	format		The element format
//! @param	offset		The byte offset of the attribute in the element
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::vertexAttribute(Uint32 location, Uint32 bufferSlot,
                                                                        SDL_GPUVertexElementFormat format,
                                                                        Uint32 offset)
{
    SDL_GPUVertexAttribute attribute{};
    attribute.location = location;
    attribute.buffer_slot = bufferSlot;
    attribute.format = format;
    attribute.offset = offset;
    vertexAttributes_.push_back(attribute);
    return *this;
}

//! @param	state	The rasterizer state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::rasterizer(SDL_GPURasterizerState const &state)
{
    info_.rasterizer_state = state;
    return *this;
}

//! @param	state	The multisample state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::multisample(SDL_GPUMultisampleState const &state)
{
    info_.multisample_state = state;
    return *this;
}

//! @param	state	The depth and stencil state
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::depthStencil(SDL_GPUDepthStencilState const &state)
{
    info_.depth_stencil_state = state;
    return *this;
}

//! @param	format	The texture format of the target
//! @param	blend	The blend state of the target; the default does not blend
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::colorTarget(SDL_GPUTextureFormat format,
                                                                    SDL_GPUColorTargetBlendState const &blend)
{
    SDL_GPUColorTargetDescription description{};
    description.format = format;
    description.blend_state = blend;
    colorTargets_.push_back(description);
    return *this;
}

//! @param	format	The texture format of the depth-stencil target
//! @return This builder.
GPUGraphicsPipelineBuilder &GPUGraphicsPipelineBuilder::depthStencilFormat(SDL_GPUTextureFormat format)
{
    info_.target_info.depth_stencil_format = format;
    info_.target_info.has_depth_stencil_target = true;
    return *this;
}

//! @return The vertex shader.
GPUShader const &GPUGraphicsPipelineBuilder::getVertexShader() const noexcept
{
    return vertexShader_;
}

//! @return The fragment shader.
GPUShader const &GPUGraphicsPipelineBuilder::getFragmentShader() const noexcept
{
    return fragmentShader_;
}

//! @details Its pointers point into this builder and stay valid until the builder is modified, moved from or
//! destroyed. Its props field is 0.
//!
//! @return The description.
SDL_GPUGraphicsPipelineCreateInfo GPUGraphicsPipelineBuilder::getInfo() const noexcept
{
    SDL_GPUGraphicsPipelineCreateInfo info = info_;
    info.vertex_shader = vertexShader_.get();
    info.fragment_shader = fragmentShader_.get();
    info.vertex_input_state.vertex_buffer_descriptions = vertexBuffers_.empty() ? nullptr : vertexBuffers_.data();
    info.vertex_input_state.num_vertex_buffers = static_cast<Uint32>(vertexBuffers_.size());
    info.vertex_input_state.vertex_attributes = vertexAttributes_.empty() ? nullptr : vertexAttributes_.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(vertexAttributes_.size());
    info.target_info.color_target_descriptions = colorTargets_.empty() ? nullptr : colorTargets_.data();
    info.target_info.num_color_targets = static_cast<Uint32>(colorTargets_.size());
    info.props = 0;
    return info;
}

//! @details The builder keeps its shaders, so build may be called again. It refuses an empty device ("Invalid GPU
//! device"), a missing shader and a shader of another device itself, since they are otherwise checked only on a device
//! created in debug mode.
//!
//! @param	device	The device that creates the pipeline; it must be the device of both shaders
//! @return The pipeline, or an empty GPUGraphicsPipeline on failure; call SDL_GetError for the reason.
GPUGraphicsPipeline GPUGraphicsPipelineBuilder::build(GPUDevice const &device) const
{
    if (device.get() == nullptr)
    {
        SDL_SetError("Invalid GPU device");
        return GPUGraphicsPipeline();
    }
    if (!vertexShader_)
    {
        SDL_SetError("The pipeline has no vertex shader");
        return GPUGraphicsPipeline();
    }
    if (!fragmentShader_)
    {
        SDL_SetError("The pipeline has no fragment shader");
        return GPUGraphicsPipeline();
    }
    if (vertexShader_.getDevice().get() != device.get())
    {
        SDL_SetError("The vertex shader belongs to another GPU device");
        return GPUGraphicsPipeline();
    }
    if (fragmentShader_.getDevice().get() != device.get())
    {
        SDL_SetError("The fragment shader belongs to another GPU device");
        return GPUGraphicsPipeline();
    }
    return GPUGraphicsPipeline(device, getInfo());
}

} // namespace Sdlx
