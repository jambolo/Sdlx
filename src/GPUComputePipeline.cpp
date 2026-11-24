#include "GPUComputePipeline.h"

#include <utility>

namespace
{

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUComputePipelineCreateInfo withoutPointers(SDL_GPUComputePipelineCreateInfo info) noexcept
{
    info.code = nullptr;
    info.entrypoint = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

GPUComputePipeline::GPUComputePipeline(SDL_GPUDevice *device, SDL_GPUComputePipelineCreateInfo const &info)
    : device_(device), pipeline_(SDL_CreateGPUComputePipeline(device, &info)), info_(withoutPointers(info))
{
    if (pipeline_ == nullptr)
    {
        device_ = nullptr;
        info_ = SDL_GPUComputePipelineCreateInfo{};
    }
}

GPUComputePipeline::GPUComputePipeline(SDL_GPUDevice *device, SDL_GPUComputePipeline *pipeline,
                                       SDL_GPUComputePipelineCreateInfo const &info) noexcept
    : device_(pipeline != nullptr ? device : nullptr), pipeline_(pipeline),
      info_(pipeline != nullptr ? withoutPointers(info) : SDL_GPUComputePipelineCreateInfo{})
{
}

GPUComputePipeline::GPUComputePipeline(GPUComputePipeline &&other) noexcept
    : device_(other.device_), pipeline_(other.pipeline_), info_(other.info_)
{
    other.device_ = nullptr;
    other.pipeline_ = nullptr;
    other.info_ = SDL_GPUComputePipelineCreateInfo{};
}

// Self-move leaves the pipeline alone: reset does nothing when given the pipeline it already holds.
GPUComputePipeline &GPUComputePipeline::operator=(GPUComputePipeline &&other) noexcept
{
    if (this != &other)
    {
        SDL_GPUDevice *device = other.device_;
        SDL_GPUComputePipelineCreateInfo const info = other.info_;
        SDL_GPUComputePipeline *pipeline = other.release();
        reset(device, pipeline, info);
    }
    return *this;
}

SDL_GPUComputePipeline *GPUComputePipeline::release() noexcept
{
    SDL_GPUComputePipeline *pipeline = pipeline_;
    device_ = nullptr;
    pipeline_ = nullptr;
    info_ = SDL_GPUComputePipelineCreateInfo{};
    return pipeline;
}

void GPUComputePipeline::reset(SDL_GPUDevice *device /* = nullptr */,
                               SDL_GPUComputePipeline *pipeline /* = nullptr */,
                               SDL_GPUComputePipelineCreateInfo const &info /* = {} */) noexcept
{
    if (pipeline != pipeline_)
    {
        SDL_GPUDevice *oldDevice = device_;
        SDL_GPUComputePipeline *oldPipeline = pipeline_;
        device_ = pipeline != nullptr ? device : nullptr;
        pipeline_ = pipeline;
        info_ = pipeline != nullptr ? withoutPointers(info) : SDL_GPUComputePipelineCreateInfo{};
        destroy(oldDevice, oldPipeline);
    }
}

void GPUComputePipeline::swap(GPUComputePipeline &other) noexcept
{
    std::swap(device_, other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

void GPUComputePipeline::destroy(SDL_GPUDevice *device, SDL_GPUComputePipeline *pipeline) noexcept
{
    if (pipeline != nullptr)
    {
        SDL_ReleaseGPUComputePipeline(device, pipeline);
    }
}

} // namespace Sdlx
