#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUComputePipeline.
//
//! A compute pipeline is a compute shader, compiled ahead of time in a format the device accepts (see
//! GPUDevice::getShaderFormats), with the numbers of resources it uses and its thread group size. It is bound in a
//! compute pass with SDL_BindGPUComputePipeline and run with SDL_DispatchGPUCompute.
//!
//! A GPUComputePipeline owns at most one SDL_GPUComputePipeline, together with the device that created it, and
//! releases it with SDL_ReleaseGPUComputePipeline when the GPUComputePipeline is destroyed or given a different
//! pipeline. SDL frees the pipeline once the GPU has finished with it. A default-constructed or moved-from
//! GPUComputePipeline owns nothing.
//!
//! An SDL_GPUComputePipeline has no reference count, so a GPUComputePipeline can be moved but not copied.
//!
//! An SDL_GPUComputePipeline can't be asked for its description, so a GPUComputePipeline keeps a copy of the
//! description it was created with (see getInfo), without the pointers in it.
//!
//! The wrapper never converts implicitly to SDL_GPUComputePipeline *. Call get to pass the pipeline to an SDL
//! function, or release to give up ownership of it.
//!
//! @warning    The device must outlive the GPUComputePipeline. Destroy or release every GPUComputePipeline before the
//!             GPUDevice.

class GPUComputePipeline
{
  public:
    //! Creates a compute pipeline. On failure (for example, when the device doesn't accept the code's format), the
    //! GPUComputePipeline owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the pipeline (see also GPUDevice::createComputePipeline)
    //! @param	info	The description of the pipeline: its code, format, entry point, the numbers of resources it
    //!					uses and its thread counts, which must match the code. The shader's resources must be bound
    //!					in the order SDL_CreateGPUComputePipeline describes. The drivers copy or compile the code
    //!					while creating the pipeline, so it can be freed afterward.
    GPUComputePipeline(SDL_GPUDevice *device, SDL_GPUComputePipelineCreateInfo const &info);

    //! Takes ownership of a compute pipeline.
    //!
    //! @param	device		The device that created the pipeline
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline.
    GPUComputePipeline(SDL_GPUDevice *device, SDL_GPUComputePipeline *pipeline,
                       SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Creates a GPUComputePipeline that owns nothing.
    GPUComputePipeline() noexcept : info_{} {}

    // Destructor.
    ~GPUComputePipeline() { destroy(device_, pipeline_); }

    GPUComputePipeline(GPUComputePipeline const &) = delete;
    GPUComputePipeline &operator=(GPUComputePipeline const &) = delete;

    //! Move constructor.
    GPUComputePipeline(GPUComputePipeline &&other) noexcept;

    //! Move-assignment operator.
    GPUComputePipeline &operator=(GPUComputePipeline &&other) noexcept;

    //! Returns the owned pipeline, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUComputePipeline on it.
    SDL_GPUComputePipeline *get() const noexcept { return pipeline_; }

    //! Returns the device that created the owned pipeline, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *getDevice() const noexcept { return device_; }

    //! Returns the description the pipeline was created with, or a description of zeros if it isn't known. Its code,
    //! entrypoint and props fields are always nullptr or 0, since what they pointed to may no longer exist;
    //! code_size, the resource counts and the thread counts are kept.
    SDL_GPUComputePipelineCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUComputePipeline and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_ReleaseGPUComputePipeline on the returned pointer,
    //!         with the device from getDevice, which must be called first.
    SDL_GPUComputePipeline *release() noexcept;

    //! Gains ownership of a new SDL_GPUComputePipeline, releasing the old one if there is one.
    //!
    //! @param	device		The device that created the pipeline, or nullptr if pipeline is nullptr
    //! @param	pipeline	The pipeline to own. It may be nullptr.
    //! @param	info		The description the pipeline was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUComputePipeline.
    void reset(SDL_GPUDevice *device = nullptr, SDL_GPUComputePipeline *pipeline = nullptr,
               SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines.
    //!
    //! @param	other	The GPUComputePipeline to exchange with
    void swap(GPUComputePipeline &other) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUComputePipelines to exchange
    friend void swap(GPUComputePipeline &a, GPUComputePipeline &b) noexcept { a.swap(b); }

    //! Returns true if a pipeline is owned.
    explicit operator bool() const noexcept { return pipeline_ != nullptr; }

  private:
    // Releases a pipeline, if there is one. SDL_ReleaseGPUComputePipeline(nullptr, nullptr) would set SDL's error
    // message.
    static void destroy(SDL_GPUDevice *device, SDL_GPUComputePipeline *pipeline) noexcept;

    SDL_GPUDevice *device_ = nullptr;            // The device that created the pipeline
    SDL_GPUComputePipeline *pipeline_ = nullptr; // The owned pipeline
    SDL_GPUComputePipelineCreateInfo info_;      // The description of the pipeline, without code, entrypoint or props
};

} // namespace Sdlx
