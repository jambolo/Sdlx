#include "Renderer.h"

#include "ErrorSaver.h"
#include "GPURenderStateRegistry.h"
#include "Lifetime.h"
#include "Memory.h"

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

//! @details On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param	window	The window to draw to. It can have only one renderer.
//! @param	name	The name of the rendering driver to use (see getDriverName), or nullptr to have one chosen
//!
//! @par Example
//! @code{.cpp}
//! class HelloApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         window_ = Window("Hello World", 320, 240);
//!         renderer_ = Renderer(window_);
//!         bitmapTex_ = loadTexture(renderer_, "img/hello.bmp");
//!         return bitmapTex_ ? Result::CONTINUE : Result::FAILURE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         renderer_.clear();
//!         renderer_.drawTexture(bitmapTex_, nullptr, nullptr);
//!         renderer_.present();
//!         return Result::CONTINUE;
//!     }
//!
//!   private:
//!     Window window_;
//!     Renderer renderer_;
//!     Texture bitmapTex_;
//! };
//!
//! int main(int argc, char *argv[])
//! {
//!     return Application::run<HelloApp>(argc, argv);
//! }
//! @endcode
Renderer::Renderer(Window const &window, char const *name)
{
    adopt(SDL_CreateRenderer(window.get(), name), Surface());
}

//! @details It refuses a null format (`Parameter 'fmt' is invalid`).
//!
//! @param	x,y		The location of the top-left corner of the text
//! @param	fmt		A printf-style format (not null), followed by its arguments
//! @return false on failure; call SDL_GetError for the reason.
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

//! @details The Renderer keeps a copy of the Surface. On failure, the Renderer is empty; call SDL_GetError for the
//! reason.
//!
//! @param	surface		The surface to draw to
//! @warning    A borrowed Surface, such as a window's surface, is not kept alive.
//!
//! @par Example
//! @code{.cpp}
//! Surface surface(640, 480, SDL_PIXELFORMAT_RGBA32);
//! Renderer renderer(surface);
//! if (!renderer)
//! {
//!     SDL_Log("Renderer creation failed: %s", SDL_GetError());
//!     return;
//! }
//!
//! SDL_Rect area;
//! renderer.getViewport(area);
//! renderer.setDrawColor(0xFF, 0xFF, 0xFF, 0xFF);
//! renderer.clear();
//! renderer.setDrawColor(0, 0, 0, 0xFF);
//! float const w = static_cast<float>(area.w) / 8;
//! float const h = static_cast<float>(area.h) / 8;
//! for (int row = 0; row < 8; ++row)
//! {
//!     for (int column = row % 2; column < 8; column += 2)
//!     {
//!         SDL_FRect rect{column * w, row * h, w, h};
//!         renderer.fillRect(&rect);
//!     }
//! }
//! renderer.present();
//! @endcode
Renderer::Renderer(Surface const &surface)
{
    adopt(SDL_CreateSoftwareRenderer(surface.get()), surface);
}

//! @details On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param	props	The properties of the renderer
//! @warning    A renderer given in the properties must be live (not destroyed, not created before an SDL_Quit). Never
//!             use a software renderer that draws to a window's surface.
//! @warning    A device given in the properties (SDL_PROP_RENDERER_CREATE_GPU_DEVICE_POINTER) is not kept alive; use
//!             the GPUDevice constructor.
Renderer::Renderer(Properties const &props)
{
    adopt(SDL_CreateRendererWithProperties(props.get()), Surface());
}

//! @details The renderer can use custom fragment shaders through GPURenderState. The Renderer keeps a copy of device,
//! so the device lives as long as the renderer (also when the window is destroyed first). With a GPUDevice that owns
//! nothing, the renderer creates a device of its own, which is destroyed with the renderer. On failure, the Renderer is
//! empty; call SDL_GetError for the reason.
//!
//! @param	device	The GPU device to draw with, or a GPUDevice that owns nothing to have the renderer create one (see
//!					getGPUDevice)
//! @param	window	The window to draw to, or a Window that owns nothing for an offscreen renderer, which draws only to
//!					render targets (see setTarget)
Renderer::Renderer(GPUDevice const &device, Window const &window)
{
    adopt(SDL_CreateGPURenderer(device.get(), window.get()), Surface());
    if (get() != nullptr && device.get() != nullptr)
    {
        device_ = device;
    }
}

