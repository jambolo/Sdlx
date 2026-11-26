#pragma once

#include "GPUDevice.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPUShader.
//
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
    //! Creates a shader. On failure (for example, when the device doesn't accept the code's format), the GPUShader
    //! owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The device that creates the shader (see also GPUDevice::createShader)
    //! @param	info	The description of the shader: its code, format, stage, entry point, and the numbers of
    //!					resources it uses, which must match the code. The drivers copy or compile the code while
    //!					creating the shader, so it can be freed afterward.
    GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info);

    //! Takes ownership of a shader.
    //!
    //! @param	device	The device that created the shader
    //! @param	shader	The shader to own. It may be nullptr.
    //! @param	info	The description the shader was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUShader. The device must be the device that
    //!            created the shader; a non-null shader with an empty device is not kept and leaks.
    GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Creates a GPUShader that owns nothing.
    GPUShader() noexcept;

    //! Destructor.
    ~GPUShader();

    GPUShader(GPUShader const &) = delete;
    GPUShader &operator=(GPUShader const &) = delete;

    //! Move constructor.
    //!
    //! @param	other	The GPUShader to take the shader from
    GPUShader(GPUShader &&other) noexcept;

    //! Move-assignment operator.
    //!
    //! @param	other	The GPUShader to take the shader from
    GPUShader &operator=(GPUShader &&other) noexcept;

    //! Returns the owned shader, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUShader on it.
    SDL_GPUShader *get() const noexcept;

    //! Returns a copy of the GPUDevice that created the owned shader (a share), or an empty GPUDevice if there is
    //! none.
    GPUDevice getDevice() const noexcept;

    //! Returns the description the shader was created with, or a description of zeros if it isn't known. Its code,
    //! entrypoint and props fields are always nullptr or 0, since what they pointed to may no longer exist; code_size
    //! is kept.
    SDL_GPUShaderCreateInfo const &getInfo() const noexcept { return info_; }

    //! Releases ownership of the owned SDL_GPUShader and returns it, or nullptr if there is none.
    //!
    //! @warning    Ownership is transferred. The caller must call SDL_ReleaseGPUShader on the returned pointer, with
    //!             the device: call getDevice first and keep that GPUDevice until then, because release drops the
    //!             shader's share and may destroy the device.
    SDL_GPUShader *release() noexcept;

    //! Releases the owned shader, if any, leaving the GPUShader empty.
    void reset() noexcept;

    //! Gains ownership of a new SDL_GPUShader, releasing the old one if there is one.
    //!
    //! @param	device	The device that created the shader
    //! @param	shader	The shader to own. It may be nullptr.
    //! @param	info	The description the shader was created with, if known, for getInfo
    //! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUShader. The device must be the device that
    //!            created the shader; a non-null shader with an empty device is not kept and leaks.
    void reset(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info = {}) noexcept;

    //! Exchanges the SDL_GPUShaders of two GPUShaders.
    //!
    //! @param	other	The GPUShader to exchange with
    void swap(GPUShader &other) noexcept;

    //! Exchanges the SDL_GPUShaders of two GPUShaders. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPUShaders to exchange
    friend void swap(GPUShader &a, GPUShader &b) noexcept { a.swap(b); }

    //! Returns true if a shader is owned.
    explicit operator bool() const noexcept { return get() != nullptr; }

  private:
    GPUDevice device_;                //!< A copy of the device that created the shader; empty if none
    SDL_GPUShader *shader_ = nullptr; //!< The owned shader
    SDL_GPUShaderCreateInfo info_;    //!< Its description, with props 0
};

} // namespace Sdlx
