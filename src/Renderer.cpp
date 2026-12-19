#include "Renderer.h"

#include "ErrorSaver.h"
#include "GPURenderStateRegistry.h"
#include "Lifetime.h"
#include "Memory.h"

#include <cstdarg>
#include <cstdint>
#include <utility>

namespace Sdlx {

namespace {

// A window renderer whose state died while its video hold (and so the session) is current: only the destruction of its
// window can do that, and SDL left the SDL_Renderer allocated.
bool isLeftover(bool owner, SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> const &state,
                std::shared_ptr<detail::SubsystemHoldState> const &hold) noexcept {
    return owner && renderer != nullptr && state != nullptr && !state->alive() && detail::heldFlags(hold) != 0;
}

} // namespace

//! @details By default the renderer draws at the window's size in pixels; setLogicalPresentation changes that. The
//! Renderer keeps the video subsystem initialized while it exists.
//!
//! On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param window The window to draw to. It can have only one renderer.
//! @param name The name of the rendering driver to use (see getDriverName), a comma-separated list of names to try in
//!             order, or nullptr to have one chosen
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
Renderer::Renderer(Window const &window, char const *name) { adopt(SDL_CreateRenderer(window.get(), name), Surface()); }

//! @details The text is formatted as printf formats it, then drawn as drawDebugText draws it. A null format makes it
//! fail.
//!
//! @param x,y The location of the top-left corner of the text
//! @param fmt A printf-style format (not null), followed by its arguments
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Renderer::drawDebugTextFormat(float x, float y, SDL_PRINTF_FORMAT_STRING char const *fmt, ...) {
    // SDL_RenderDebugTextFormat dereferences a null format
    if (fmt == nullptr) {
        return SDL_InvalidParamError("fmt");
    }
    va_list args;
    va_start(args, fmt);
    char *text = nullptr;
    int const length = SDL_vasprintf(&text, fmt, args);
    va_end(args);
    SdlPtr<char> owner(text);
    if (length < 0) {
        return false;
    }
    return SDL_RenderDebugTextFormat(get(), x, y, "%s", owner.get());
}

//! @details The renderer draws into the surface's pixels with the CPU. The Renderer keeps the surface alive while it
//! exists. It doesn't need the video subsystem.
//!
//! On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param surface The surface to draw to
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
Renderer::Renderer(Surface const &surface) { adopt(SDL_CreateSoftwareRenderer(surface.get()), surface); }

//! @details The properties choose what the renderer draws to (a window or a surface), the rendering driver, vertical
//! sync and other options. As with the other constructors, a renderer for a window keeps the video subsystem
//! initialized while the Renderer exists, and a software renderer keeps its surface alive.
//!
//! On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param props The properties of the renderer
//! @warning    Never give a window's surface (SDL_GetWindowSurface) as the surface to draw to; give the window instead.
//! @warning    A device given in the properties (SDL_PROP_RENDERER_CREATE_GPU_DEVICE_POINTER) is not kept alive; use
//!             the GPUDevice constructor.
Renderer::Renderer(Properties const &props) { adopt(SDL_CreateRendererWithProperties(props.get()), Surface()); }

//! @details A GPU renderer uses the "gpu" rendering driver. Besides everything a Renderer draws, it can draw with
//! custom fragment shaders through GPURenderState (see createGPURenderState and setGPURenderState).
//!
//! The Renderer keeps a copy of device, so the device stays alive as long as the renderer, even if the window is
//! destroyed first. With an empty GPUDevice, the renderer creates a device of its own, which is destroyed with the
//! renderer; getGPUDevice returns it.
//!
//! Without a window, the renderer is offscreen: it draws only to render targets (see setTarget), and present
//! completes each frame. Such a renderer doesn't need the video subsystem.
//!
//! On failure, the Renderer is empty; call SDL_GetError for the reason.
//!
//! @param device The GPU device to draw with, or an empty GPUDevice to have the renderer create one (see
//!               getGPUDevice)
//! @param window The window to draw to, or an empty Window for an offscreen renderer
Renderer::Renderer(GPUDevice const &device, Window const &window) {
    adopt(SDL_CreateGPURenderer(device.get(), window.get()), Surface());
    if (get() != nullptr && device.get() != nullptr) {
        device_ = device;
    }
}

//! @details The Renderer destroys the renderer when it is destroyed. If the renderer has a window, the Renderer keeps
//! the video subsystem initialized while it exists; if it draws to a surface, the Renderer keeps the surface alive. It
//! doesn't keep a GPU renderer's device alive.
//!
//! If the Renderer can't become the renderer's owner, it destroys the renderer and is empty.
//!
//! @param renderer The renderer to own, or nullptr for an empty Renderer
//! @warning   Ownership is transferred: do not call SDL_DestroyRenderer on the renderer afterward. The renderer must
//!            exist and must have been created after the last SDL_Quit. Never adopt a software renderer that draws to
//!            a window's surface.
Renderer::Renderer(SDL_Renderer *renderer) noexcept { adopt(renderer, Surface()); }

Renderer::Renderer(SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold,
                   Surface surface, bool owner) noexcept
    : renderer_(renderer), state_(std::move(state)), hold_(std::move(hold)), surface_(std::move(surface)),
      owner_(owner) {}

// Becomes the owner of a renderer, or destroys it (ownership was transferred) if its state block can't be found or
// the video hold can't be taken. A renderer with a window holds video; one without a window keeps its surface.
void Renderer::adopt(SDL_Renderer *renderer, Surface const &surface) noexcept {
    if (renderer == nullptr) {
        return;
    }
    SDL_PropertiesID props = SDL_GetRendererProperties(renderer);
    std::shared_ptr<detail::ObjectState> state = props != 0 ? detail::getObjectState(props) : nullptr;
    if (state == nullptr) {
        SDL_DestroyRenderer(renderer);
        return;
    }
    if (SDL_GetRenderWindow(renderer) != nullptr) {
        detail::SubsystemHold hold(SDL_INIT_VIDEO);
        if (!hold) {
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

//! @details A borrowed Renderer gives access to a renderer that something else owns, such as one made by raw SDL calls.
//! It never destroys the renderer and keeps nothing alive: not the video subsystem, a surface or a GPU device. It
//! becomes empty when the renderer is destroyed.
//!
//! @param renderer The renderer to refer to, or nullptr for an empty Renderer
//! @return The borrowed Renderer.
//! @warning   The renderer must exist and must have been created after the last SDL_Quit.
Renderer Renderer::borrow(SDL_Renderer *renderer) noexcept {
    if (renderer == nullptr) {
        return Renderer();
    }
    SDL_PropertiesID props = SDL_GetRendererProperties(renderer);
    if (props == 0) {
        return Renderer();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr) {
        return Renderer();
    }
    return Renderer(renderer, std::move(state), detail::SubsystemHold(), Surface(), false);
}

//! @details If the Renderer owns its renderer, the GPURenderStates made from it are destroyed first, then the renderer
//! with all of its textures. An empty or borrowed Renderer destroys nothing.
//! @see SDL_DestroyRenderer
Renderer::~Renderer() { destroy(); }

//! @details The new Renderer takes over the renderer, and owns it if other did. other becomes empty.
//!
//! @param other The Renderer to move from
Renderer::Renderer(Renderer &&other) noexcept
    : renderer_(std::exchange(other.renderer_, nullptr)), state_(std::move(other.state_)),
      hold_(std::move(other.hold_)), surface_(std::move(other.surface_)), device_(std::move(other.device_)),
      owner_(std::exchange(other.owner_, false)) {}

//! @details This Renderer takes over other's renderer, and other becomes empty. The renderer this Renderer owned
//! before, if any, is destroyed, with its GPURenderStates. Assigning a Renderer to itself does nothing.
//!
//! @param other The Renderer to move from
//! @return This Renderer.
// Self-move leaves the renderer alone.
Renderer &Renderer::operator=(Renderer &&other) noexcept {
    if (this != &other) {
        Renderer moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The pointer is for SDL functions that Renderer doesn't provide. It stays valid until the renderer is
//! destroyed.
//! @return The renderer, or nullptr if the Renderer is empty or the renderer has been destroyed.
//! @note   The Renderer keeps ownership. Do not call SDL_DestroyRenderer on the returned pointer.
SDL_Renderer *Renderer::get() const noexcept { return state_ != nullptr && state_->alive() ? renderer_ : nullptr; }

//! @details The Renderer is left empty, and the renderer is not destroyed. Neither are the GPURenderStates made from
//! it.
//! @return The renderer, or nullptr if the Renderer is empty or its renderer has been destroyed.
//! @note   If the Renderer owned the renderer, the caller now owns it and must destroy it with SDL_DestroyRenderer. A
//!         borrowed Renderer gives up only its access; the renderer still belongs to its owner.
//! @warning    The Renderer no longer keeps the video subsystem initialized. If nothing else does, the video subsystem
//!             quits and destroys the released renderer; keep a Session or a Subsystem. A released software renderer
//!             draws into a surface the Renderer no longer keeps alive, and a released GPU renderer draws with a
//!             device the Renderer no longer keeps alive.
SDL_Renderer *Renderer::release() noexcept {
    SDL_Renderer *result = get();
    if (result == nullptr && isLeftover(owner_, renderer_, state_, hold_)) {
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

//! @details The Renderer takes ownership of the new renderer as the constructor that takes an SDL_Renderer pointer
//! does. The renderer it owned before, if any, is destroyed, with its GPURenderStates. Resetting a Renderer to the
//! renderer it already owns does nothing.
//!
//! @param renderer The renderer to own, or nullptr to leave the Renderer empty
//! @warning   Ownership is transferred: do not call SDL_DestroyRenderer on the renderer afterward. The renderer must
//!            exist and must have been created after the last SDL_Quit.
void Renderer::reset(SDL_Renderer *renderer /* = nullptr */) noexcept {
    if (owns() && renderer == renderer_) {
        return;
    }
    // The new renderer is adopted, with its hold, before the old one is destroyed
    Renderer adopted(renderer);
    swap(adopted);
}

//! @details The two Renderers exchange their renderers, and whether they own them. Nothing is destroyed.
//! @param other The Renderer to exchange with
void Renderer::swap(Renderer &other) noexcept {
    std::swap(renderer_, other.renderer_);
    state_.swap(other.state_);
    hold_.swap(other.hold_);
    surface_.swap(other.surface_);
    device_.swap(other.device_);
    std::swap(owner_, other.owner_);
}

//! @details The renderer uses the rendering driver that would be chosen by default. The video subsystem is initialized
//! if needed, and stays initialized while the Window or the Renderer exists.
//!
//! The window and renderer that window and renderer held before, if any, are destroyed first, even if the creation
//! then fails. On failure, both are empty; call SDL_GetError for the reason.
//!
//! @param title The title of the window, in UTF-8
//! @param width,height The size of the window, in screen coordinates
//! @param flags The window flags, combined with |, or {} for none
//! @param window Receives the window
//! @param renderer Receives the renderer
//! @return true on success, false on failure; call SDL_GetError for the reason.
//!
//! @par Example
//! @code{.cpp}
//! class SampleApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         if (!Renderer::createWithWindow("Hello SDL", 320, 240, Window::Flags::RESIZABLE, window_, renderer_))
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
bool Renderer::createWithWindow(char const *title, int width, int height, Window::Flags flags, Window &window,
                                Renderer &renderer) {
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold) {
        renderer.reset();
        window.reset();
        return false;
    }
    // The old objects are destroyed first, the renderer before the window it may draw to.
    renderer.reset();
    window.reset();
    SDL_Window *newWindow = nullptr;
    SDL_Renderer *newRenderer = nullptr;
    if (!SDL_CreateWindowAndRenderer(title, width, height, static_cast<SDL_WindowFlags>(flags), &newWindow,
                                     &newRenderer)) {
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

//! @details Drawing is normally queued and carried out when the renderer needs it, at the latest by present. Call
//! flush only before using the graphics API (such as OpenGL, Direct3D or Metal) directly alongside the Renderer; the
//! renderer then sets up its own state again afterward.
//! @return true on success, false on failure (for example, when the Renderer is empty); call SDL_GetError for the
//!         reason.
// SDL_FlushRenderer doesn't check the renderer, so it crashes on nullptr.
bool Renderer::flush() {
    if (get() == nullptr) {
        return SDL_InvalidParamError("renderer");
    }
    return SDL_FlushRenderer(get());
}

//! @details Create the shaders of a GPURenderState on this device.
//!
//! If this Renderer was created with a GPUDevice, the result is a copy of it, which shares the device. Otherwise (the
//! renderer created its own device, or this Renderer is borrowed or adopted), the result is a borrowed GPUDevice: it
//! does not keep the device alive, and it becomes empty when the device is destroyed. A device the renderer created
//! is destroyed with the renderer.
//!
//! @return The device, or an empty GPUDevice if this isn't a GPU renderer; call SDL_GetError for the reason.
//! @warning    A borrowed result does not keep the device alive.
GPUDevice Renderer::getGPUDevice() const {
    SDL_GPUDevice *device = SDL_GetGPURendererDevice(get());
    if (device == nullptr) {
        return GPUDevice();
    }
    if (device_.get() == device) {
        return device_;
    }
    return GPUDevice::borrow(device);
}

//! @details The state's fragment shader, and the resources it binds, are used by the drawing that follows, until
//! another state is set or the state is cleared with an empty GPURenderState. A state made for another renderer makes
//! it fail. If the current state is destroyed, it is cleared from the renderer first, so the renderer never draws with
//! a destroyed state.
//!
//! @param state The state, created for this renderer, or an empty GPURenderState to clear it
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Renderer::setGPURenderState(GPURenderState const &state) {
    SDL_Renderer *renderer = get();
    SDL_GPURenderState *raw = state.get();
    if (renderer != nullptr && raw != nullptr && state.rendererState_ != state_) {
        return SDL_SetError("The GPU render state belongs to another renderer");
    }
    if (!SDL_SetGPURenderState(renderer, raw)) {
        return false;
    }
    if (std::shared_ptr<detail::GPURenderStateRegistry> registry = detail::findGPURenderStateRegistry(*state_)) {
        registry->current = raw != nullptr ? state.token_ : 0;
    }
    return true;
}

// Only an owner of a live renderer destroys it, plus the leftover of a destroyed window; an empty, borrowed, dead or
// stale Renderer makes no other SDL call. An owner first runs its renderer's pre-destroy steps (which destroy its
// tracked GPURenderStates). The surface goes after the renderer (a software renderer flushes into it while destroyed),
// then the device (a GPU renderer uses it until destroyed), and the hold last.
void Renderer::destroy() noexcept {
    if (owns()) {
        state_->runPreDestroySteps();
        if (SDL_Renderer *renderer = get()) {
            SDL_DestroyRenderer(renderer);
        }
    } else if (isLeftover(owner_, renderer_, state_, hold_)) {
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

//! @details The guard shares the previous target texture, which keeps it alive until the guard ends.
//!
//! The constructor fails if the Renderer is empty, if target was created by another renderer or without
//! Texture::Access::TARGET, or if the target can't be set. On failure, the guard is empty; call SDL_GetError for the
//! reason.
//! @param renderer The Renderer whose render target to change
//! @param target The new render target: a texture created by this renderer with Texture::Access::TARGET, or an
//!               empty Texture for the output
//! @see SDL_GetRenderTarget, SDL_SetRenderTarget
Renderer::TargetGuard::TargetGuard(Renderer &renderer, Texture const &target) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    if (target.get() != nullptr) {
        if (SDL_GetRendererFromTexture(target.get()) != raw) {
            SDL_SetError("Texture was not created with this renderer");
            return;
        }
        if (SDL_GetNumberProperty(SDL_GetTextureProperties(target.get()), SDL_PROP_TEXTURE_ACCESS_NUMBER, -1) !=
            SDL_TEXTUREACCESS_TARGET) {
            SDL_SetError("Texture not created with SDL_TEXTUREACCESS_TARGET");
            return;
        }
    }
    Texture previous = Texture::share(SDL_GetRenderTarget(raw));
    if (!SDL_SetRenderTarget(raw, target.get())) {
        return;
    }
    previous_ = std::move(previous);
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::TargetGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderTarget(renderer_.get(), previous_.get());
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous render target back. A guard that is empty, or whose renderer
//! has been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderTarget
Renderer::TargetGuard::~TargetGuard() { restore(); }

//! @details This guard takes over the other's saved render target, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::TargetGuard::TargetGuard(TargetGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), previous_(std::move(other.previous_)), active_(other.active_) {
    other.renderer_.reset();
    other.previous_.reset();
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved render target, then takes over the other's. SDL_GetError
//! is left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderTarget
Renderer::TargetGuard &Renderer::TargetGuard::operator=(TargetGuard &&other) noexcept {
    if (this != &other) {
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

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::TargetGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous render target back, as the destructor would, and leaves the guard empty. Nothing is
//! put back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderTarget
void Renderer::TargetGuard::reset() noexcept {
    restore();
    renderer_.reset();
    previous_.reset();
}

Renderer::DrawColorGuard::DrawColorGuard() noexcept = default;

//! @details The constructor fails if the Renderer is empty or the color can't be read or set. On failure, the guard is
//! empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose draw color to change
//! @param r,g,b,a The new color components, from 0 to 255
//! @see SDL_GetRenderDrawColorFloat, SDL_SetRenderDrawColor
Renderer::DrawColorGuard::DrawColorGuard(Renderer &renderer, std::uint8_t r, std::uint8_t g, std::uint8_t b,
                                         std::uint8_t a) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    SDL_FColor saved{};
    if (!SDL_GetRenderDrawColorFloat(raw, &saved.r, &saved.g, &saved.b, &saved.a)) {
        return;
    }
    if (!SDL_SetRenderDrawColor(raw, r, g, b, a)) {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

//! @details The constructor fails if the Renderer is empty or the color can't be read or set. On failure, the guard is
//! empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose draw color to change
//! @param color The new draw color, with components from 0 to 1
//! @see SDL_GetRenderDrawColorFloat, SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard::DrawColorGuard(Renderer &renderer, SDL_FColor const &color) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    SDL_FColor saved{};
    if (!SDL_GetRenderDrawColorFloat(raw, &saved.r, &saved.g, &saved.b, &saved.a)) {
        return;
    }
    if (!SDL_SetRenderDrawColorFloat(raw, color.r, color.g, color.b, color.a)) {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::DrawColorGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderDrawColorFloat(renderer_.get(), saved_.r, saved_.g, saved_.b, saved_.a);
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous draw color back. A guard that is empty, or whose renderer has
//! been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard::~DrawColorGuard() { restore(); }

//! @details This guard takes over the other's saved draw color, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::DrawColorGuard::DrawColorGuard(DrawColorGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_) {
    other.renderer_.reset();
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved draw color, then takes over the other's. SDL_GetError is
//! left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderDrawColorFloat
Renderer::DrawColorGuard &Renderer::DrawColorGuard::operator=(DrawColorGuard &&other) noexcept {
    if (this != &other) {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::DrawColorGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous draw color back, as the destructor would, and leaves the guard empty. Nothing is put
//! back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderDrawColorFloat
void Renderer::DrawColorGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

Renderer::DrawBlendModeGuard::DrawBlendModeGuard() noexcept = default;

//! @details The constructor fails if the Renderer is empty, if blendMode is BlendMode::INVALID, or if the blend mode
//! can't be read or set. On failure, the guard is empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose draw blend mode to change
//! @param blendMode The new draw blend mode
//! @see SDL_GetRenderDrawBlendMode, SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard::DrawBlendModeGuard(Renderer &renderer, BlendMode blendMode) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    if (blendMode == BlendMode::INVALID) {
        SDL_InvalidParamError("blendMode");
        return;
    }
    SDL_BlendMode saved = SDL_BLENDMODE_NONE;
    if (!SDL_GetRenderDrawBlendMode(raw, &saved)) {
        return;
    }
    if (!SDL_SetRenderDrawBlendMode(raw, static_cast<SDL_BlendMode>(blendMode))) {
        return;
    }
    saved_ = static_cast<BlendMode>(saved);
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::DrawBlendModeGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderDrawBlendMode(renderer_.get(), static_cast<SDL_BlendMode>(saved_));
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous draw blend mode back. A guard that is empty, or whose renderer
//! has been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard::~DrawBlendModeGuard() { restore(); }

//! @details This guard takes over the other's saved draw blend mode, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::DrawBlendModeGuard::DrawBlendModeGuard(DrawBlendModeGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_) {
    other.renderer_.reset();
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved draw blend mode, then takes over the other's.
//! SDL_GetError is left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderDrawBlendMode
Renderer::DrawBlendModeGuard &Renderer::DrawBlendModeGuard::operator=(DrawBlendModeGuard &&other) noexcept {
    if (this != &other) {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::DrawBlendModeGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous draw blend mode back, as the destructor would, and leaves the guard empty. Nothing is
//! put back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderDrawBlendMode
void Renderer::DrawBlendModeGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

Renderer::ViewportGuard::ViewportGuard() noexcept = default;

//! @details The guard saves the viewport of the current render target, and whether one was set. If none was set, the
//! guard puts back the whole target, not a fixed rectangle, when it ends.
//!
//! The constructor fails if the Renderer is empty or the viewport can't be read or set. On failure, the guard is
//! empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose viewport to change
//! @param rect The new viewport, or nullptr for the whole target
//! @see SDL_RenderViewportSet, SDL_GetRenderViewport, SDL_SetRenderViewport
Renderer::ViewportGuard::ViewportGuard(Renderer &renderer, SDL_Rect const *rect) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    bool const was = SDL_RenderViewportSet(raw);
    SDL_Rect saved{};
    if (!SDL_GetRenderViewport(raw, &saved)) {
        return;
    }
    if (!SDL_SetRenderViewport(raw, rect)) {
        return;
    }
    saved_ = saved;
    wasSet_ = was;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ViewportGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderViewport(renderer_.get(), wasSet_ ? &saved_ : nullptr);
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous viewport back. A guard that is empty, or whose renderer has
//! been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderViewport
Renderer::ViewportGuard::~ViewportGuard() { restore(); }

//! @details This guard takes over the other's saved viewport, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::ViewportGuard::ViewportGuard(ViewportGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), wasSet_(other.wasSet_), active_(other.active_) {
    other.renderer_.reset();
    other.wasSet_ = false;
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved viewport, then takes over the other's. SDL_GetError is
//! left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderViewport
Renderer::ViewportGuard &Renderer::ViewportGuard::operator=(ViewportGuard &&other) noexcept {
    if (this != &other) {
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

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::ViewportGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous viewport back, as the destructor would, and leaves the guard empty. Nothing is put
//! back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderViewport
void Renderer::ViewportGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

Renderer::ClipRectGuard::ClipRectGuard() noexcept = default;

//! @details The guard saves the clip rectangle of the current render target, and whether clipping was enabled. If it
//! wasn't, the guard disables clipping again when it ends.
//!
//! The constructor fails if the Renderer is empty or the clip rectangle can't be read or set. On failure, the guard is
//! empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose clip rectangle to change
//! @param rect The new clip rectangle, relative to the viewport, or nullptr to disable clipping
//! @see SDL_RenderClipEnabled, SDL_GetRenderClipRect, SDL_SetRenderClipRect
Renderer::ClipRectGuard::ClipRectGuard(Renderer &renderer, SDL_Rect const *rect) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    bool const was = SDL_RenderClipEnabled(raw);
    SDL_Rect saved{};
    if (!SDL_GetRenderClipRect(raw, &saved)) {
        return;
    }
    if (!SDL_SetRenderClipRect(raw, rect)) {
        return;
    }
    saved_ = saved;
    wasEnabled_ = was;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ClipRectGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderClipRect(renderer_.get(), wasEnabled_ ? &saved_ : nullptr);
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous clip rectangle back. A guard that is empty, or whose renderer
//! has been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderClipRect
Renderer::ClipRectGuard::~ClipRectGuard() { restore(); }

//! @details This guard takes over the other's saved clip rectangle, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::ClipRectGuard::ClipRectGuard(ClipRectGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), wasEnabled_(other.wasEnabled_),
      active_(other.active_) {
    other.renderer_.reset();
    other.wasEnabled_ = false;
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved clip rectangle, then takes over the other's. SDL_GetError
//! is left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderClipRect
Renderer::ClipRectGuard &Renderer::ClipRectGuard::operator=(ClipRectGuard &&other) noexcept {
    if (this != &other) {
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

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::ClipRectGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous clip rectangle back, as the destructor would, and leaves the guard empty. Nothing is
//! put back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderClipRect
void Renderer::ClipRectGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

Renderer::ScaleGuard::ScaleGuard() noexcept = default;

//! @details The guard saves the scale of the current render target.
//!
//! The constructor fails if the Renderer is empty or the scale can't be read or set. On failure, the guard is empty;
//! call SDL_GetError for the reason.
//! @param renderer The Renderer whose scale to change
//! @param scaleX,scaleY The new horizontal and vertical scales
//! @see SDL_GetRenderScale, SDL_SetRenderScale
Renderer::ScaleGuard::ScaleGuard(Renderer &renderer, float scaleX, float scaleY) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    float savedX = 1.0f;
    float savedY = 1.0f;
    if (!SDL_GetRenderScale(raw, &savedX, &savedY)) {
        return;
    }
    if (!SDL_SetRenderScale(raw, scaleX, scaleY)) {
        return;
    }
    savedX_ = savedX;
    savedY_ = savedY;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ScaleGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderScale(renderer_.get(), savedX_, savedY_);
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous scale back. A guard that is empty, or whose renderer has been
//! destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderScale
Renderer::ScaleGuard::~ScaleGuard() { restore(); }

//! @details This guard takes over the other's saved scale, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::ScaleGuard::ScaleGuard(ScaleGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), savedX_(other.savedX_), savedY_(other.savedY_), active_(other.active_) {
    other.renderer_.reset();
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved scale, then takes over the other's. SDL_GetError is left
//! unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderScale
Renderer::ScaleGuard &Renderer::ScaleGuard::operator=(ScaleGuard &&other) noexcept {
    if (this != &other) {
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

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::ScaleGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous scale back, as the destructor would, and leaves the guard empty. Nothing is put back
//! if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderScale
void Renderer::ScaleGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

Renderer::ColorScaleGuard::ColorScaleGuard() noexcept = default;

//! @details The constructor fails if the Renderer is empty or the color scale can't be read or set. On failure, the
//! guard is empty; call SDL_GetError for the reason.
//! @param renderer The Renderer whose color scale to change
//! @param scale The new color scale
//! @see SDL_GetRenderColorScale, SDL_SetRenderColorScale
Renderer::ColorScaleGuard::ColorScaleGuard(Renderer &renderer, float scale) noexcept {
    SDL_Renderer *raw = renderer.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("renderer");
        return;
    }
    float saved = 1.0f;
    if (!SDL_GetRenderColorScale(raw, &saved)) {
        return;
    }
    if (!SDL_SetRenderColorScale(raw, scale)) {
        return;
    }
    saved_ = saved;
    renderer_ = Renderer::borrow(raw);
    active_ = true;
}

void Renderer::ColorScaleGuard::restore() noexcept {
    if (active_ && renderer_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetRenderColorScale(renderer_.get(), saved_);
    }
    active_ = false;
}

//! @details If the guard is active, it puts the previous color scale back. A guard that is empty, or whose renderer has
//! been destroyed, does nothing. SDL_GetError is left unchanged.
//! @see SDL_SetRenderColorScale
Renderer::ColorScaleGuard::~ColorScaleGuard() { restore(); }

//! @details This guard takes over the other's saved color scale, and puts it back when it ends.
//! @param other The guard to move from; it becomes empty and restores nothing
Renderer::ColorScaleGuard::ColorScaleGuard(ColorScaleGuard &&other) noexcept
    : renderer_(std::move(other.renderer_)), saved_(other.saved_), active_(other.active_) {
    other.renderer_.reset();
    other.active_ = false;
}

//! @details This guard first ends, putting back its own saved color scale, then takes over the other's. SDL_GetError is
//! left unchanged.
//! @param other The guard to move from; it becomes empty and restores nothing
//! @return This guard.
//! @see SDL_SetRenderColorScale
Renderer::ColorScaleGuard &Renderer::ColorScaleGuard::operator=(ColorScaleGuard &&other) noexcept {
    if (this != &other) {
        restore();
        renderer_ = std::move(other.renderer_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.renderer_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @details A guard is active from a successful constructor until it ends. It is empty if it was default-constructed,
//! moved from or reset, if its constructor failed, or if its renderer has been destroyed.
//! @return true if the guard is active.
Renderer::ColorScaleGuard::operator bool() const noexcept { return active_ && renderer_.get() != nullptr; }

//! @details It puts the previous color scale back, as the destructor would, and leaves the guard empty. Nothing is put
//! back if the guard is empty or its renderer has been destroyed. SDL_GetError is left unchanged.
//! @see SDL_SetRenderColorScale
void Renderer::ColorScaleGuard::reset() noexcept {
    restore();
    renderer_.reset();
}

} // namespace Sdlx