//! @details If the renderer has a window, the Renderer holds the video subsystem; if it draws to a surface, the
//! Renderer keeps a reference to the surface. It keeps no GPUDevice alive.
//!
//! @param	renderer	The renderer to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer. The renderer must be live (not destroyed, not
//!            created before an SDL_Quit). Never adopt a software renderer that draws to a window's surface.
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

//! @details The Renderer never destroys the renderer and holds nothing, not even a GPUDevice.
//!
//! @param	renderer	The renderer to observe. It may be nullptr, which gives an empty Renderer.
//! @return The borrowed Renderer.
//! @warning   The renderer must be live (not destroyed, not created before an SDL_Quit).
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

//! @details The GPURenderStates created from the renderer are destroyed first. A borrowed Renderer destroys nothing.
//! @see SDL_DestroyRenderer
Renderer::~Renderer()
{
    destroy();
}

//! @details The source becomes empty.
//!
//! @param	other	The Renderer to move from
Renderer::Renderer(Renderer &&other) noexcept
    : renderer_(std::exchange(other.renderer_, nullptr)), state_(std::move(other.state_)),
      hold_(std::move(other.hold_)), surface_(std::move(other.surface_)), device_(std::move(other.device_)),
      owner_(std::exchange(other.owner_, false))
{
}

//! @details The renderer this Renderer owned, if any, is destroyed, and the source becomes empty.
//!
//! @param	other	The Renderer to move from
//! @return This Renderer.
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

//! @return The renderer, or nullptr if the Renderer is empty or the renderer has been destroyed.
//! @note   The returned pointer is borrowed. Do not call SDL_DestroyRenderer on it.
SDL_Renderer *Renderer::get() const noexcept
{
    return state_ != nullptr && state_->alive() ? renderer_ : nullptr;
}

//! @details The Renderer is left empty.
//!
//! @return The renderer, or nullptr if there is none.
//! @note   Ownership is transferred. The caller must call SDL_DestroyRenderer on the returned pointer.
//! @warning    Letting go of the video hold may quit video, which destroys the released renderer; keep a Subsystem or
//!             Session. A released software renderer draws into a surface the Renderer no longer keeps alive, and a
//!             released GPU renderer draws with a device the Renderer no longer keeps alive.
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

//! @param	renderer	The renderer to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer. The renderer must be live.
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

