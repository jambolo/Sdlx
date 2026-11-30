#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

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
