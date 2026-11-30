#include "GPUGraphicsPipeline.h"

#include <utility>

namespace
{

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUGraphicsPipelineCreateInfo withoutPointers(SDL_GPUGraphicsPipelineCreateInfo info) noexcept
{
    info.vertex_shader = nullptr;
    info.fragment_shader = nullptr;
    info.vertex_input_state.vertex_buffer_descriptions = nullptr;
    info.vertex_input_state.vertex_attributes = nullptr;
    info.target_info.color_target_descriptions = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

//! @details Wraps SDL_CreateGPUGraphicsPipeline. On failure, the GPUGraphicsPipeline owns nothing; call SDL_GetError
//! for the reason.
//! @param	device	The device that creates the pipeline (see also GPUDevice::createGraphicsPipeline)
//! @param	info	The description of the pipeline. The shaders and the arrays it points to are needed only
//!					while the pipeline is created; the shaders can be released afterward (see GPUShader).
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipelineCreateInfo const &info)
    : info_{}
{
    pipeline_ = SDL_CreateGPUGraphicsPipeline(device.get(), &info);
    if (pipeline_ != nullptr)
    {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

//! @param	device		The device that created the pipeline
//! @param	pipeline	The pipeline to own. It may be nullptr.
//! @param	info		The description the pipeline was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUGraphicsPipeline. The device must be the device
//!            that created the pipeline; a non-null pipeline with an empty device is not kept and leaks.
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                                         SDL_GPUGraphicsPipelineCreateInfo const &info) noexcept
    : info_{}
{
    if (pipeline != nullptr && device.get() != nullptr)
    {
        device_ = device;
        pipeline_ = pipeline;
        info_ = withoutPointers(info);
    }
}

GPUGraphicsPipeline::GPUGraphicsPipeline() noexcept : info_{} {}

//! @details Wraps SDL_ReleaseGPUGraphicsPipeline.
GPUGraphicsPipeline::~GPUGraphicsPipeline()
{
    if (SDL_GPUGraphicsPipeline *pipeline = get())
    {
        SDL_ReleaseGPUGraphicsPipeline(device_.get(), pipeline);
    }
}

//! @param	other	The GPUGraphicsPipeline to take the pipeline from
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUGraphicsPipeline &&other) noexcept
    : device_(std::move(other.device_)), pipeline_(std::exchange(other.pipeline_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUGraphicsPipelineCreateInfo{}))
{
}

//! @details Self-move leaves the pipeline alone.
//! @param	other	The GPUGraphicsPipeline to take the pipeline from
//! @return	This GPUGraphicsPipeline
GPUGraphicsPipeline &GPUGraphicsPipeline::operator=(GPUGraphicsPipeline &&other) noexcept
{
    if (this != &other)
    {
        GPUGraphicsPipeline moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUGraphicsPipeline on it.
//! @return	The pipeline, or nullptr
SDL_GPUGraphicsPipeline *GPUGraphicsPipeline::get() const noexcept
{
    return device_.get() != nullptr ? pipeline_ : nullptr;
}

//! @return	The device
GPUDevice GPUGraphicsPipeline::getDevice() const noexcept
{
    return device_;
}

//! @warning   Ownership is transferred. The caller must call SDL_ReleaseGPUGraphicsPipeline on the returned
//!            pointer, with the device: call getDevice first and keep that GPUDevice until then, because release
//!            drops the pipeline's share and may destroy the device.
//! @return	The pipeline, or nullptr
SDL_GPUGraphicsPipeline *GPUGraphicsPipeline::release() noexcept
{
    SDL_GPUGraphicsPipeline *result = get();
    pipeline_ = nullptr;
    info_ = SDL_GPUGraphicsPipelineCreateInfo{};
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUGraphicsPipeline.
void GPUGraphicsPipeline::reset() noexcept
{
    GPUGraphicsPipeline empty;
    swap(empty);
}

//! @param	device		The device that created the pipeline
//! @param	pipeline	The pipeline to own. It may be nullptr.
//! @param	info		The description the pipeline was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUGraphicsPipeline. The device must be the device
//!            that created the pipeline; a non-null pipeline with an empty device is not kept and leaks.
void GPUGraphicsPipeline::reset(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                                SDL_GPUGraphicsPipelineCreateInfo const &info /* = {} */) noexcept
{
    if (pipeline != pipeline_)
    {
        GPUGraphicsPipeline adopted(device, pipeline, info);
        swap(adopted);
    }
}

//! @param	other	The GPUGraphicsPipeline to exchange with
void GPUGraphicsPipeline::swap(GPUGraphicsPipeline &other) noexcept
{
    device_.swap(other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