//! @param	other	The Renderer to exchange with
void Renderer::swap(Renderer &other) noexcept
{
    std::swap(renderer_, other.renderer_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
    surface_.swap(other.surface_);
    device_.swap(other.device_);
    std::swap(owner_, other.owner_);
}

//! @details On failure, both are empty; call SDL_GetError for the reason. It initializes video if needed; video stays
//! up while the Window or Renderer lives.
//!
//! @param	title			The title of the window, in UTF-8
//! @param	width,height	The size of the window, in screen coordinates
//! @param	flags			Zero or more SDL_WINDOW_* flags, combined with |
//! @param	window			Receives the window. Its old window, if any, is destroyed.
//! @param	renderer		Receives the renderer. Its old renderer, if any, is destroyed.
//! @return true on success; false on failure.
//!
//! @par Example
//! @code{.cpp}
//! class SampleApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         if (!Renderer::createWithWindow("Hello SDL", 320, 240, SDL_WINDOW_RESIZABLE, window_, renderer_))
//!         {
//!             SDL_Log("Couldn't create window and renderer: %s", SDL_GetError());
//!             return Result::FAILURE;
//!         }
//!
//!         texture_ = loadTexture(renderer_, "sample.bmp");
//!         if (!texture_)
//!         {
//!             SDL_Log("Couldn't create texture from image: %s", SDL_GetError());
//!             return Result::FAILURE;
//!         }
//!         return Result::CONTINUE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         renderer_.setDrawColor(0, 0, 0, 0);
//!         renderer_.clear();
//!         renderer_.drawTexture(texture_, nullptr, nullptr);
//!         renderer_.present();
//!         return Result::CONTINUE;
//!     }
//!
//!   private:
//!     Window window_;
//!     Renderer renderer_;
//!     Texture texture_;
//! };
//!
//! int main(int argc, char *argv[])
//! {
//!     return Application::run<SampleApp>(argc, argv);
//! }
//! @endcode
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

//! @return false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
// SDL_FlushRenderer doesn't check the renderer, so it crashes on nullptr.
bool Renderer::flush()
{
    if (get() == nullptr)
    {
        return SDL_InvalidParamError("renderer");
    }
    return SDL_FlushRenderer(get());
}

//! @details The result is a copy of the GPUDevice this Renderer was given (an owner), or a borrowed GPUDevice for a
//! device the renderer created itself (it reads as empty once the renderer is destroyed) or for a borrowed or adopted
//! renderer. Create the shaders of a GPURenderState on this device.
//!
//! @return The device, or an empty GPUDevice if this isn't a GPU renderer; call SDL_GetError for the reason.
//! @warning    A borrowed result does not keep the device alive.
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

//! @details It refuses a state of another renderer. With an empty GPURenderState it clears the state.
//!
//! @param	state	The state, created for this renderer, or a GPURenderState that owns nothing to clear it
//! @return false on failure; call SDL_GetError for the reason.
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

Renderer::TargetGuard::TargetGuard() noexcept = default;

//! @details The guard keeps the previous target alive. On failure the guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	target		The new render target, which must be created by this renderer with SDL_TEXTUREACCESS_TARGET;
//!                     an empty Texture means the output. Another renderer's texture leaves the guard empty with
//!                     "Texture was not created with this renderer", and a texture without SDL_TEXTUREACCESS_TARGET
//!                     with "Texture not created with SDL_TEXTUREACCESS_TARGET".
//! @see SDL_GetRenderTarget, SDL_SetRenderTarget
Renderer::TargetGuard::TargetGuard(Renderer &renderer, Texture const &target) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    if (target.get() != nullptr)
    {
        if (SDL_GetRendererFromTexture(target.get()) != raw)
        {
            SDL_SetError("Texture was not created with this renderer");
            return;
        }
        if (SDL_GetNumberProperty(SDL_GetTextureProperties(target.get()), SDL_PROP_TEXTURE_ACCESS_NUMBER, -1) !=
            SDL_TEXTUREACCESS_TARGET)
        {
            SDL_SetError("Texture not created with SDL_TEXTUREACCESS_TARGET");
            return;
        }
    }
    Texture previous = Texture::share(SDL_GetRenderTarget(raw));
    if (!SDL_SetRenderTarget(raw, target.get()))
    {
        return;
    }
    previous_ = std::move(previous);
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::TargetGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderTarget(renderer_.get(), previous_.get());
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderTarget
Renderer::TargetGuard::~TargetGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::TargetGuard::TargetGuard(TargetGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), previous_(std::move(other.previous_)), active_(other.active_)
{
    other.renderer_.reset();
    other.previous_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderTarget
Renderer::TargetGuard &Renderer::TargetGuard::operator=(TargetGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        previous_ = std::move(other.previous_);
        active_ = other.active_;
        other.renderer_.reset();
        other.previous_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::TargetGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderTarget
void Renderer::TargetGuard::reset() noexcept
{
    restore();
    renderer_.reset();
    previous_.reset();
}

Renderer::DrawColorGuard::DrawColorGuard() noexcept = default;

//! @details On failure the guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	r			The new red value, 0 to 255.
//! @param	g			The new green value, 0 to 255.
//! @param	b			The new blue value, 0 to 255.
//! @param	a			The new alpha value, 0 to 255.
//! @see SDL_GetRenderDrawColorFloat, SDL_SetRenderDrawColor
Renderer::DrawColorGuard::DrawColorGuard(Renderer &renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    SDL_FColor saved{};
    if (!SDL_GetRenderDrawColorFloat(raw, &saved.r, &saved.g, &saved.b, &saved.a))
    {
        return;
    }
    if (!SDL_SetRenderDrawColor(raw, r, g, b, a))
    {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

//! @details On failure the guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	color		The new draw color, as floats.
//! @see SDL_GetRenderDrawColorFloat, SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard::DrawColorGuard(Renderer &renderer, SDL_FColor const &color) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    SDL_FColor saved{};
    if (!SDL_GetRenderDrawColorFloat(raw, &saved.r, &saved.g, &saved.b, &saved.a))
    {
        return;
    }
    if (!SDL_SetRenderDrawColorFloat(raw, color.r, color.g, color.b, color.a))
    {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::DrawColorGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderDrawColorFloat(renderer_.get(), saved_.r, saved_.g, saved_.b, saved_.a);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard::~DrawColorGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::DrawColorGuard::DrawColorGuard(DrawColorGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_)
{
    other.renderer_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard &Renderer::DrawColorGuard::operator=(DrawColorGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::DrawColorGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderDrawColorFloat
void Renderer::DrawColorGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

Renderer::DrawBlendModeGuard::DrawBlendModeGuard() noexcept = default;

//! @details On failure the guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	blendMode	The new blend mode. SDL_BLENDMODE_INVALID leaves the guard empty, and SDL_GetError() says
//!                     "Parameter 'blendMode' is invalid".
//! @see SDL_GetRenderDrawBlendMode, SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard::DrawBlendModeGuard(Renderer &renderer, SDL_BlendMode blendMode) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    if (blendMode == SDL_BLENDMODE_INVALID)
    {
        SDL_InvalidParamError("blendMode");
        return;
    }
    SDL_BlendMode saved = SDL_BLENDMODE_NONE;
    if (!SDL_GetRenderDrawBlendMode(raw, &saved))
    {
        return;
    }
    if (!SDL_SetRenderDrawBlendMode(raw, blendMode))
    {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::DrawBlendModeGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderDrawBlendMode(renderer_.get(), saved_);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard::~DrawBlendModeGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::DrawBlendModeGuard::DrawBlendModeGuard(DrawBlendModeGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_)
{
    other.renderer_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard &Renderer::DrawBlendModeGuard::operator=(DrawBlendModeGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::DrawBlendModeGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderDrawBlendMode
void Renderer::DrawBlendModeGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

Renderer::ViewportGuard::ViewportGuard() noexcept = default;

//! @details The viewport of the current render target is saved, including whether one was set. On failure the guard is
//! empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	rect		The new viewport; nullptr means the whole target.
//! @see SDL_RenderViewportSet, SDL_GetRenderViewport, SDL_SetRenderViewport
Renderer::ViewportGuard::ViewportGuard(Renderer &renderer, SDL_Rect const *rect) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    bool const was = SDL_RenderViewportSet(raw);
    SDL_Rect saved{};
    if (!SDL_GetRenderViewport(raw, &saved))
    {
        return;
    }
    if (!SDL_SetRenderViewport(raw, rect))
    {
        return;
    }
    saved_ = saved;
    wasSet_ = was;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ViewportGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderViewport(renderer_.get(), wasSet_ ? &saved_ : nullptr);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderViewport
Renderer::ViewportGuard::~ViewportGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::ViewportGuard::ViewportGuard(ViewportGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), wasSet_(other.wasSet_), active_(other.active_)
{
    other.renderer_.reset();
    other.wasSet_ = false;
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderViewport
Renderer::ViewportGuard &Renderer::ViewportGuard::operator=(ViewportGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        wasSet_ = other.wasSet_;
        active_ = other.active_;
        other.renderer_.reset();
        other.wasSet_ = false;
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::ViewportGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderViewport
void Renderer::ViewportGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

Renderer::ClipRectGuard::ClipRectGuard() noexcept = default;

//! @details The clip rect of the current render target is saved, including whether clipping was enabled. On failure the
//! guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	rect		The new clip rect; nullptr means clipping off.
//! @see SDL_RenderClipEnabled, SDL_GetRenderClipRect, SDL_SetRenderClipRect
Renderer::ClipRectGuard::ClipRectGuard(Renderer &renderer, SDL_Rect const *rect) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    bool const was = SDL_RenderClipEnabled(raw);
    SDL_Rect saved{};
    if (!SDL_GetRenderClipRect(raw, &saved))
    {
        return;
    }
    if (!SDL_SetRenderClipRect(raw, rect))
    {
        return;
    }
    saved_ = saved;
    wasEnabled_ = was;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ClipRectGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderClipRect(renderer_.get(), wasEnabled_ ? &saved_ : nullptr);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderClipRect
Renderer::ClipRectGuard::~ClipRectGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::ClipRectGuard::ClipRectGuard(ClipRectGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), wasEnabled_(other.wasEnabled_), active_(other.active_)
{
    other.renderer_.reset();
    other.wasEnabled_ = false;
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderClipRect
Renderer::ClipRectGuard &Renderer::ClipRectGuard::operator=(ClipRectGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        wasEnabled_ = other.wasEnabled_;
        active_ = other.active_;
        other.renderer_.reset();
        other.wasEnabled_ = false;
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::ClipRectGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderClipRect
void Renderer::ClipRectGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

Renderer::ScaleGuard::ScaleGuard() noexcept = default;

//! @details The scale of the current render target is saved. On failure the guard is empty; call SDL_GetError for the
//! reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	scaleX		The new horizontal scale.
//! @param	scaleY		The new vertical scale.
//! @see SDL_GetRenderScale, SDL_SetRenderScale
Renderer::ScaleGuard::ScaleGuard(Renderer &renderer, float scaleX, float scaleY) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    float savedX = 1.0f;
    float savedY = 1.0f;
    if (!SDL_GetRenderScale(raw, &savedX, &savedY))
    {
        return;
    }
    if (!SDL_SetRenderScale(raw, scaleX, scaleY))
    {
        return;
    }
    savedX_ = savedX;
    savedY_ = savedY;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ScaleGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderScale(renderer_.get(), savedX_, savedY_);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderScale
Renderer::ScaleGuard::~ScaleGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::ScaleGuard::ScaleGuard(ScaleGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), savedX_(other.savedX_), savedY_(other.savedY_), active_(other.active_)
{
    other.renderer_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderScale
Renderer::ScaleGuard &Renderer::ScaleGuard::operator=(ScaleGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        savedX_ = other.savedX_;
        savedY_ = other.savedY_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::ScaleGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderScale
void Renderer::ScaleGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

Renderer::ColorScaleGuard::ColorScaleGuard() noexcept = default;

//! @details On failure the guard is empty; call SDL_GetError for the reason.
//! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and
//!                     SDL_GetError() says "Parameter 'renderer' is invalid".
//! @param	scale		The new color scale.
//! @see SDL_GetRenderColorScale, SDL_SetRenderColorScale
Renderer::ColorScaleGuard::ColorScaleGuard(Renderer &renderer, float scale) noexcept
{
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("renderer");
        return;
    }
    float saved = 1.0f;
    if (!SDL_GetRenderColorScale(raw, &saved))
    {
        return;
    }
    if (!SDL_SetRenderColorScale(raw, scale))
    {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ColorScaleGuard::restore() noexcept
{
    if (active_ && renderer_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetRenderColorScale(renderer_.get(), saved_);
    }
    active_ = false;
}

//! @details SDL_GetError() is kept.
//! @see SDL_SetRenderColorScale
Renderer::ColorScaleGuard::~ColorScaleGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Renderer::ColorScaleGuard::ColorScaleGuard(ColorScaleGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_)
{
    other.renderer_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
//! @see SDL_SetRenderColorScale
Renderer::ColorScaleGuard &Renderer::ColorScaleGuard::operator=(ColorScaleGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its renderer still exists; false for an empty guard and once the
//!         renderer is destroyed.
Renderer::ColorScaleGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details Nothing is restored once the renderer is gone. SDL_GetError() is kept.
//! @see SDL_SetRenderColorScale
void Renderer::ColorScaleGuard::reset() noexcept
{
    restore();
    renderer_.reset();
}

} // namespace Sdlx
