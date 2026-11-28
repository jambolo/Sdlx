#include "Renderer.h"

#include "GPURenderStateRegistry.h"
#include "Lifetime.h"

#include <cstdarg>
#include <utility>

namespace Sdlx
{

namespace
{

// A window renderer whose state died while its video hold (and so the session) is current: only the destruction of its
// window can do that, and SDL left the SDL_Renderer allocated.
bool isLeftover(bool owner, SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> const &state,
                std::shared_ptr<detail::SubsystemHoldState> const &hold) noexcept
{
    return owner && renderer != nullptr && state != nullptr && !state->alive() && detail::heldFlags(hold) != 0;
}

} // namespace

Renderer::Renderer(Window const &window, char const *name)
{
    adopt(SDL_CreateRenderer(window.get(), name), Surface());
}

bool Renderer::drawDebugTextFormat(float x, float y, char const *fmt, ...)
{
    // SDL_RenderDebugTextFormat dereferences a null format
    if (fmt == nullptr)
    {
        return SDL_InvalidParamError("fmt");
    }
    va_list args;
    va_start(args, fmt);
    char *text = nullptr;
    int const length = SDL_vasprintf(&text, fmt, args);
    va_end(args);
    SdlPtr<char> owner(text);
    if (length < 0)
    {
        return false;
    }
    return SDL_RenderDebugTextFormat(get(), x, y, "%s", owner.get());
}

Renderer::Renderer(Surface const &surface)
{
    adopt(SDL_CreateSoftwareRenderer(surface.get()), surface);
}

Renderer::Renderer(Properties const &props)
{
    adopt(SDL_CreateRendererWithProperties(props.get()), Surface());
}

Renderer::Renderer(GPUDevice const &device, Window const &window)
{
    adopt(SDL_CreateGPURenderer(device.get(), window.get()), Surface());
    if (get() != nullptr && device.get() != nullptr)
    {
        device_ = device;
    }
}

Renderer::Renderer(SDL_Renderer *renderer) noexcept
{
    adopt(renderer, Surface());
}

Renderer::Renderer(SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold,
                   Surface surface, bool owner) noexcept
    : renderer_(renderer), state_(std::move(state)), hold_(std::move(hold)), surface_(std::move(surface)), owner_(owner)
{
}

// Becomes the owner of a renderer, or destroys it (ownership was transferred) if its state block can't be found or
// the video hold can't be taken. A renderer with a window holds video; one without a window keeps its surface.
void Renderer::adopt(SDL_Renderer *renderer, Surface const &surface) noexcept
{
    if (renderer == nullptr)
    {
        return;
    }
    SDL_PropertiesID props = SDL_GetRendererProperties(renderer);
    std::shared_ptr<detail::ObjectState> state = props != 0 ? detail::getObjectState(props) : nullptr;
    if (state == nullptr)
    {
        SDL_DestroyRenderer(renderer);
        return;
    }
    if (SDL_GetRenderWindow(renderer) != nullptr)
    {
        detail::SubsystemHold hold(SDL_INIT_VIDEO);
        if (!hold)
        {
            SDL_DestroyRenderer(renderer);
            return;
        }
        *this = Renderer(renderer, std::move(state), std::move(hold), Surface(), true);
        return;
    }
    Surface kept = surface.get() != nullptr ? surface
                                            : Surface::share(static_cast<SDL_Surface *>(SDL_GetPointerProperty(
                                                  props, SDL_PROP_RENDERER_SURFACE_POINTER, nullptr)));
    *this = Renderer(renderer, std::move(state), detail::SubsystemHold(), std::move(kept), true);
}

Renderer Renderer::borrow(SDL_Renderer *renderer) noexcept
{
    if (renderer == nullptr)
    {
        return Renderer();
    }
    SDL_PropertiesID props = SDL_GetRendererProperties(renderer);
    if (props == 0)
    {
        return Renderer();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr)
    {
        return Renderer();
    }
    return Renderer(renderer, std::move(state), detail::SubsystemHold(), Surface(), false);
}

Renderer::~Renderer()
{
    destroy();
}

Renderer::Renderer(Renderer &&other) noexcept
    : renderer_(std::exchange(other.renderer_, nullptr)), state_(std::move(other.state_)),
      hold_(std::move(other.hold_)), surface_(std::move(other.surface_)), device_(std::move(other.device_)),
      owner_(std::exchange(other.owner_, false))
{
}

// Self-move leaves the renderer alone.
Renderer &Renderer::operator=(Renderer &&other) noexcept
{
    if (this != &other)
    {
        Renderer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Renderer *Renderer::get() const noexcept
{
    return state_ != nullptr && state_->alive() ? renderer_ : nullptr;
}

SDL_Renderer *Renderer::release() noexcept
{
    SDL_Renderer *result = get();
    if (result == nullptr && isLeftover(owner_, renderer_, state_, hold_))
    {
        // SDL half-destroyed the renderer with its window and left it allocated
        SDL_DestroyRenderer(renderer_);
    }
    renderer_ = nullptr;
    state_.reset();
    owner_ = false;
    surface_.reset();
    device_.reset();
    hold_.reset();
    return result;
}

void Renderer::reset(SDL_Renderer *renderer /* = nullptr */) noexcept
{
    if (owns() && renderer == renderer_)
    {
        return;
    }
    // The new renderer is adopted, with its hold, before the old one is destroyed
    Renderer adopted(renderer);
    swap(adopted);
}

void Renderer::swap(Renderer &other) noexcept
{
    std::swap(renderer_, other.renderer_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
    surface_.swap(other.surface_);
    device_.swap(other.device_);
    std::swap(owner_, other.owner_);
}

// Starts the video subsystem first: SDL_CreateWindowAndRenderer initializes it itself, with a count nothing balances.
// On failure, SDL destroys whatever it created.
bool Renderer::createWithWindow(char const *title, int width, int height, SDL_WindowFlags flags, Window &window,
                                Renderer &renderer)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        renderer.reset();
        window.reset();
        return false;
    }
    // The old objects are destroyed first, the renderer before the window it may draw to.
    renderer.reset();
    window.reset();
    SDL_Window *newWindow = nullptr;
    SDL_Renderer *newRenderer = nullptr;
    if (!SDL_CreateWindowAndRenderer(title, width, height, flags, &newWindow, &newRenderer))
    {
        // Letting go of the hold may call SDL_QuitSubSystem, which can change SDL's error
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return false;
    }
    // Each takes its own hold; the local one goes after
    window.reset(newWindow);
    renderer.reset(newRenderer);
    return true;
}

// SDL_FlushRenderer doesn't check the renderer, so it crashes on nullptr.
bool Renderer::flush()
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("renderer");
    }
    return SDL_FlushRenderer(get());
}

