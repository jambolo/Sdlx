#pragma once

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_GPURenderState.
//
//! A GPU render state replaces the fragment shader that a GPU renderer (an SDL_Renderer that uses the "gpu" render
//! driver; see Renderer's GPUDevice constructor) uses for its drawing, and adds samplers, storage textures, storage
//! buffers and uniform data for the shader. It is made current with Renderer::setGPURenderState, and applies to the
//! drawing that follows.
//!
//! A GPURenderState owns at most one SDL_GPURenderState, and destroys it with SDL_DestroyGPURenderState when the
//! GPURenderState is destroyed or given a different state. A default-constructed or moved-from GPURenderState owns
//! nothing.
//!
//! An SDL_GPURenderState has no reference count, so a GPURenderState can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GPURenderState *. Call get to pass the state to an SDL function, or
//! release to give up ownership of it.
//!
//! @warning    Clear the state from its renderer (Renderer::setGPURenderState with a GPURenderState that owns
//!             nothing) before destroying it. SDL doesn't clear it, and the renderer's next drawing would use the
//!             destroyed state.
//! @warning    The renderer, the fragment shader, and the samplers, textures and buffers the state binds must outlive
//!             the GPURenderState. The state refers to them; it doesn't own them.
//! @warning    Use a GPURenderState only on the thread that created its renderer.
//! @warning    The fragment shader is linked with the renderer's own vertex shaders when it is first used, not when
//!             the state is created. If it doesn't fit them, the drawing is skipped, and SDL_GetError says why (for
//!             example, after Renderer::flush). It must be in the format the renderer's shaders use (DXIL on
//!             Direct3D 12, which can't mix DXIL with DXBC), and its inputs must match their outputs, which SDL's
//!             shader tools name by location (TEXCOORD0 for the color, TEXCOORD1 for the texture coordinates).

class GPURenderState
{
  public:
    //! Creates a GPU render state. On failure (for example, when the renderer isn't a GPU renderer), the
    //! GPURenderState owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	renderer	The GPU renderer that will use the state (see also Renderer::createGPURenderState)
    //! @param	info		The description of the state: the fragment shader, created on the renderer's GPU device
    //!						(see Renderer::getGPUDevice), and the extra resources to bind. The arrays are copied.
    GPURenderState(SDL_Renderer *renderer, SDL_GPURenderStateCreateInfo const &info)
        : state_(SDL_CreateGPURenderState(renderer, &info))
    {
    }

    //! Takes ownership of a GPU render state.
    //!
    //! @param	state	The state to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPURenderState.
    explicit GPURenderState(SDL_GPURenderState *state = nullptr) noexcept : state_(state) {}

    // Destructor.
    ~GPURenderState() { SDL_DestroyGPURenderState(state_); }

    GPURenderState(GPURenderState const &) = delete;
    GPURenderState &operator=(GPURenderState const &) = delete;

    //! Move constructor.
    GPURenderState(GPURenderState &&other) noexcept : state_(other.release()) {}

    //! Move-assignment operator.
    GPURenderState &operator=(GPURenderState &&other) noexcept;

    //! Returns the owned state, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPURenderState on it.
    SDL_GPURenderState *get() const noexcept { return state_; }

    //! Releases ownership of the owned SDL_GPURenderState and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyGPURenderState on the returned pointer.
    SDL_GPURenderState *release() noexcept;

    //! Gains ownership of a new SDL_GPURenderState, destroying the old one if there is one.
    //!
    //! @param	state	The SDL_GPURenderState to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyGPURenderState.
    void reset(SDL_GPURenderState *state = nullptr) noexcept;

    //! Exchanges the SDL_GPURenderStates of two GPURenderStates.
    //!
    //! @param	other	The GPURenderState to exchange with
    void swap(GPURenderState &other) noexcept;

    //! Exchanges the SDL_GPURenderStates of two GPURenderStates. Found by argument-dependent lookup, so call it
    //! unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPURenderStates to exchange
    friend void swap(GPURenderState &a, GPURenderState &b) noexcept { a.swap(b); }

    //! Returns true if a state is owned.
    explicit operator bool() const noexcept { return state_ != nullptr; }

    //! Sets the data of one of the fragment shader's uniform buffers. The data is copied, and used by the drawing
    //! that follows.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data
    //! @param	length	The length of the data in bytes
    //! @return false on failure (for example, when no state is owned); call SDL_GetError for the reason.
    bool setFragmentUniforms(Uint32 slot, void const *data, Uint32 length)
    {
        return SDL_SetGPURenderStateFragmentUniforms(state_, slot, data, length);
    }

  private:
    SDL_GPURenderState *state_ = nullptr; // The owned state
};

} // namespace Sdlx
