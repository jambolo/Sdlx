#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <string>

namespace Sdlx
{

//! Shader code in one format, in memory. Missing when code is nullptr or size is 0.
struct GPUShaderBlob
{
    Uint8 const *code = nullptr; //!< The code; MSL is UTF-8 source text
    std::size_t size = 0;        //!< Its size in bytes (for MSL, the source length)
};

//! The code of one shader (or compute pipeline) in several formats; any subset may be present.
struct GPUShaderBlobs
{
    GPUShaderBlob spirv; //!< SPIR-V, entry point main
    GPUShaderBlob dxil;  //!< DXIL, entry point main
    GPUShaderBlob msl;   //!< MSL source, entry point main0
    GPUShaderBlob dxbc;  //!< DXBC, entry point main
};

//! An owning wrapper for an SDL_GPUShader.
//!
//! A shader is a vertex or fragment program, compiled ahead of time in a format the device accepts (see
//! GPUDevice::getShaderFormats). Shaders are combined into a graphics pipeline; once the pipeline is created, the
//! shaders can be released, as SDL's own GPU tests do.
//!
//! A GPUShader owns at most one SDL_GPUShader, and keeps a copy of the GPUDevice that created it. It releases the
//! shader with SDL_ReleaseGPUShader when the GPUShader is destroyed or given a different shader. A default-constructed
//! or moved-from GPUShader owns nothing.
//!
//! Because the GPUShader keeps a copy of its GPUDevice, the device lives at least as long as the shader. The shader
//! reads as empty after SDL_Quit (no release call is made; the GPU objects leak with the device) and, for a shader of a
//! borrowed GPUDevice, once SDL destroys that device.
//!
//! An SDL_GPUShader has no reference count, so a GPUShader can be moved but not copied.
//!
//! An SDL_GPUShader can't be asked for its description, so a GPUShader keeps a copy of the description it was
//! created with (see getInfo), without the pointers in it.
//!
//! The wrapper never converts implicitly to SDL_GPUShader *. Call get to pass the shader to an SDL function, such as
//! SDL_CreateGPUGraphicsPipeline, or release to give up ownership of it.
//!
//! @warning    A shader of a borrowed GPUDevice does not keep the device alive.

class GPUShader
{
  public:
    //! Creates a shader.
    GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info);

    //! Takes ownership of a shader.
    GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Loads a shader from a file, in the first format the device accepts. The file is
    //! <directory>/<name>.spv (SPIR-V), <directory>/<name>.dxil (DXIL) or <directory>/<name>.msl (MSL), chosen by
    //! the format in that order of preference; an empty directory means the file name alone, and a directory that ends
    //! in a slash or backslash is not given another. The entry point is main, or main0 for MSL. There is no fallback:
    //! if the file of the first accepted format can't be read, the load fails. On failure, an empty GPUShader is
    //! returned; call SDL_GetError for the reason.
    //!
    //! @param	device				The device that creates the shader
    //! @param	directory			The directory of the shader files
    //! @param	name				The file name without the extension
    //! @param	stage				The stage of the shader
    //! @param	numSamplers			The number of samplers the shader uses
    //! @param	numStorageTextures	The number of storage textures the shader uses
    //! @param	numStorageBuffers	The number of storage buffers the shader uses
    //! @param	numUniformBuffers	The number of uniform buffers the shader uses
    [[nodiscard]] static GPUShader load(GPUDevice const &device, std::string const &directory, std::string const &name,
                                        SDL_GPUShaderStage stage, Uint32 numSamplers = 0, Uint32 numStorageTextures = 0,
                                        Uint32 numStorageBuffers = 0, Uint32 numUniformBuffers = 0);

    //! Creates a shader from code in memory, using the first blob the device accepts that is present. The order is
    //! SPIR-V, DXIL, MSL, DXBC. The entry point is main, or main0 for MSL. On failure, an empty GPUShader is
    //! returned; call SDL_GetError for the reason.
    //!
    //! @param	device				The device that creates the shader
    //! @param	blobs				The code in each format; missing formats are skipped
    //! @param	stage				The stage of the shader
    //! @param	numSamplers			The number of samplers the shader uses
    //! @param	numStorageTextures	The number of storage textures the shader uses
    //! @param	numStorageBuffers	The number of storage buffers the shader uses
    //! @param	numUniformBuffers	The number of uniform buffers the shader uses
    [[nodiscard]] static GPUShader load(GPUDevice const &device, GPUShaderBlobs const &blobs, SDL_GPUShaderStage stage,
                                        Uint32 numSamplers = 0, Uint32 numStorageTextures = 0,
                                        Uint32 numStorageBuffers = 0, Uint32 numUniformBuffers = 0);

    //! Creates a GPUShader that owns nothing.
    GPUShader() noexcept;

    //! Destroys the GPUShader, releasing the owned shader if there is one.
    ~GPUShader();

    //! Not allowed: a GPUShader can be moved but not copied.
    GPUShader(GPUShader const &) = delete;

    //! Not allowed: a GPUShader can be moved but not copied.
    GPUShader &operator=(GPUShader const &) = delete;

    //! Move constructor.
    GPUShader(GPUShader &&other) noexcept;

    //! Move-assignment operator.
    GPUShader &operator=(GPUShader &&other) noexcept;

    //! Returns the owned shader, or nullptr if there is none.
    SDL_GPUShader *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned shader, or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the shader was created with, or a description of zeros if it isn't known.
    //!
    //! Its code, entrypoint and props fields are always nullptr or 0, since what they pointed to may no longer exist;
    //! code_size is kept.
    //!
    //! @return	The description
    SDL_GPUShaderCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUShader and returns it, or nullptr if there is none.
    SDL_GPUShader *release() noexcept;

    //! Releases the owned shader, if any, leaving the GPUShader empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUShader, releasing the old one if there is one.
    void reset(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUShaders of two GPUShaders.
    void swap(GPUShader &other) noexcept;

    //! Exchanges the SDL_GPUShaders of two GPUShaders.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUShaders to exchange
    friend void swap(GPUShader &a, GPUShader &b) noexcept { a.swap(b); }

    //! Returns true if a shader is owned.
    //!
    //! @return	true if a shader is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                // A copy of the device that created the shader; empty if none
    SDL_GPUShader *shader_ = nullptr; // The owned shader
    SDL_GPUShaderCreateInfo info_;    // Its description, without its pointers and props
};

} // namespace Sdlx
