#pragma once

#include <SDL3/SDL.h>

#include <string>

#include "GPUDevice.h"
#include "GPUShader.h"

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUComputePipeline.
//!
//! A compute pipeline is a compute shader, compiled ahead of time in a format the device accepts (see
//! GPUDevice::getShaderFormats), with the numbers of resources it uses and its thread group size. It is bound in a
//! compute pass with SDL_BindGPUComputePipeline and run with SDL_DispatchGPUCompute.
//!
//! A GPUComputePipeline owns at most one SDL_GPUComputePipeline, and keeps a copy of the GPUDevice that created it. It
//! releases the pipeline with SDL_ReleaseGPUComputePipeline when the GPUComputePipeline is destroyed or given a
//! different pipeline. SDL frees the pipeline once the GPU has finished with it. A default-constructed or moved-from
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
//! The GPUComputePipeline keeps a copy of its GPUDevice, so the device lives at least as long as the pipeline. The
//! GPUComputePipeline reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device)
//! and, for a pipeline of a borrowed GPUDevice, once SDL destroys that device.
//!
//! @warning    A pipeline of a borrowed GPUDevice does not keep the device alive.

class GPUComputePipeline
{
  public:
    //! Creates a compute pipeline.
    GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipelineCreateInfo const &info);

    //! Takes ownership of a compute pipeline.
    GPUComputePipeline(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
                       SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Loads a compute pipeline from a file, in the first format the device accepts. The file is
    //! <directory>/<name>.spv (SPIR-V), <directory>/<name>.dxil (DXIL) or <directory>/<name>.msl (MSL), chosen by
    //! the format in that order of preference; an empty directory means the file name alone, and a directory that ends
    //! in a slash or backslash is not given another. The entry point is main, or main0 for MSL. There is no fallback:
    //! if the file of the first accepted format can't be read, the load fails. On failure, an empty
    //! GPUComputePipeline is returned; call SDL_GetError for the reason.
    //!
    //! @param	device		The device that creates the pipeline
    //! @param	directory	The directory of the shader files
    //! @param	name		The file name without the extension
    //! @param	info		The numbers of resources the shader uses, its thread counts and its props. The code,
    //!						code_size, entrypoint and format fields are ignored and replaced from the loaded file.
    [[nodiscard]] static GPUComputePipeline load(GPUDevice const &device, std::string const &directory,
                                                 std::string const &name, SDL_GPUComputePipelineCreateInfo const &info);

    //! Creates a compute pipeline from code in memory, using the first blob the device accepts that is present. The
    //! order is SPIR-V, DXIL, MSL, DXBC. The entry point is main, or main0 for MSL. On failure, an empty
    //! GPUComputePipeline is returned; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the pipeline
    //! @param	blobs	The code in each format; missing formats are skipped
    //! @param	info	The numbers of resources the shader uses, its thread counts and its props. The code,
    //!					code_size, entrypoint and format fields are ignored and replaced from the chosen blob.
    [[nodiscard]] static GPUComputePipeline load(GPUDevice const &device, GPUShaderBlobs const &blobs,
                                                 SDL_GPUComputePipelineCreateInfo const &info);

    //! Creates a GPUComputePipeline that owns nothing.
    GPUComputePipeline() noexcept;

    //! Destroys the GPUComputePipeline, releasing the owned pipeline if there is one.
    ~GPUComputePipeline();

    //! Not allowed: a GPUComputePipeline can be moved but not copied.
    GPUComputePipeline(GPUComputePipeline const &) = delete;

    //! Not allowed: a GPUComputePipeline can be moved but not copied.
    GPUComputePipeline &operator=(GPUComputePipeline const &) = delete;

    //! Move constructor.
    GPUComputePipeline(GPUComputePipeline &&other) noexcept;

    //! Move-assignment operator.
    GPUComputePipeline &operator=(GPUComputePipeline &&other) noexcept;

    //! Returns the owned pipeline, or nullptr if there is none (or after SDL_Quit).
    SDL_GPUComputePipeline *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the pipeline, or an empty GPUDevice if none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the pipeline was created with, or a description of zeros if it isn't known.
    //!
    //! Its code, entrypoint and props fields are always nullptr or 0, since what they pointed to may no longer exist;
    //! code_size, the resource counts and the thread counts are kept.
    //!
    //! @return	The description
    SDL_GPUComputePipelineCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUComputePipeline and returns it, or nullptr if there is none.
    SDL_GPUComputePipeline *release() noexcept;

    //! Releases the owned pipeline, if any, leaving the GPUComputePipeline empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUComputePipeline, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUComputePipeline *pipeline,
               SDL_GPUComputePipelineCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines.
    void swap(GPUComputePipeline &other) noexcept;

    //! Exchanges the SDL_GPUComputePipelines of two GPUComputePipelines.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUComputePipelines to exchange
    friend void swap(GPUComputePipeline &a, GPUComputePipeline &b) noexcept { a.swap(b); }

    //! Returns true if a pipeline is owned.
    //!
    //! @return	true if a pipeline is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                           // A copy of the device that created the pipeline; empty if none
    SDL_GPUComputePipeline *pipeline_ = nullptr; // The owned pipeline
    SDL_GPUComputePipelineCreateInfo info_;      // Its description, without its pointers and props
};

} // namespace Sdlx
