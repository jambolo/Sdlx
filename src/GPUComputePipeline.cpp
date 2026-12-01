#include "GPUComputePipeline.h"

#include "GPUShaderLoad.h"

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

//! @details Wraps SDL_CreateGPUComputePipeline. On failure (for example, when the device doesn't accept the code's
//! format), the GPUComputePipeline owns nothing; call SDL_GetError for the reason.
//! @param	device	The device that creates the pipeline (see also GPUDevice::createComputePipeline)
//! @param	info	The description of the pipeline: its code, format, entry point, the numbers of resources it
//!					uses and its thread counts, which must match the code. The shader's resources must be bound
//!					in the order SDL_CreateGPUComputePipeline describes. The drivers copy or compile the code
//!					while creating the pipeline, so it can be freed afterward.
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

//! @param	device		The device that created the pipeline
//! @param	pipeline	The pipeline to own. It may be nullptr.
//! @param	info		The description the pipeline was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline. The device must be the device
//!            that created the pipeline. A non-null pipeline with an empty device is not kept and leaks.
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

//! @details Wraps SDL_CreateGPUComputePipeline. The file is `<directory>/<name>.spv` (SPIR-V),
//! `<directory>/<name>.dxil` (DXIL) or `<directory>/<name>.msl` (MSL), chosen by the format in that order of
//! preference; an empty directory means the file name alone, and a directory that ends in a slash or backslash is
//! not given another. The entry point is main, or main0 for MSL. There is no fallback: if the file of the first
//! accepted format can't be read, the load fails.
//! @param	device		The device that creates the pipeline
//! @param	directory	The directory of the shader files
//! @param	name		The file name without the extension
//! @param	info		The numbers of resources the shader uses, its thread counts and its props. The code,
//!						code_size, entrypoint and format fields are ignored and replaced from the loaded file.
//! @return	The pipeline, or an empty GPUComputePipeline on failure; call SDL_GetError for the reason.
GPUComputePipeline GPUComputePipeline::load(GPUDevice const &device, std::string const &directory,
                                            std::string const &name, SDL_GPUComputePipelineCreateInfo const &info)
{
    detail::ShaderCode code;
    if (!detail::loadShaderCode(device, directory, name, code))
    {
        return GPUComputePipeline();
    }
    SDL_GPUComputePipelineCreateInfo filled = info;
    filled.code = code.code;
    filled.code_size = code.size;
    filled.entrypoint = code.entrypoint;
    filled.format = code.format;
    return GPUComputePipeline(device, filled);
}

//! @details Wraps SDL_CreateGPUComputePipeline. The order is SPIR-V, DXIL, MSL, DXBC. The entry point is main, or
//! main0 for MSL.
//! @param	device	The device that creates the pipeline
//! @param	blobs	The code in each format; missing formats are skipped
//! @param	info	The numbers of resources the shader uses, its thread counts and its props. The code,
//!					code_size, entrypoint and format fields are ignored and replaced from the chosen blob.
//! @return	The pipeline, or an empty GPUComputePipeline on failure; call SDL_GetError for the reason.
GPUComputePipeline GPUComputePipeline::load(GPUDevice const &device, GPUShaderBlobs const &blobs,
                                            SDL_GPUComputePipelineCreateInfo const &info)
{
    detail::ShaderCode code;
    if (!detail::selectShaderCode(device, blobs, code))
    {
        return GPUComputePipeline();
    }
    SDL_GPUComputePipelineCreateInfo filled = info;
    filled.code = code.code;
    filled.code_size = code.size;
    filled.entrypoint = code.entrypoint;
    filled.format = code.format;
    return GPUComputePipeline(device, filled);
}

GPUComputePipeline::GPUComputePipeline() noexcept : info_{} {}

//! @details Wraps SDL_ReleaseGPUComputePipeline.
GPUComputePipeline::~GPUComputePipeline()
{
    if (SDL_GPUComputePipeline *pipeline = get())
    {
        SDL_ReleaseGPUComputePipeline(device_.get(), pipeline);
    }
}

//! @param	other	The GPUComputePipeline to take the pipeline from
GPUComputePipeline::GPUComputePipeline(GPUComputePipeline &&other) noexcept
    : device_(std::move(other.device_)), pipeline_(std::exchange(other.pipeline_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUComputePipelineCreateInfo{}))
{
}

//! @param	other	The GPUComputePipeline to take the pipeline from
//! @return	This GPUComputePipeline
GPUComputePipeline &GPUComputePipeline::operator=(GPUComputePipeline &&other) noexcept
{
    if (this != &other)
    {
        GPUComputePipeline moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUComputePipeline on it.
//! @return	The pipeline, or nullptr
SDL_GPUComputePipeline *GPUComputePipeline::get() const noexcept
{
    return device_.get() != nullptr ? pipeline_ : nullptr;
}

//! @return	The device
GPUDevice GPUComputePipeline::getDevice() const noexcept
{
    return device_;
}

//! @warning   Ownership is transferred. The caller must call SDL_ReleaseGPUComputePipeline on the returned
//!            pointer, with the device: call getDevice first and keep that GPUDevice until then, because release
//!            drops the pipeline's share and may destroy the device.
//! @return	The pipeline, or nullptr
SDL_GPUComputePipeline *GPUComputePipeline::release() noexcept
{
    SDL_GPUComputePipeline *result = get();
    pipeline_ = nullptr;
    info_ = SDL_GPUComputePipelineCreateInfo{};
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUComputePipeline.
void GPUComputePipeline::reset() noexcept
{
    GPUComputePipeline empty;
    swap(empty);
}

//! @param	device		The device that created the pipeline
//! @param	pipeline	The pipeline to own. It may be nullptr.
//! @param	info		The description the pipeline was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline. The device must be the device
//!            that created the pipeline. A non-null pipeline with an empty device is not kept and leaks.
void GPUComputePipeline::reset(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
                               SDL_GPUComputePipelineCreateInfo const &info) noexcept
{
    if (pipeline != pipeline_)
    {
        GPUComputePipeline adopted(device, pipeline, info);
        swap(adopted);
    }
}

//! @param	other	The GPUComputePipeline to exchange with
void GPUComputePipeline::swap(GPUComputePipeline &other) noexcept
{
    device_.swap(other.device_);
    std::swap(pipeline_, other.pipeline_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