GPUDevice Renderer::getGPUDevice() const
{
    SDL_GPUDevice *device = SDL_GetGPURendererDevice(get());
    if (device == nullptr)
    {
        return GPUDevice();
    }
    if (device_.get() == device)
    {
        return device_;
    }
    return GPUDevice::borrow(device);
}

bool Renderer::setGPURenderState(GPURenderState const &state)
{
    SDL_Renderer *renderer = get();
    SDL_GPURenderState *raw = state.get();
    if (renderer != nullptr && raw != nullptr && state.rendererState_ != state_)
    {
        return SDL_SetError("The GPU render state belongs to another renderer");
    }
    if (!SDL_SetGPURenderState(renderer, raw))
    {
        return false;
    }
    if (std::shared_ptr<detail::GPURenderStateRegistry> registry = detail::findGPURenderStateRegistry(*state_))
    {
        registry->current = raw != nullptr ? state.token_ : 0;
    }
    return true;
}

// Only an owner of a live renderer destroys it, plus the leftover of a destroyed window; an empty, borrowed, dead or
// stale Renderer makes no other SDL call. An owner first runs its renderer's pre-destroy steps (which destroy its
// tracked GPURenderStates). The surface goes after the renderer (a software renderer flushes into it while destroyed),
// then the device (a GPU renderer uses it until destroyed), and the hold last.
void Renderer::destroy() noexcept
{
    if (owns())
    {
        state_->runPreDestroySteps();
        if (SDL_Renderer *renderer = get())
        {
            SDL_DestroyRenderer(renderer);
        }
    }
    else if (isLeftover(owner_, renderer_, state_, hold_))
    {
        // SDL half-destroyed the renderer with its window and left it allocated; the hold rules out video quit, so only
        // the window's destruction can have killed the state.
        SDL_DestroyRenderer(renderer_);
    }
    renderer_ = nullptr;
    state_.reset();
    owner_ = false;
    surface_.reset();
    device_.reset();
    hold_.reset();
}

} // namespace Sdlx
