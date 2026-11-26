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

GPUComputePipeline::GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipelineCreateInfo const &info)
    : info_{}
{
    pipeline_ = SDL_CreateGPUComputePipeline(device.get(), &info);
    if (pipeline_ != nullptr)
    {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

GPUComputePipeline::GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
                                       SDL_GPUComputePipelineCreateInfo const &info) noexcept
    : info_{}
{
    if (pipeline != nullptr && device.get() != nullptr)
    {
        device_ = device;
        pipeline_ = pipeline;
        info_ = withoutPointers(info);
    }
}

GPUComputePipeline::GPUComputePipeline() noexcept : info_{} {}

GPUComputePipeline::~GPUComputePipeline()
{
    if (SDL_GPUComputePipeline *pipeline = get())
    {
        SDL_ReleaseGPUComputePipeline(device_.get(), pipeline);
    }
}

GPUComputePipeline::GPUComputePipeline(GPUComputePipeline &&other) noexcept
    : device_(std::move(other.device_)), pipeline_(std::exchange(other.pipeline_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUComputePipelineCreateInfo{}))
{
}

GPUComputePipeline &GPUComputePipeline::operator=(GPUComputePipeline &&other) noexcept
{
    if (this != &other)
    {
        GPUComputePipeline moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GPUComputePipeline *GPUComputePipeline::get() const noexcept
{
    return device_.get() != nullptr ? pipeline_ : nullptr;
}

GPUDevice GPUComputePipeline::getDevice() const noexcept
{
    return device_;
}

SDL_GPUComputePipeline *GPUComputePipeline::release() noexcept
{
    SDL_GPUComputePipeline *result = get();
    pipeline_ = nullptr;
    info_ = SDL_GPUComputePipelineCreateInfo{};
    device_.reset();
    return result;
}

void GPUComputePipeline::reset() noexcept
{
    GPUComputePipeline empty;
    swap(empty);
}

void GPUComputePipeline::reset(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
                               SDL_GPUComputePipelineCreateInfo const &info) noexcept
{
    if (pipeline != pipeline_)
    {
        GPUComputePipeline adopted(device, pipeline, info);
        swap(adopted);
    }
}

void GPUComputePipeline::swap(GPUComputePipeline &other) noexcept
{
    device_.swap(other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
