#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx
{

class Renderer;

namespace detail
{
class ObjectState;
struct GPURenderStateRegistry;
} // namespace detail

//! A GPU render state, tracked by its renderer.
//!
//! A GPU render state replaces the fragment shader that a GPU renderer (a renderer that uses the "gpu" render driver;
//! see Renderer's GPUDevice constructor) uses for its drawing, and adds samplers, storage textures, storage buffers and
//! uniform data for the shader. It is made current with Renderer::setGPURenderState, and applies to the drawing that
//! follows.
//!
//! A GPURenderState owns at most one state, and destroys it when the GPURenderState is destroyed or given a different
//! state. A default-constructed or moved-from GPURenderState owns nothing.
//!
//! A GPURenderState is created from a Renderer, which tracks it. A state that is destroyed while it is current is
//! cleared from its renderer first, so the renderer never draws with a destroyed state. Before Sdlx destroys a
//! renderer, the renderer destroys its tracked states, and they then read as empty. Once the renderer is destroyed by
//! another path (with its window, at SDL_Quit, or a raw SDL_DestroyRenderer), the state reads as empty too, and is
//! dropped, not destroyed.
//!
//! A GPU render state has no reference count, so a GPURenderState can be moved but not copied.
//!
//! A GPURenderState never converts implicitly to SDL_GPURenderState *. Call get for the pointer, or release to give up
//! ownership of it.
//!
//! @warning    The fragment shader, and the samplers, textures and buffers the state binds, must outlive the
//!             GPURenderState. The state refers to them; it doesn't own them.
//! @warning    A state given up with release, or set or destroyed with raw SDL calls on get, is not tracked.
//! @warning    Use a GPURenderState only on the thread that created its renderer.
//! @warning    The fragment shader is linked with the renderer's own vertex shaders when it is first used, not when
//!             the state is created. If it doesn't fit them, the drawing is skipped, and SDL_GetError says why (for
//!             example, after Renderer::flush). It must be in the format the renderer's shaders use (DXIL on
//!             Direct3D 12, which can't mix DXIL with DXBC), and its inputs must match their outputs, which SDL's
//!             shader tools name by location (TEXCOORD0 for the color, TEXCOORD1 for the texture coordinates).
//! @see SDL_GPURenderState, SDL_DestroyGPURenderState

class GPURenderState
{
  public:
    //! Creates an empty GPURenderState, which owns nothing.
    GPURenderState() noexcept = default;

    //! Creates a GPU render state.
    //!
    //! @see SDL_CreateGPURenderState
    GPURenderState(Renderer const &renderer, SDL_GPURenderStateCreateInfo const &info);

    //! Takes ownership of a GPU render state created for a renderer, and has the renderer track it.
    GPURenderState(Renderer const &renderer, SDL_GPURenderState *state) noexcept;

    //! Destroys the owned state, clearing it from its renderer first if it is current.
    //!
    //! @see SDL_DestroyGPURenderState
    ~GPURenderState();

    //! Not allowed: a GPURenderState can be moved but not copied.
    GPURenderState(GPURenderState const &) = delete;
    //! Not allowed: a GPURenderState can be moved but not copied.
    GPURenderState &operator=(GPURenderState const &) = delete;

    //! Move constructor.
    GPURenderState(GPURenderState &&other) noexcept;

    //! Move-assignment operator.
    GPURenderState &operator=(GPURenderState &&other) noexcept;

    //! Returns the owned state, or nullptr if there is none, or if its renderer was destroyed.
    SDL_GPURenderState *get() const noexcept;

    //! Returns true if a state is owned.
    //!
    //! @return true if a state is owned
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Releases ownership of the owned state and returns it, or nullptr if there is none.
    SDL_GPURenderState *release() noexcept;

    //! Destroys the owned state, if there is one, clearing it from its renderer first if it is current.
    void reset() noexcept;

    //! Gains ownership of a new state, destroying the old one if there is one.
    void reset(Renderer const &renderer, SDL_GPURenderState *state) noexcept;

    //! Exchanges the states of two GPURenderStates.
    void swap(GPURenderState &other) noexcept;

    //! Exchanges the states of two GPURenderStates.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GPURenderStates to exchange
    friend void swap(GPURenderState &a, GPURenderState &b) noexcept { a.swap(b); }

    //! Sets the data of one of the fragment shader's uniform buffers.
    //!
    //! The data is copied, and used by the drawing that follows.
    //!
    //! @param	slot	The uniform buffer slot
    //! @param	data	The data
    //! @param	length	The length of the data in bytes
    //! @return false on failure (for example, when no state is owned); call SDL_GetError for the reason.
    //! @see SDL_SetGPURenderStateFragmentUniforms
    bool setFragmentUniforms(Uint32 slot, void const *data, Uint32 length)
    {
        return SDL_SetGPURenderStateFragmentUniforms(get(), slot, data, length);
    }

  private:
    friend class Renderer;

    // Has the renderer track a state, and owns it. See the constructors for the failure behavior.
    void track(Renderer const &renderer, SDL_GPURenderState *state) noexcept;

    // Destroys the owned state if it is still live, and clears the members.
    void destroy() noexcept;

    std::shared_ptr<detail::ObjectState> rendererState_;       // The renderer's state block, nullptr if empty
    std::shared_ptr<detail::GPURenderStateRegistry> registry_; // The renderer's registry, nullptr if empty
    SDL_GPURenderState *state_ = nullptr;                      // The owned state
    std::uint64_t token_ = 0;                                  // The token of the state in the registry
};

} // namespace Sdlx
