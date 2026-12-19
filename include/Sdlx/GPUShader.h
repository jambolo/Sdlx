#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>

namespace Sdlx {

//! Shader code in one format, in memory.
//!
//! A blob is missing when code is nullptr or size is 0.
struct GPUShaderBlob {
    std::uint8_t const *code = nullptr; //!< The code; MSL is UTF-8 source text.
    std::size_t size = 0;               //!< Its size in bytes (for MSL, the source length).
};

//! The code of one shader in several formats.
//!
//! Any subset of the formats may be present. GPUShader::load uses the first one, in the order SPIR-V, DXIL, MSL, DXBC,
//! that is present and that the device accepts.
struct GPUShaderBlobs {
    GPUShaderBlob spirv; //!< SPIR-V, entry point main.
    GPUShaderBlob dxil;  //!< DXIL, entry point main.
    GPUShaderBlob msl;   //!< MSL source, entry point main0.
    GPUShaderBlob dxbc;  //!< DXBC, entry point main.
};

//! A program that runs on the GPU for one stage of drawing.
//!
//! A shader is a vertex or fragment program, compiled ahead of time in a format the device accepts (see
//! GPUDevice::getShaderFormats). Create one from a GPUDevice: from a description, with the constructor or
//! GPUDevice::createShader, or with load, which picks the code in a format the device accepts, from files or from
//! memory. Shaders are combined into a GPUGraphicsPipeline (see GPUGraphicsPipelineBuilder); once the pipeline is
//! created, the shaders can be destroyed. getInfo returns the description the shader was created with, without its
//! code.
//!
//! A GPUShader is move-only, and releases its shader when it is destroyed. A GPUShader keeps its device alive: the
//! device is not destroyed while a shader created from it exists.
//!
//! A default-constructed or moved-from GPUShader is empty: get returns nullptr. A GPUShader also becomes empty after
//! SDL_Quit, and one created from a borrowed GPUDevice becomes empty when that device is destroyed. A shader that still
//! exists at SDL_Quit is never released.
//!
//! On failure, a constructor leaves the GPUShader empty, and load returns an empty GPUShader; call SDL_GetError for
//! the reason.
//!
//! get returns the SDL_GPUShader, for the SDL functions and structures that take one.
//!
//! @warning    A shader created from a borrowed GPUDevice does not keep the device alive.
//! @warning    Do not call SDL_ReleaseGPUShader on the pointer that get returns.
//! @see SDL_GPUShader, SDL_ReleaseGPUShader

class GPUShader {
  public:
    //! The stage of the graphics pipeline that a shader runs in.
    //!
    //! @see SDL_GPUShaderStage
    enum class Stage : std::underlying_type_t<SDL_GPUShaderStage> {
        //! The vertex stage.
        VERTEX = SDL_GPU_SHADERSTAGE_VERTEX,
        //! The fragment stage.
        FRAGMENT = SDL_GPU_SHADERSTAGE_FRAGMENT,
    };

    //! Creates a shader from a description.
    GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info);

    //! Takes ownership of an existing shader.
    GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Loads a shader from a file, in the first format the device accepts.
    [[nodiscard]] static GPUShader load(GPUDevice const &device, std::string const &directory, std::string const &name,
                                        Stage stage, std::uint32_t numSamplers = 0,
                                        std::uint32_t numStorageTextures = 0, std::uint32_t numStorageBuffers = 0,
                                        std::uint32_t numUniformBuffers = 0);

    //! Creates a shader from code in memory, in the first format the device accepts.
    [[nodiscard]] static GPUShader load(GPUDevice const &device, GPUShaderBlobs const &blobs, Stage stage,
                                        std::uint32_t numSamplers = 0, std::uint32_t numStorageTextures = 0,
                                        std::uint32_t numStorageBuffers = 0, std::uint32_t numUniformBuffers = 0);

    //! Creates an empty GPUShader.
    GPUShader() noexcept;

    //! Destroys the GPUShader.
    ~GPUShader();

    GPUShader(GPUShader const &) = delete;

    //! Not allowed: a GPUShader can be moved but not copied.
    GPUShader &operator=(GPUShader const &) = delete;

    //! Moves a shader from another GPUShader.
    GPUShader(GPUShader &&other) noexcept;

    //! Replaces the shader with one moved from another GPUShader.
    GPUShader &operator=(GPUShader &&other) noexcept;

    //! Returns the shader.
    SDL_GPUShader *get() const noexcept;

    //! Returns the device that created the shader.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the shader was created with.
    //!
    //! Its code, entrypoint and props fields are always nullptr or 0, because what they pointed to may no longer exist;
    //! code_size is kept. Every field is 0 for a shader that the GPUShader was given without its description, and for
    //! a default-constructed, reset or moved-from GPUShader.
    //!
    //! @return The description.
    SDL_GPUShaderCreateInfo const &getInfo() const noexcept { return info_; }

    //! Gives up ownership of the shader and returns it.
    SDL_GPUShader *release() noexcept;

    //! Releases the shader, leaving the GPUShader empty.
    void reset() noexcept;

    //! Takes ownership of a different shader.
    void reset(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Exchanges the shaders of two GPUShaders.
    void swap(GPUShader &other) noexcept;

    //! Exchanges the shaders of two GPUShaders.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPUShaders to exchange
    friend void swap(GPUShader &a, GPUShader &b) noexcept { a.swap(b); }

    //! Tests whether the GPUShader holds a shader.
    //!
    //! A GPUShader is empty if it was default-constructed, moved from, reset or released. It is also empty after
    //! SDL_Quit and, if it was created from a borrowed GPUDevice, after that device is destroyed.
    //!
    //! @return true if the GPUShader holds a shader.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                // A copy of the device that created the shader; empty if none
    SDL_GPUShader *shader_ = nullptr; // The owned shader
    SDL_GPUShaderCreateInfo info_;    // Its description, without its pointers and props
};

} // namespace Sdlx
