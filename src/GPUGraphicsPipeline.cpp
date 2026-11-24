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

GPUGraphicsPipeline::GPUGraphicsPipeline(SDL_GPUDevice *device, SDL_GPUGraphicsPipelineCreateInfo const &info)
    : device_(device), pipeline_(SDL_CreateGPUGraphicsPipeline(device, &info)), info_(withoutPointers(info))
{
    if (pipeline_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUGraphicsPipelineCreateInfo{};
    }
}

GPUGraphicsPipeline::GPUGraphicsPipeline(SDL_GPUDevice *device, SDL_GPUGraphicsPipeline *pipeline,
                                         SDL_GPUGraphicsPipelineCreateInfo const &info) noexcept
    : device_(pipeline != nullptr ? device : nullptr), pipeline_(pipeline),
      info_(pipeline != nullptr ? withoutPointers(info) : SDL_GPUGraphicsPipelineCreateInfo{})
{
}

GPUGraphicsPipeline::GPUGraphicsPipeline(GPUGraphicsPipeline &&other) noexcept
    : device_(other.device_), pipeline_(other.pipeline_), info_(other.info_)
{
    other.device_ = nullptr;
    other.pipeline_ = nullptr;
    other.info_ = SDL_GPUGraphicsPipelineCreateInfo{};
}

// Self-move leaves the pipeline alone: reset does nothing when given the pipeline it already holds.
GPUGraphicsPipeline &GPUGraphicsPipeline::operator=(GPUGraphicsPipeline &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUGraphicsPipelineCreateInfo const info = other.info_;
        SDL_GPUGraphicsPipeline *pipeline = other.release();
        reset(device, pipeline, info);
    }
    return *this;
}

SDL_GPUGraphicsPipeline *GPUGraphicsPipeline::release() noexcept
{
    SDL_GPUGraphicsPipeline *pipeline = pipeline_;
    device_ = nullptr;
    pipeline_ = nullptr;
    info_ = SDL_GPUGraphicsPipelineCreateInfo{};
    return pipeline;
}

void GPUGraphicsPipeline::reset(SDL_GPUDevice *device /* = nullptr */,
                                SDL_GPUGraphicsPipeline *pipeline /* = nullptr */,
                                SDL_GPUGraphicsPipelineCreateInfo const &info /* = {} */) noexcept
{
    if (pipeline != pipeline_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUGraphicsPipeline *oldPipeline = pipeline_;
        device_ = pipeline != nullptr ? device : nullptr;
        pipeline_ = pipeline;
        info_ = pipeline != nullptr ? withoutPointers(info) : SDL_GPUGraphicsPipelineCreateInfo{};
        destroy(oldDevice, oldPipeline);
    }
}

void GPUGraphicsPipeline::swap(GPUGraphicsPipeline &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

void GPUGraphicsPipeline::destroy(SDL_GPUDevice *device, SDL_GPUGraphicsPipeline *pipeline) noexcept
{
    if (pipeline != nullptr)
    {
        SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    }
}

} // namespace Sdlx
