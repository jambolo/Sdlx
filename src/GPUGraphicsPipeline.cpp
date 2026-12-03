#include "GPUGraphicsPipeline.h"

#include <utility>

namespace {

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUGraphicsPipelineCreateInfo withoutPointers(SDL_GPUGraphicsPipelineCreateInfo info) noexcept {
    info.vertex_shader = nullptr;
    info.fragment_shader = nullptr;
    info.vertex_input_state.vertex_buffer_descriptions = nullptr;
    info.vertex_input_state.vertex_attributes = nullptr;
    info.target_info.color_target_descriptions = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx {

//! @details The shaders and the arrays that the description points to are needed only while the pipeline is created;
//! the shaders can be destroyed afterward. GPUDevice::createGraphicsPipeline does the same, and
//! GPUGraphicsPipelineBuilder fills in the description step by step.
//!
//! On failure, the GPUGraphicsPipeline is empty; call SDL_GetError for the reason.
//!
//! @param device The device that creates the pipeline
//! @param info The description of the pipeline
//! @see SDL_CreateGPUGraphicsPipeline
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipelineCreateInfo const &info)
    : info_{} {
    pipeline_ = SDL_CreateGPUGraphicsPipeline(device.get(), &info);
    if (pipeline_ != nullptr) {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

//! @details The GPUGraphicsPipeline releases the pipeline when it is destroyed. If the pipeline is nullptr or the
//! device is empty, the GPUGraphicsPipeline is empty; a pipeline given with an empty device is never released.
//!
//! @param device The device that created the pipeline
//! @param pipeline The pipeline to own, or nullptr
//! @param info The description the pipeline was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUGraphicsPipeline on the pipeline afterward.
//! @warning   The device must be the one that created the pipeline.
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                                         SDL_GPUGraphicsPipelineCreateInfo const &info) noexcept
    : info_{} {
    if (pipeline != nullptr && device.get() != nullptr) {
        device_ = device;
        pipeline_ = pipeline;
        info_ = withoutPointers(info);
    }
}

//! @details get returns nullptr, and every field of getInfo is 0.
GPUGraphicsPipeline::GPUGraphicsPipeline() noexcept : info_{} {}

//! @details It releases the pipeline, if it holds one. The pipeline is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUGraphicsPipeline
GPUGraphicsPipeline::~GPUGraphicsPipeline() {
    if (SDL_GPUGraphicsPipeline *pipeline = get()) {
        SDL_ReleaseGPUGraphicsPipeline(device_.get(), pipeline);
    }
}

//! @details other is left empty.
//! @param other The GPUGraphicsPipeline to move from
GPUGraphicsPipeline::GPUGraphicsPipeline(GPUGraphicsPipeline &&other) noexcept
    : device_(std::move(other.device_)), pipeline_(std::exchange(other.pipeline_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUGraphicsPipelineCreateInfo{})) {}

//! @details The pipeline this GPUGraphicsPipeline held before is released, and other is left empty. Moving a
//! GPUGraphicsPipeline to itself keeps its pipeline.
//! @param other The GPUGraphicsPipeline to move from
//! @return This GPUGraphicsPipeline.
GPUGraphicsPipeline &GPUGraphicsPipeline::operator=(GPUGraphicsPipeline &&other) noexcept {
    if (this != &other) {
        GPUGraphicsPipeline moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUGraphicsPipeline keeps ownership of the pipeline, so do not call SDL_ReleaseGPUGraphicsPipeline on
//! the pointer.
//! @return The pipeline, or nullptr if the GPUGraphicsPipeline is empty.
SDL_GPUGraphicsPipeline *GPUGraphicsPipeline::get() const noexcept {
    return device_.get() != nullptr ? pipeline_ : nullptr;
}

//! @details The result shares the device with the GPUGraphicsPipeline. It is empty if the GPUGraphicsPipeline is
//! empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUGraphicsPipeline::getDevice() const noexcept { return device_; }

//! @details The GPUGraphicsPipeline becomes empty and no longer releases the pipeline; the caller must release it with
//! SDL_ReleaseGPUGraphicsPipeline.
//! @warning   SDL_ReleaseGPUGraphicsPipeline needs the device. Call getDevice before release and keep that GPUDevice
//!            until the pipeline is released, because the device may be destroyed when the GPUGraphicsPipeline lets
//!            go of it.
//! @return The pipeline, or nullptr if the GPUGraphicsPipeline was empty.
SDL_GPUGraphicsPipeline *GPUGraphicsPipeline::release() noexcept {
    SDL_GPUGraphicsPipeline *result = get();
    pipeline_ = nullptr;
    info_ = SDL_GPUGraphicsPipelineCreateInfo{};
    device_.reset();
    return result;
}

//! @details The pipeline is freed once the GPU has finished with it.
//! @see SDL_ReleaseGPUGraphicsPipeline
void GPUGraphicsPipeline::reset() noexcept {
    GPUGraphicsPipeline empty;
    swap(empty);
}

//! @details The pipeline held before is released. Giving the pipeline that the GPUGraphicsPipeline already holds does
//! nothing. If the new pipeline is nullptr or the device is empty, the GPUGraphicsPipeline becomes empty; a pipeline
//! given with an empty device is never released.
//!
//! @param device The device that created the pipeline
//! @param pipeline The pipeline to own, or nullptr
//! @param info The description the pipeline was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUGraphicsPipeline on the pipeline afterward.
//! @warning   The device must be the one that created the pipeline.
void GPUGraphicsPipeline::reset(GPUDevice const &device, SDL_GPUGraphicsPipeline *pipeline,
                                SDL_GPUGraphicsPipelineCreateInfo const &info /* = {} */) noexcept {
    if (pipeline != pipeline_) {
        GPUGraphicsPipeline adopted(device, pipeline, info);
        swap(adopted);
    }
}

//! @details Their devices and descriptions are exchanged too.
//! @param other The GPUGraphicsPipeline to exchange with
void GPUGraphicsPipeline::swap(GPUGraphicsPipeline &other) noexcept {
    device_.swap(other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
