#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx {

class Renderer;

namespace detail {
class ObjectState;
struct GPURenderStateRegistry;
} // namespace detail

//! A custom fragment shader, with its resources, for a GPU renderer's drawing.
//!
//! A GPU render state replaces the fragment shader that a GPU renderer (a Renderer created with a GPUDevice) uses for
//! its drawing, and adds samplers, storage textures, storage buffers and uniform data for the shader. Create one from
//! a GPU renderer, with the constructor or Renderer::createGPURenderState, and a fragment shader created on the
//! renderer's device (see Renderer::getGPUDevice). Make it current with Renderer::setGPURenderState: it applies to the
//! drawing that follows, until another state is set or an empty GPURenderState clears it.
//!
//! @code{.cpp}
//! GPUShader shader = GPUShader::load(renderer.getGPUDevice(), "shaders", "grayscale.frag",
//!                                    SDL_GPU_SHADERSTAGE_FRAGMENT, 1); // must outlive the state
//! SDL_GPURenderStateCreateInfo info{};
//! info.fragment_shader = shader.get();
//! GPURenderState grayscale = renderer.createGPURenderState(info);
//! renderer.setGPURenderState(grayscale);
//! renderer.drawTexture(texture, nullptr, nullptr); // drawn with the grayscale shader
//! renderer.setGPURenderState(GPURenderState());    // back to the renderer's own shaders
//! @endcode
//!
//! A GPURenderState is move-only, and destroys its state when it is destroyed. A state that is current is cleared
//! from its renderer first, so the renderer never draws with a destroyed state.
//!
//! A GPURenderState belongs to its renderer. When the renderer is destroyed, the GPURenderState becomes empty: get
//! returns nullptr and its functions fail. A default-constructed or moved-from GPURenderState is empty too.
//!
//! On failure, a constructor leaves the GPURenderState empty; call SDL_GetError for the reason.
//!
//! get returns the SDL_GPURenderState, for SDL functions that GPURenderState doesn't provide.
//!
//! @warning    The fragment shader, and the samplers, textures and buffers the state binds, must outlive the
//!             GPURenderState. The state refers to them; it doesn't own them.
//! @warning    Make the state current only with Renderer::setGPURenderState, and do not call SDL_DestroyGPURenderState
//!             on the pointer that get returns. A state made current with SDL_SetGPURenderState is not cleared from
//!             the renderer when the GPURenderState destroys it.
//! @warning    Use a GPURenderState only on the thread that created its renderer.
//! @warning    The fragment shader is linked with the renderer's own vertex shaders when it is first used, not when
//!             the state is created. If it doesn't fit them, the drawing is skipped, and SDL_GetError says why (for
//!             example, after Renderer::flush). It must be in the format the renderer's shaders use (DXIL on
//!             Direct3D 12, which can't mix DXIL with DXBC), and its inputs must match their outputs, which SDL's
//!             shader tools name by location (TEXCOORD0 for the color, TEXCOORD1 for the texture coordinates).
//! @see SDL_GPURenderState, SDL_DestroyGPURenderState

class GPURenderState {
  public:
    GPURenderState() noexcept = default;

    //! Creates a GPU render state for a renderer.
    //!
    //! @see SDL_CreateGPURenderState
    GPURenderState(Renderer const &renderer, SDL_GPURenderStateCreateInfo const &info);

    //! Takes ownership of an existing GPU render state of a renderer.
    GPURenderState(Renderer const &renderer, SDL_GPURenderState *state) noexcept;

    //! Destroys the GPURenderState.
    //!
    //! @see SDL_DestroyGPURenderState
    ~GPURenderState();

    GPURenderState(GPURenderState const &) = delete;
    //! Not allowed: a GPURenderState can be moved but not copied.
    GPURenderState &operator=(GPURenderState const &) = delete;

    //! Moves a state from another GPURenderState.
    GPURenderState(GPURenderState &&other) noexcept;

    //! Replaces the state with one moved from another GPURenderState.
    GPURenderState &operator=(GPURenderState &&other) noexcept;

    //! Returns the state.
    SDL_GPURenderState *get() const noexcept;

    //! Tests whether the GPURenderState holds a state.
    //!
    //! A GPURenderState is empty if it was default-constructed, moved from, reset or released, or if its renderer has
    //! been destroyed.
    //!
    //! @return true if the GPURenderState holds a state.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Gives up ownership of the state and returns it.
    SDL_GPURenderState *release() noexcept;

    //! Destroys the state, leaving the GPURenderState empty.
    void reset() noexcept;

    //! Takes ownership of a different state.
    void reset(Renderer const &renderer, SDL_GPURenderState *state) noexcept;

    //! Exchanges the states of two GPURenderStates.
    void swap(GPURenderState &other) noexcept;

    //! Exchanges the states of two GPURenderStates.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param a,b The GPURenderStates to exchange
    friend void swap(GPURenderState &a, GPURenderState &b) noexcept { a.swap(b); }

    //! Sets the data of one of the fragment shader's uniform buffers.
    //!
    //! The data is copied, so the buffer can be reused afterward, and is given to the shader by the drawing that
    //! follows while the state is current. It fails if the GPURenderState is empty.
    //!
    //! @param slot The uniform buffer slot
    //! @param data The data
    //! @param length The length of the data, in bytes
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetGPURenderStateFragmentUniforms
    bool setFragmentUniforms(std::uint32_t slot, void const *data, std::uint32_t length) {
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
