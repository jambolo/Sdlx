#pragma once

#include "Enums.h"
#include "Event.h"
#include "GPUDevice.h"
#include "GPURenderState.h"
#include "Properties.h"
#include "Surface.h"
#include "Texture.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <type_traits>

namespace Sdlx {

namespace detail {
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A 2D drawing context for a window, a surface or textures.
//!
//! A renderer draws points, lines, rectangles, textures and triangles. Create one for a Window (or create both with
//! createWithWindow), for a Surface (a software renderer), from a set of properties, or with a GPUDevice (a GPU
//! renderer, which can also draw with custom shaders through GPURenderState). Create textures from it with
//! createTexture. Each frame, clear the current target, draw, and call present to show the result. Drawing goes to the
//! current target: the window or surface, or a texture chosen with setTarget. The draw color, blend mode, viewport,
//! clip rectangle and scale apply to the drawing that follows; the state guards (TargetGuard, ViewportGuard and the
//! others) change one of them for a block of code.
//!
//! Drawing is queued, and the queue is carried out when the renderer needs it to be, at the latest by present. Call
//! flush to carry it out sooner, for example before using the graphics API directly.
//!
//! A Renderer is move-only, and destroys its renderer when it is destroyed. A borrowed Renderer (see borrow and
//! fromWindow) refers to a renderer that something else owns: it never destroys the renderer and keeps nothing alive.
//! owns tells whether a Renderer owns its renderer.
//!
//! A renderer for a window is also destroyed with its window; the window and its renderer may be destroyed in either
//! order. When the video subsystem quits, it destroys every renderer. When its renderer is destroyed, a Renderer
//! becomes empty: get returns nullptr and its functions fail. So does every Texture and GPURenderState made from the
//! renderer. After SDL_Quit, every Renderer is empty. A default-constructed or moved-from Renderer is empty too.
//!
//! A Renderer that owns a renderer for a window keeps the video subsystem initialized while it exists; keep a Session
//! or a Subsystem for the life of the application. A renderer without a window (a software renderer, or an offscreen
//! GPU renderer) works without the video subsystem. A software renderer keeps its Surface alive, and a GPU renderer
//! keeps the GPUDevice it was given alive.
//!
//! Functions report failure with false, nullptr or an empty result; call SDL_GetError for the reason.
//!
//! get returns the SDL_Renderer, for SDL functions that Renderer doesn't provide.
//!
//! @warning    Do not call SDL_DestroyRenderer on the pointer that get returns. The Renderer that owns the renderer
//!             would not know it was destroyed.
//! @warning    Create, use and destroy Renderers only on the main thread.
//! @see SDL_Renderer, SDL_DestroyRenderer

class Renderer {
  public:
    //! The vertical sync value with which present doesn't wait for the display's vertical refresh.
    //!
    //! @see SDL_RENDERER_VSYNC_DISABLED
    static constexpr int VSYNC_DISABLED = SDL_RENDERER_VSYNC_DISABLED;

    //! The vertical sync value with which present waits for the vertical refresh unless a frame is late.
    //!
    //! @see SDL_RENDERER_VSYNC_ADAPTIVE
    static constexpr int VSYNC_ADAPTIVE = SDL_RENDERER_VSYNC_ADAPTIVE;

    //! How a logical size is fitted to the output.
    //!
    //! @see SDL_RendererLogicalPresentation
    enum class LogicalPresentation : std::underlying_type_t<SDL_RendererLogicalPresentation> {
        //! There is no logical size in effect.
        DISABLED = SDL_LOGICAL_PRESENTATION_DISABLED,
        //! The rendered content is stretched to the output resolution.
        STRETCH = SDL_LOGICAL_PRESENTATION_STRETCH,
        //! The rendered content is fit to the largest dimension and the other dimension is letterboxed with the clear
        //! color.
        LETTERBOX = SDL_LOGICAL_PRESENTATION_LETTERBOX,
        //! The rendered content is fit to the smallest dimension and the other dimension extends beyond the output
        //! bounds.
        OVERSCAN = SDL_LOGICAL_PRESENTATION_OVERSCAN,
        //! The rendered content is scaled up by integer multiples to fit the output resolution.
        INTEGER_SCALE = SDL_LOGICAL_PRESENTATION_INTEGER_SCALE,
    };

    //! How texture coordinates outside the texture are handled.
    //!
    //! @see SDL_TextureAddressMode
    enum class TextureAddressMode : std::underlying_type_t<SDL_TextureAddressMode> {
        //! An invalid mode.
        INVALID = SDL_TEXTURE_ADDRESS_INVALID,
        //! Wrapping is enabled if texture coordinates are outside [0, 1], this is the default.
        AUTO = SDL_TEXTURE_ADDRESS_AUTO,
        //! Texture coordinates are clamped to the [0, 1] range.
        CLAMP = SDL_TEXTURE_ADDRESS_CLAMP,
        //! The texture is repeated (tiled).
        WRAP = SDL_TEXTURE_ADDRESS_WRAP,
    };

    //! Creates a renderer that draws to a window.
    //!
    //! @see SDL_CreateRenderer
    explicit Renderer(Window const &window, char const *name = nullptr);

    //! Creates a software renderer that draws to a surface.
    //!
    //! @see SDL_CreateSoftwareRenderer
    explicit Renderer(Surface const &surface);

    //! Creates a renderer from a set of properties.
    //!
    //! @see SDL_CreateRendererWithProperties
    explicit Renderer(Properties const &props);

    //! Creates a GPU renderer, which can draw with custom shaders.
    //!
    //! @see SDL_CreateGPURenderer
    Renderer(GPUDevice const &device, Window const &window);

    //! Takes ownership of a renderer.
    explicit Renderer(SDL_Renderer *renderer = nullptr) noexcept;

    //! Makes a Renderer that refers to a renderer without owning it.
    [[nodiscard]] static Renderer borrow(SDL_Renderer *renderer) noexcept;

    //! Returns a borrowed Renderer for a window's renderer.
    //!
    //! The result is empty if the window is empty or has no renderer. Like any borrowed Renderer (see borrow), it never
    //! destroys the renderer and keeps nothing alive, and it becomes empty when the renderer is destroyed.
    //!
    //! @param window The window
    //! @return A borrowed Renderer for the window's renderer.
    //! @see SDL_GetRenderer
    [[nodiscard]] static Renderer fromWindow(Window const &window) noexcept {
        return Renderer::borrow(SDL_GetRenderer(window.get()));
    }

    //! Destroys the Renderer.
    ~Renderer();

    Renderer(Renderer const &) = delete;

    //! Not allowed: a renderer has one owner, so a Renderer can't be copied.
    Renderer &operator=(Renderer const &) = delete;

    //! Moves a Renderer.
    Renderer(Renderer &&other) noexcept;

    //! Move-assigns a Renderer.
    Renderer &operator=(Renderer &&other) noexcept;

    //! Returns the renderer.
    SDL_Renderer *get() const noexcept;

    //! Tests whether the Renderer owns its renderer.
    //!
    //! It is false for an empty or borrowed Renderer, and once the renderer has been destroyed.
    //!
    //! @return true if the Renderer owns a renderer that still exists.
    bool owns() const noexcept { return owner_ && get() != nullptr; }

    //! Gives up ownership of the renderer and returns it.
    SDL_Renderer *release() noexcept;

    //! Replaces the renderer with another, or with none.
    void reset(SDL_Renderer *renderer = nullptr) noexcept;

    //! Exchanges the contents of two Renderers.
    void swap(Renderer &other) noexcept;

    //! Exchanges the contents of two Renderers.
    //!
    //! The same as a.swap(b). It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Renderers to exchange
    friend void swap(Renderer &a, Renderer &b) noexcept { a.swap(b); }

    //! Tests whether the Renderer has a renderer.
    //!
    //! A Renderer is empty if it was default-constructed, moved from, released or reset to nothing, if its renderer has
    //! been destroyed, or after SDL_Quit.
    //!
    //! @return true if the Renderer has a renderer.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Creates a window and a renderer for it.
    //!
    //! @see SDL_CreateWindowAndRenderer
    static bool createWithWindow(char const *title, int width, int height, Window::Flags flags, Window &window,
                                 Renderer &renderer);

    //! @name Drivers
    //! These tell which rendering drivers there are, before a renderer is created.
    //! @{

    //! Returns the number of rendering drivers built into SDL.
    //!
    //! The count includes the "software" driver.
    //!
    //! @return The number of rendering drivers.
    //! @see SDL_GetNumRenderDrivers
    static int getNumDrivers() noexcept { return SDL_GetNumRenderDrivers(); }

    //! Returns the name of a rendering driver built into SDL.
    //!
    //! The names are short identifiers such as "software". A name can be given to the constructor that takes a Window,
    //! to choose that driver.
    //!
    //! @param index The index of the driver, from 0 to getNumDrivers() - 1
    //! @return The name of the driver, or nullptr if the index is out of range.
    //! @see SDL_GetRenderDriver
    static char const *getDriverName(int index) noexcept { return SDL_GetRenderDriver(index); }

    //! @}

    //! @name Textures
    //! These create textures that belong to this renderer. On failure (for example, when the Renderer is empty), each
    //! returns an empty Texture; call SDL_GetError for the reason.
    //! @{

    //! Creates a texture of a given size and format.
    //!
    //! This is the same as the matching Texture constructor. The pixels are undefined until they are written.
    //!
    //! @param format The pixel format
    //! @param access How the pixels will be changed (a Texture::Access value; see the Texture constructor)
    //! @param width,height The size of the texture, in pixels
    //! @return The new Texture.
    //! @see SDL_CreateTexture
    [[nodiscard]] Texture createTexture(SDL_PixelFormat format, Texture::Access access, int width, int height) const {
        return Texture(*this, format, access, width, height);
    }

    //! Creates a texture with a copy of a surface's pixels.
    //!
    //! This is the same as the matching Texture constructor. The texture is static: change its pixels with
    //! Texture::update.
    //!
    //! @param surface The surface to copy
    //! @return The new Texture.
    //! @see SDL_CreateTextureFromSurface
    [[nodiscard]] Texture createTexture(Surface const &surface) const { return Texture(*this, surface); }

    //! Creates a texture from a set of properties.
    //!
    //! This is the same as the matching Texture constructor. The properties give the format, access, size and other
    //! values of the texture.
    //!
    //! @param props The properties of the texture
    //! @return The new Texture.
    //! @see SDL_CreateTextureWithProperties
    [[nodiscard]] Texture createTexture(Properties const &props) const { return Texture(*this, props); }

    //! @}

    //! @name Custom shaders
    //! These work only with a GPU renderer (see the constructor that takes a GPUDevice). A function that returns bool
    //! returns false on failure (for example, when the Renderer is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the GPU device the renderer draws with.
    //!
    //! @see SDL_GetGPURendererDevice
    GPUDevice getGPUDevice() const;

    //! Creates a GPU render state for this renderer.
    //!
    //! This is the same as the matching GPURenderState constructor. The state can be made current with
    //! setGPURenderState. When the renderer is destroyed, the GPURenderState becomes empty.
    //!
    //! @param info The description of the state
    //! @return The new GPURenderState, or an empty GPURenderState on failure; call SDL_GetError for the reason.
    //! @see SDL_CreateGPURenderState
    [[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const {
        return GPURenderState(*this, info);
    }

    //! Sets the custom GPU render state used by the drawing that follows.
    //!
    //! @see SDL_SetGPURenderState
    bool setGPURenderState(GPURenderState const &state);

    //! @}

    //! @name Renderer values
    //! These get and set a renderer's values. A function that returns bool returns false on failure (for example, when
    //! the Renderer is empty); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the renderer's rendering driver.
    //!
    //! It is one of the names that getDriverName returns, such as "software".
    //!
    //! @return The name of the rendering driver, or nullptr on failure.
    //! @see SDL_GetRendererName
    char const *getName() const { return SDL_GetRendererName(get()); }

    //! Returns the renderer's properties.
    //!
    //! The properties describe the renderer, with values such as its name and its largest texture size
    //! (SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER). They belong to the renderer: the returned Properties never destroys
    //! them, and they are destroyed with the renderer.
    //!
    //! @return The renderer's properties, or an empty Properties if the Renderer is empty.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Properties props = renderer.getProperties();
    //! int maxTextureSize = static_cast<int>(props.getNumber(SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER));
    //! (void)maxTextureSize;
    //! @endcode
    //! @see SDL_GetRendererProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetRendererProperties(get())); }

    //! Returns the window the renderer draws to.
    //!
    //! The result is a borrowed Window: it never destroys the window. It is empty for a renderer without a window, and
    //! once the window is destroyed.
    //!
    //! @return The window the renderer draws to, or an empty Window.
    //! @see SDL_GetRenderWindow
    Window getWindow() const { return Window::borrow(SDL_GetRenderWindow(get())); }

    //! Gets the size of the output, in pixels.
    //!
    //! The output is the window or surface the renderer draws to. The size is the output's real size, whatever the
    //! render target and the logical presentation; for the size of the current target, use getCurrentOutputSize.
    //!
    //! @param width,height Receive the size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderOutputSize
    bool getOutputSize(int &width, int &height) const { return SDL_GetRenderOutputSize(get(), &width, &height); }

    //! Gets the size of the current target, in pixels.
    //!
    //! This is the size of the render target if one is set (see setTarget), and otherwise the size of the output.
    //!
    //! @param width,height Receive the size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetCurrentRenderOutputSize
    bool getCurrentOutputSize(int &width, int &height) const {
        return SDL_GetCurrentRenderOutputSize(get(), &width, &height);
    }

    //! Sets the texture that drawing goes to.
    //!
    //! Drawing goes to the output (the window or surface) until a target is set. Each target, and the output, has its
    //! own viewport, clip rectangle, scale and logical presentation, which it keeps while another target is current.
    //! Set the output as the target again before calling present (see present). To change the target for a block of
    //! code, use a TargetGuard.
    //!
    //! @param target A texture created by this renderer with Texture::Access::TARGET, or an empty Texture to draw to
    //!               the output again
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   If the texture is destroyed while it is the target, drawing goes to the output again. Keep the texture
    //!         alive while it is the target.
    //! @see SDL_SetRenderTarget
    bool setTarget(Texture const &target) { return SDL_SetRenderTarget(get(), target.get()); }

    //! Returns the texture that drawing goes to.
    //!
    //! The result shares the texture, as a copy of a Texture does. It is empty when drawing goes to the output, or if
    //! the Renderer is empty.
    //!
    //! @return The render target, or an empty Texture.
    //! @see SDL_GetRenderTarget
    Texture getTarget() const { return Texture::share(SDL_GetRenderTarget(get())); }

    //! Sets a size to draw at that doesn't depend on the size of the target.
    //!
    //! The renderer then acts as if the current target had the logical size, and fits the drawing to the target's real
    //! size as the mode says, for example with letterboxing. This lets a game draw at a fixed resolution in a window of
    //! any size or pixel density. Each render target has its own logical presentation; this sets the current target's.
    //! Use convertEventToRenderCoordinates to turn the positions in events into logical coordinates.
    //!
    //! @param width,height The logical size
    //! @param mode How to fit the logical size to the target, or Renderer::LogicalPresentation::DISABLED to draw at the
    //!             target's real size
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderLogicalPresentation
    bool setLogicalPresentation(int width, int height, LogicalPresentation mode) {
        return SDL_SetRenderLogicalPresentation(get(), width, height,
                                                static_cast<SDL_RendererLogicalPresentation>(mode));
    }

    //! Gets the logical size and how it is fitted to the target.
    //!
    //! The values are the current target's, as setLogicalPresentation set them.
    //!
    //! @param width,height Receive the logical size
    //! @param mode Receives how the logical size is fitted to the target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderLogicalPresentation
    bool getLogicalPresentation(int &width, int &height, LogicalPresentation &mode) const {
        auto sdlMode = static_cast<SDL_RendererLogicalPresentation>(mode);
        bool const result = SDL_GetRenderLogicalPresentation(get(), &width, &height, &sdlMode);
        mode = static_cast<LogicalPresentation>(sdlMode);
        return result;
    }

    //! Gets the area of the target that the logical size is fitted to.
    //!
    //! The area depends on the mode and the target's size. With logical presentation disabled, it is the whole target.
    //! The values are the current target's.
    //!
    //! @param rect Receives the area, in pixels
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderLogicalPresentationRect
    bool getLogicalPresentationRect(SDL_FRect &rect) const {
        return SDL_GetRenderLogicalPresentationRect(get(), &rect);
    }

    //! Converts a point in the window to drawing coordinates.
    //!
    //! The conversion takes account of the window's size, the logical presentation, the scale and the viewport.
    //!
    //! @param windowX,windowY The point in the window
    //! @param x,y Receive the point in drawing coordinates
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderCoordinatesFromWindow
    bool coordinatesFromWindow(float windowX, float windowY, float &x, float &y) const {
        return SDL_RenderCoordinatesFromWindow(get(), windowX, windowY, &x, &y);
    }

    //! Converts a point in drawing coordinates to the window.
    //!
    //! The conversion takes account of the window's size, the logical presentation, the scale and the viewport.
    //!
    //! @param x,y The point in drawing coordinates
    //! @param windowX,windowY Receive the point in the window
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderCoordinatesToWindow
    bool coordinatesToWindow(float x, float y, float &windowX, float &windowY) const {
        return SDL_RenderCoordinatesToWindow(get(), x, y, &windowX, &windowY);
    }

    //! Converts the positions in an event to drawing coordinates.
    //!
    //! Mouse, touch and pen events are converted, taking account of the window's size, the logical presentation, the
    //! scale and the viewport. Touch positions, which are relative to the window's size, become drawing coordinates.
    //! Relative mouse motion is converted too; to leave it alone, convert single fields with coordinatesFromWindow
    //! instead. The converted positions may lie outside the drawing area.
    //!
    //! @param event The event to convert
    //! @return true if the event was converted or needs no conversion, false on failure; call SDL_GetError for the
    //!         reason.
    //! @see SDL_ConvertEventToRenderCoordinates
    bool convertEventToRenderCoordinates(SDL_Event &event) const {
        return SDL_ConvertEventToRenderCoordinates(get(), &event);
    }

    //! Converts the positions in an event to drawing coordinates.
    //!
    //! This is the same as the overload that takes an SDL_Event.
    //!
    //! @param event The event to convert
    //! @return true if the event was converted or needs no conversion, false on failure; call SDL_GetError for the
    //!         reason.
    //! @see SDL_ConvertEventToRenderCoordinates
    bool convertEventToRenderCoordinates(Event &event) const {
        return SDL_ConvertEventToRenderCoordinates(get(), event.get());
    }

    //! Sets the area of the current target that drawing goes to.
    //!
    //! Drawing is clipped to the viewport, and its top-left corner becomes (0, 0) for the drawing that follows. Each
    //! render target has its own viewport; this sets the current target's. To change the viewport for a block of code,
    //! use a ViewportGuard.
    //!
    //! @param rect The area, with a width and height of 0 or more, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderViewport
    bool setViewport(SDL_Rect const *rect) { return SDL_SetRenderViewport(get(), rect); }

    //! Gets the area of the current target that drawing goes to.
    //!
    //! If no viewport was set, the area is the whole target (see isViewportSet).
    //!
    //! @param rect Receives the area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderViewport
    bool getViewport(SDL_Rect &rect) const { return SDL_GetRenderViewport(get(), &rect); }

    //! Tests whether a viewport was set on the current target.
    //!
    //! It is false when the viewport is the whole target because none was set, or because it was set to nullptr. Code
    //! that saves and restores the viewport uses it to choose between restoring a rectangle and restoring nullptr.
    //!
    //! @return true if a viewport rectangle was set.
    //! @see SDL_RenderViewportSet
    bool isViewportSet() const { return SDL_RenderViewportSet(get()); }

    //! Gets the part of the viewport that is safe for interactive content.
    //!
    //! Some screens have parts that are hidden or can't be touched, such as notches, rounded corners, on-screen
    //! controls or TV overscan. Keep important and interactive content in the safe area, but go on drawing the rest of
    //! the target.
    //!
    //! @param rect Receives the safe area
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderSafeArea
    bool getSafeArea(SDL_Rect &rect) const { return SDL_GetRenderSafeArea(get(), &rect); }

    //! Sets the clip rectangle of the current target.
    //!
    //! Drawing outside the clip rectangle is discarded. The rectangle is relative to the viewport. Each render target
    //! has its own clip rectangle; this sets the current target's. To change the clip rectangle for a block of code,
    //! use a ClipRectGuard.
    //!
    //! @param rect The clip rectangle, or nullptr to disable clipping
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderClipRect
    bool setClipRect(SDL_Rect const *rect) { return SDL_SetRenderClipRect(get(), rect); }

    //! Gets the clip rectangle of the current target.
    //!
    //! If clipping is disabled, the rectangle is empty; isClipEnabled tells which.
    //!
    //! @param rect Receives the clip rectangle, or an empty rectangle if clipping is disabled
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderClipRect
    bool getClipRect(SDL_Rect &rect) const { return SDL_GetRenderClipRect(get(), &rect); }

    //! Tests whether clipping is enabled on the current target.
    //!
    //! Setting a clip rectangle enables clipping, and setting nullptr disables it (see setClipRect).
    //!
    //! @return true if clipping is enabled.
    //! @see SDL_RenderClipEnabled
    bool isClipEnabled() const { return SDL_RenderClipEnabled(get()); }

    //! Sets the scale applied to drawing coordinates.
    //!
    //! Coordinates are multiplied by the scale before they are drawn, so one coordinate system can serve several
    //! resolutions. Whole-number scales give the best results. Each render target has its own scale; this sets the
    //! current target's. To change the scale for a block of code, use a ScaleGuard.
    //!
    //! @param scaleX,scaleY The horizontal and vertical scales
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderScale
    bool setScale(float scaleX, float scaleY) { return SDL_SetRenderScale(get(), scaleX, scaleY); }

    //! Gets the scale applied to drawing coordinates.
    //!
    //! The values are the current target's (see setScale).
    //!
    //! @param scaleX,scaleY Receive the horizontal and vertical scales
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderScale
    bool getScale(float &scaleX, float &scaleY) const { return SDL_GetRenderScale(get(), &scaleX, &scaleY); }

    //! Sets the color used to clear and to draw points, lines and rectangles.
    //!
    //! Debug text (drawDebugText) is drawn in this color too. The draw blend mode (setDrawBlendMode) sets how its alpha
    //! is used. The draw color belongs to the renderer, not to a render target. To change it for a block of code, use
    //! a DrawColorGuard.
    //!
    //! @param r,g,b,a The color components, from 0 to 255
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderDrawColor
    bool setDrawColor(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
        return SDL_SetRenderDrawColor(get(), r, g, b, a);
    }

    //! Sets the draw color, as components from 0 to 1.
    //!
    //! This is the same as setDrawColor, with more precision.
    //!
    //! @param r,g,b,a The color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderDrawColorFloat
    bool setDrawColorFloat(float r, float g, float b, float a) {
        return SDL_SetRenderDrawColorFloat(get(), r, g, b, a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles.
    //!
    //! The components are from 0 to 255 (see setDrawColor).
    //!
    //! @param r,g,b,a Receive the color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderDrawColor
    bool getDrawColor(std::uint8_t &r, std::uint8_t &g, std::uint8_t &b, std::uint8_t &a) const {
        return SDL_GetRenderDrawColor(get(), &r, &g, &b, &a);
    }

    //! Gets the draw color, as components from 0 to 1.
    //!
    //! This is the same as getDrawColor, with more precision.
    //!
    //! @param r,g,b,a Receive the color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderDrawColorFloat
    bool getDrawColorFloat(float &r, float &g, float &b, float &a) const {
        return SDL_GetRenderDrawColorFloat(get(), &r, &g, &b, &a);
    }

    //! Sets the scale applied to the brightness of everything drawn.
    //!
    //! The color scale multiplies the color of every pixel drawn, but not its alpha. It adjusts brightness for HDR
    //! output, or the brightness of HDR content shown on an SDR display. The color scale belongs to the renderer, not
    //! to a render target. To change it for a block of code, use a ColorScaleGuard.
    //!
    //! @param scale The color scale
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderColorScale
    bool setColorScale(float scale) { return SDL_SetRenderColorScale(get(), scale); }

    //! Gets the scale applied to the brightness of everything drawn.
    //!
    //! See setColorScale.
    //!
    //! @param scale Receives the color scale
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderColorScale
    bool getColorScale(float &scale) const { return SDL_GetRenderColorScale(get(), &scale); }

    //! Sets the blend mode used to draw points, lines and rectangles.
    //!
    //! The draw blend mode applies to drawing that uses no texture; a texture has its own (Texture::setBlendMode). If
    //! the renderer doesn't support the mode, or the mode is BlendMode::INVALID, this returns false and the draw blend
    //! mode is unchanged. The draw blend mode belongs to the renderer, not to a render target. To change it for a block
    //! of code, use a DrawBlendModeGuard.
    //!
    //! @param blendMode The blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderDrawBlendMode
    bool setDrawBlendMode(BlendMode blendMode) {
        return SDL_SetRenderDrawBlendMode(get(), static_cast<SDL_BlendMode>(blendMode));
    }

    //! Gets the blend mode used to draw points, lines and rectangles.
    //!
    //! See setDrawBlendMode.
    //!
    //! @param blendMode Receives the blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderDrawBlendMode
    bool getDrawBlendMode(BlendMode &blendMode) const {
        auto sdlMode = static_cast<SDL_BlendMode>(blendMode);
        bool const result = SDL_GetRenderDrawBlendMode(get(), &sdlMode);
        blendMode = static_cast<BlendMode>(sdlMode);
        return result;
    }

    //! Sets how drawGeometry handles texture coordinates outside 0 to 1.
    //!
    //! The modes apply to drawGeometry and drawGeometryRaw. Renderer::TextureAddressMode::AUTO, the default, repeats
    //! the texture when coordinates go outside 0 to 1; Renderer::TextureAddressMode::CLAMP clamps the coordinates to 0
    //! to 1, and Renderer::TextureAddressMode::WRAP repeats the texture.
    //!
    //! @param uMode,vMode The horizontal and vertical address modes
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderTextureAddressMode
    bool setTextureAddressMode(TextureAddressMode uMode, TextureAddressMode vMode) {
        return SDL_SetRenderTextureAddressMode(get(), static_cast<SDL_TextureAddressMode>(uMode),
                                               static_cast<SDL_TextureAddressMode>(vMode));
    }

    //! Gets how drawGeometry handles texture coordinates outside 0 to 1.
    //!
    //! See setTextureAddressMode.
    //!
    //! @param uMode,vMode Receive the horizontal and vertical address modes
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderTextureAddressMode
    bool getTextureAddressMode(TextureAddressMode &uMode, TextureAddressMode &vMode) const {
        auto sdlUMode = static_cast<SDL_TextureAddressMode>(uMode);
        auto sdlVMode = static_cast<SDL_TextureAddressMode>(vMode);
        bool const result = SDL_GetRenderTextureAddressMode(get(), &sdlUMode, &sdlVMode);
        uMode = static_cast<TextureAddressMode>(sdlUMode);
        vMode = static_cast<TextureAddressMode>(sdlVMode);
        return result;
    }

    //! Sets the scale mode of the textures created after this call.
    //!
    //! A new renderer uses ScaleMode::LINEAR. Textures that already exist keep their scale mode; change one with
    //! Texture::setScaleMode.
    //!
    //! @param scaleMode The scale mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetDefaultTextureScaleMode
    bool setDefaultTextureScaleMode(ScaleMode scaleMode) {
        return SDL_SetDefaultTextureScaleMode(get(), static_cast<SDL_ScaleMode>(scaleMode));
    }

    //! Gets the scale mode of new textures.
    //!
    //! See setDefaultTextureScaleMode.
    //!
    //! @param scaleMode Receives the scale mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetDefaultTextureScaleMode
    bool getDefaultTextureScaleMode(ScaleMode &scaleMode) const {
        auto sdlMode = static_cast<SDL_ScaleMode>(scaleMode);
        bool const result = SDL_GetDefaultTextureScaleMode(get(), &sdlMode);
        scaleMode = static_cast<ScaleMode>(sdlMode);
        return result;
    }

    //! Sets how present waits for the display's vertical refresh.
    //!
    //! A new renderer has vertical sync disabled. Not every driver supports every value, so check the result.
    //!
    //! @param vsync The number of vertical refreshes per present (1 to sync with every refresh),
    //!              VSYNC_DISABLED, or VSYNC_ADAPTIVE
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetRenderVSync
    bool setVSync(int vsync) { return SDL_SetRenderVSync(get(), vsync); }

    //! Gets how present waits for the display's vertical refresh.
    //!
    //! See setVSync.
    //!
    //! @param vsync Receives the vertical sync (see setVSync)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetRenderVSync
    bool getVSync(int &vsync) const { return SDL_GetRenderVSync(get(), &vsync); }

    //! Returns the CAMetalLayer of a Metal renderer.
    //!
    //! The result is a `void *`, which can be cast to `CAMetalLayer *`. On a Metal renderer, the queued drawing is
    //! carried out first.
    //!
    //! @return The CAMetalLayer, or nullptr if this isn't a Metal renderer (no error is set) or if the Renderer is
    //!         empty.
    //! @see SDL_GetRenderMetalLayer
    void *getMetalLayer() { return SDL_GetRenderMetalLayer(get()); }

    //! Returns the Metal command encoder of a Metal renderer for the current frame.
    //!
    //! The result is a `void *`, which can be cast to `id<MTLRenderCommandEncoder>`. On a Metal renderer, the queued
    //! drawing is carried out first. Metal may give no drawable for a window that is hidden, minimized or offscreen;
    //! check the result.
    //!
    //! @return The command encoder, or nullptr if this isn't a Metal renderer (no error is set), if the Renderer is
    //!         empty, or when Metal gives no drawable.
    //! @see SDL_GetRenderMetalCommandEncoder
    void *getMetalCommandEncoder() { return SDL_GetRenderMetalCommandEncoder(get()); }

    //! Adds Vulkan semaphores to synchronize the current frame's rendering with.
    //!
    //! The renderer waits for waitSemaphore before it submits the frame's rendering, and signals signalSemaphore when
    //! that rendering is done. Call it for each frame that needs it. The renderer may have several frames in flight,
    //! so use several semaphores; SDL_PROP_RENDERER_VULKAN_SWAPCHAIN_IMAGE_COUNT_NUMBER in getProperties gives the
    //! number needed. It fails if this isn't a Vulkan renderer.
    //!
    //! @param waitStageMask The VkPipelineStageFlags of the wait
    //! @param waitSemaphore A VkSemaphore (as std::int64_t) to wait on before rendering, or 0 for none
    //! @param signalSemaphore A VkSemaphore (as std::int64_t) to signal after rendering, or 0 for none
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @warning    This is not safe to call from two threads at once.
    //! @see SDL_AddVulkanRenderSemaphores
    bool addVulkanSemaphores(std::uint32_t waitStageMask, std::int64_t waitSemaphore, std::int64_t signalSemaphore) {
        return SDL_AddVulkanRenderSemaphores(get(), waitStageMask, waitSemaphore, signalSemaphore);
    }

    //! @}

    //! @name Drawing
    //! These are the drawing functions. They draw to the current target, within the viewport and the clip rectangle,
    //! in coordinates that the scale and the logical presentation apply to. They return false on failure (for example,
    //! when the Renderer is empty); call SDL_GetError for the reason. Points, lines and rectangles use the draw color
    //! and draw blend mode. Textures use their own color and alpha modulation, blend mode and scale mode.
    //! @{

    //! Fills the whole target with the draw color.
    //!
    //! The viewport and the clip rectangle are ignored. The output's contents are undefined after present, so clear it
    //! at the start of each frame.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderClear
    bool clear() { return SDL_RenderClear(get()); }

    //! Draws a point.
    //!
    //! The point is drawn in the draw color. Its coordinates are floats, so it can lie between pixels.
    //!
    //! @param x,y The location of the point
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderPoint
    bool drawPoint(float x, float y) { return SDL_RenderPoint(get(), x, y); }

    //! Draws points.
    //!
    //! This draws each point as drawPoint does, in one call.
    //!
    //! @param points The points
    //! @param count The number of points
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderPoints
    bool drawPoints(SDL_FPoint const *points, int count) { return SDL_RenderPoints(get(), points, count); }

    //! Draws a line.
    //!
    //! The line is drawn in the draw color, including both end points.
    //!
    //! @param x1,y1 The start of the line
    //! @param x2,y2 The end of the line
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderLine
    bool drawLine(float x1, float y1, float x2, float y2) { return SDL_RenderLine(get(), x1, y1, x2, y2); }

    //! Draws connected lines.
    //!
    //! Each point is joined to the next by a line, so count points make count - 1 lines.
    //!
    //! @param points The points along the lines
    //! @param count The number of points
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderLines
    bool drawLines(SDL_FPoint const *points, int count) { return SDL_RenderLines(get(), points, count); }

    //! Draws the outline of a rectangle.
    //!
    //! The outline is drawn in the draw color.
    //!
    //! @param rect The rectangle, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderRect
    bool drawRect(SDL_FRect const *rect) { return SDL_RenderRect(get(), rect); }

    //! Draws the outlines of rectangles.
    //!
    //! This draws each rectangle as drawRect does, in one call.
    //!
    //! @param rects The rectangles
    //! @param count The number of rectangles
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderRects
    bool drawRects(SDL_FRect const *rects, int count) { return SDL_RenderRects(get(), rects, count); }

    //! Fills a rectangle.
    //!
    //! The rectangle is filled with the draw color.
    //!
    //! @param rect The rectangle, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderFillRect
    bool fillRect(SDL_FRect const *rect) { return SDL_RenderFillRect(get(), rect); }

    //! Fills rectangles.
    //!
    //! This fills each rectangle as fillRect does, in one call.
    //!
    //! @param rects The rectangles
    //! @param count The number of rectangles
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderFillRects
    bool fillRects(SDL_FRect const *rects, int count) { return SDL_RenderFillRects(get(), rects, count); }

    //! Draws part of a texture into a rectangle of the target.
    //!
    //! The part of the texture is scaled to fill the rectangle.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle of the texture, or nullptr for the whole texture
    //! @param dstRect The rectangle of the target, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTexture
    bool drawTexture(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect) {
        return SDL_RenderTexture(get(), texture.get(), srcRect, dstRect);
    }

    //! Draws part of a texture into a rectangle of the target, rotated and flipped.
    //!
    //! The part of the texture is scaled to fill dstRect, flipped as flip says, and rotated around center.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle of the texture, or nullptr for the whole texture
    //! @param dstRect The rectangle of the target, or nullptr for the whole target
    //! @param angle The clockwise rotation, in degrees
    //! @param center The point to rotate around, relative to dstRect, or nullptr for its center
    //! @param flip How to flip the texture
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTextureRotated
    bool drawTextureRotated(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect, double angle,
                            SDL_FPoint const *center, FlipMode flip) {
        return SDL_RenderTextureRotated(get(), texture.get(), srcRect, dstRect, angle, center,
                                        static_cast<SDL_FlipMode>(flip));
    }

    //! Draws part of a texture into a parallelogram of the target.
    //!
    //! Three corners of the parallelogram are given, and the fourth follows from them. This can scale, rotate, flip and
    //! skew the texture.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle of the texture, or nullptr for the whole texture
    //! @param origin Where the top-left corner goes, or nullptr for the top-left of the target
    //! @param right Where the top-right corner goes, or nullptr for the top-right of the target
    //! @param down Where the bottom-left corner goes, or nullptr for the bottom-left of the target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTextureAffine
    bool drawTextureAffine(Texture const &texture, SDL_FRect const *srcRect, SDL_FPoint const *origin,
                           SDL_FPoint const *right, SDL_FPoint const *down) {
        return SDL_RenderTextureAffine(get(), texture.get(), srcRect, origin, right, down);
    }

    //! Fills a rectangle of the target by repeating part of a texture.
    //!
    //! The part of the texture is scaled by scale and repeated as many times as needed to fill dstRect. For example, a
    //! 32x32 part with a scale of 2 fills the rectangle with 64x64 tiles.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle to repeat, or nullptr for the whole texture
    //! @param scale The scale applied to each tile (2 doubles its size)
    //! @param dstRect The rectangle to fill, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTextureTiled
    bool drawTextureTiled(Texture const &texture, SDL_FRect const *srcRect, float scale, SDL_FRect const *dstRect) {
        return SDL_RenderTextureTiled(get(), texture.get(), srcRect, scale, dstRect);
    }

    //! Draws part of a texture as a 9-grid into a rectangle of the target.
    //!
    //! The part of the texture is split into a 3x3 grid by the corner sizes. The corners keep their size (times
    //! scale), the edges are stretched along their length, and the center is stretched to fill the rest. This draws
    //! frames and buttons of any size from one image.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle to use as the 9-grid, or nullptr for the whole texture
    //! @param leftWidth The width of the left corners in srcRect, in pixels
    //! @param rightWidth The width of the right corners in srcRect, in pixels
    //! @param topHeight The height of the top corners in srcRect, in pixels
    //! @param bottomHeight The height of the bottom corners in srcRect, in pixels
    //! @param scale The scale applied to the corners, or 0 for no scaling
    //! @param dstRect The rectangle to fill, or nullptr for the whole target
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTexture9Grid
    bool drawTexture9Grid(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                          float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect) {
        return SDL_RenderTexture9Grid(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight, bottomHeight,
                                      scale, dstRect);
    }

    //! Draws part of a texture as a 9-grid into a rectangle of the target, repeating its edges and center.
    //!
    //! This is like drawTexture9Grid, but the edges and center are repeated to fill their space instead of being
    //! stretched.
    //!
    //! @param texture The texture, created by this renderer
    //! @param srcRect The rectangle to use as the 9-grid, or nullptr for the whole texture
    //! @param leftWidth The width of the left corners in srcRect, in pixels
    //! @param rightWidth The width of the right corners in srcRect, in pixels
    //! @param topHeight The height of the top corners in srcRect, in pixels
    //! @param bottomHeight The height of the bottom corners in srcRect, in pixels
    //! @param scale The scale applied to the corners, or 0 for no scaling
    //! @param dstRect The rectangle to fill, or nullptr for the whole target
    //! @param tileScale The scale applied to the repeated edges and center, or 1 for no scaling
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderTexture9GridTiled
    bool drawTexture9GridTiled(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                               float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect,
                               float tileScale) {
        return SDL_RenderTexture9GridTiled(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight,
                                           bottomHeight, scale, dstRect, tileScale);
    }

    //! Draws triangles, optionally textured.
    //!
    //! Each vertex has a position, a color and texture coordinates. Without indices, each group of three vertices is a
    //! triangle. The vertex colors take the place of the texture's color and alpha modulation, which are ignored.
    //! setTextureAddressMode sets how texture coordinates outside 0 to 1 are handled.
    //!
    //! @param texture The texture, or an empty Texture for untextured triangles
    //! @param vertices The vertices
    //! @param vertexCount The number of vertices
    //! @param indices The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param indexCount The number of indices
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //!
    //! @par Example
    //! @code{.cpp}
    //! class TriangleApp : public Application
    //! {
    //!   public:
    //!     Result init(std::vector<std::string> const &) override
    //!     {
    //!         window_ = Window("Triangle Example", 800, 600);
    //!         renderer_ = Renderer(window_);
    //!         return renderer_ ? Result::CONTINUE : Result::FAILURE;
    //!     }
    //!
    //!     Result iterate() override
    //!     {
    //!         SDL_Vertex const vertices[3] = {
    //!             {{400, 150}, {1.0f, 0.0f, 0.0f, 1.0f}, {0, 0}}, // top
    //!             {{200, 450}, {0.0f, 0.0f, 1.0f, 1.0f}, {0, 0}}, // left
    //!             {{600, 450}, {0.0f, 1.0f, 0.0f, 1.0f}, {0, 0}}, // right
    //!         };
    //!
    //!         renderer_.setDrawColor(0, 0, 0, 255);
    //!         renderer_.clear();
    //!         renderer_.drawGeometry(Texture(), vertices, 3, nullptr, 0);
    //!         renderer_.present();
    //!         return Result::CONTINUE;
    //!     }
    //!
    //!   private:
    //!     Window window_;
    //!     Renderer renderer_;
    //! };
    //!
    //! int main(int argc, char *argv[])
    //! {
    //!     return Application::run<TriangleApp>(argc, argv);
    //! }
    //! @endcode
    //! @see SDL_RenderGeometry
    bool drawGeometry(Texture const &texture, SDL_Vertex const *vertices, int vertexCount, int const *indices,
                      int indexCount) {
        return SDL_RenderGeometry(get(), texture.get(), vertices, vertexCount, indices, indexCount);
    }

    //! Draws triangles from separate arrays of positions, colors and texture coordinates.
    //!
    //! This is like drawGeometry, for vertex data that is laid out differently: each array has its own stride, so the
    //! values can come from a larger structure, and the indices can be 1, 2 or 4 bytes each.
    //!
    //! @param texture The texture, or an empty Texture for untextured triangles
    //! @param xy,xyStride The positions (pairs of floats), and the distance in bytes between them
    //! @param color,colorStride The colors, and the distance in bytes between them
    //! @param uv,uvStride The texture coordinates (pairs of floats), and the distance in bytes between them
    //! @param vertexCount The number of vertices
    //! @param indices The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param indexCount The number of indices
    //! @param indexSize The size in bytes of each index: 1, 2 or 4
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderGeometryRaw
    bool drawGeometryRaw(Texture const &texture, float const *xy, int xyStride, SDL_FColor const *color,
                         int colorStride, float const *uv, int uvStride, int vertexCount, void const *indices,
                         int indexCount, int indexSize) {
        return SDL_RenderGeometryRaw(get(), texture.get(), xy, xyStride, color, colorStride, uv, uvStride, vertexCount,
                                     indices, indexCount, indexSize);
    }

    //! Draws text with a small built-in font, for debugging.
    //!
    //! Each character is 8x8 pixels, drawn in the draw color; use setScale or the logical presentation to make it
    //! larger. Only ASCII and Latin-1 characters (up to U+00FF) have glyphs; any other character is drawn as a
    //! placeholder glyph. The text is drawn on one line: there is no wrapping, and a newline is drawn as a space. The
    //! font is meant for debugging, not for finished applications.
    //!
    //! @param x,y The location of the top-left corner of the text
    //! @param text The text, in UTF-8
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_RenderDebugText
    bool drawDebugText(float x, float y, char const *text) { return SDL_RenderDebugText(get(), x, y, text); }

    //! Draws formatted text with the debug font.
    //!
    //! @see SDL_RenderDebugTextFormat
    bool drawDebugTextFormat(float x, float y, SDL_PRINTF_FORMAT_STRING char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(4);

    //! @}

    //! @name Output
    //! These return false on failure (for example, when the Renderer is empty); call SDL_GetError for the reason.
    //! @{

    //! Shows what was drawn since the last present.
    //!
    //! Drawing goes to a back buffer, and present shows the finished frame, so call it once per frame, after all of the
    //! frame's drawing. It fails while a texture is the render target, except on an offscreen GPU renderer, where it
    //! completes the frame drawn to the target.
    //!
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The contents of the output are undefined after this. Clear before drawing the next frame.
    //! @see SDL_RenderPresent
    bool present() { return SDL_RenderPresent(get()); }

    //! Carries out the queued drawing now.
    //!
    //! @see SDL_FlushRenderer
    bool flush();

    //! Copies pixels of the current target into a new surface.
    //!
    //! The rectangle is clipped to the viewport. The pixels are the target's real pixels; with a logical presentation,
    //! use getLogicalPresentationRect to find the area that holds the content.
    //!
    //! @param rect The rectangle to copy, relative to the viewport, or nullptr for the whole viewport
    //! @return A Surface with a copy of the pixels, or an empty Surface on failure; call SDL_GetError for the reason.
    //! @note   This is slow. Call it before present, which leaves the output undefined.
    //! @see SDL_RenderReadPixels
    [[nodiscard]] Surface readPixels(SDL_Rect const *rect = nullptr) const {
        return Surface(SDL_RenderReadPixels(get(), rect));
    }

    //! @}

    //! @name State guards
    //! Each guard changes one part of the renderer's state for a block of code: it sets a new value when it is created
    //! and puts the previous value back when it is destroyed.
    //! @{

    //! A scoped change of a renderer's render target.
    class TargetGuard;

    //! A scoped change of a renderer's draw color.
    class DrawColorGuard;

    //! A scoped change of a renderer's draw blend mode.
    class DrawBlendModeGuard;

    //! A scoped change of a renderer's viewport.
    class ViewportGuard;

    //! A scoped change of a renderer's clip rectangle.
    class ClipRectGuard;

    //! A scoped change of a renderer's scale.
    class ScaleGuard;

    //! A scoped change of a renderer's color scale.
    class ColorScaleGuard;

    //! @}

  private:
    Renderer(SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold,
             Surface surface, bool owner) noexcept;

    void adopt(SDL_Renderer *renderer, Surface const &surface) noexcept;
    void destroy() noexcept;

    SDL_Renderer *renderer_ = nullptr;                 // The renderer; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_;       // The renderer's state block; nullptr if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner of a renderer with a window only: the video hold.
    Surface surface_;    // Owner of a renderer without a window only: the surface it draws to.
    GPUDevice device_;   // The GPUDevice a GPU renderer was given (a copy); empty otherwise.
    bool owner_ = false; // True for an owner; false if empty or borrowed.
};

//! A scoped change of a renderer's render target.
//!
//! The guard sets a new render target when it is created and puts the previous one back when it is destroyed, so a
//! block of code can draw to a target texture without disturbing its caller's target:
//!
//! @code{.cpp}
//! {
//!     Renderer::TargetGuard guard(renderer, minimap);
//!     renderer.clear();
//!     drawMap(renderer);
//! } // drawing goes to the previous target again
//! renderer.drawTexture(minimap, nullptr, &minimapRect);
//! @endcode
//!
//! The guard keeps the previous target texture alive until it ends. Each target keeps its own viewport, clip
//! rectangle and scale, so changing the target loses none of them; a new texture starts with the whole texture as its
//! viewport, clipping disabled and a scale of 1.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderTarget, SDL_SetRenderTarget
class Renderer::TargetGuard {
  public:
    TargetGuard() noexcept;

    //! Sets a new render target and saves the previous one.
    TargetGuard(Renderer &renderer, Texture const &target) noexcept;

    //! Ends the guard, putting the previous render target back.
    ~TargetGuard();

    TargetGuard(TargetGuard const &) = delete;

    //! Not allowed: a TargetGuard can be moved but not copied.
    TargetGuard &operator=(TargetGuard const &) = delete;

    //! Moves a guard.
    TargetGuard(TargetGuard &&other) noexcept;

    //! Move-assigns a guard.
    TargetGuard &operator=(TargetGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous render target back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;   // A borrowed copy of the Renderer; empty if not active.
    Texture previous_;    // The previous render target (a share); empty means the output.
    bool active_ = false; // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's draw color.
//!
//! The guard sets a new draw color when it is created and puts the previous one back when it is destroyed, so a block
//! of drawing code can use its own color without disturbing its caller's:
//!
//! @code{.cpp}
//! {
//!     Renderer::DrawColorGuard guard(renderer, 255, 0, 0, 255);
//!     renderer.drawRect(&selectionRect);
//! } // the previous draw color is back
//! @endcode
//!
//! The previous color is saved as floats, so a color set with setDrawColorFloat is put back exactly. The draw color
//! belongs to the renderer, not to a render target, so the guard may end while any target is current.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderDrawColorFloat, SDL_SetRenderDrawColorFloat
class Renderer::DrawColorGuard {
  public:
    DrawColorGuard() noexcept;

    //! Sets a new draw color from components from 0 to 255, and saves the previous one.
    DrawColorGuard(Renderer &renderer, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) noexcept;

    //! Sets a new draw color from components from 0 to 1, and saves the previous one.
    DrawColorGuard(Renderer &renderer, SDL_FColor const &color) noexcept;

    //! Ends the guard, putting the previous draw color back.
    ~DrawColorGuard();

    DrawColorGuard(DrawColorGuard const &) = delete;

    //! Not allowed: a DrawColorGuard can be moved but not copied.
    DrawColorGuard &operator=(DrawColorGuard const &) = delete;

    //! Moves a guard.
    DrawColorGuard(DrawColorGuard &&other) noexcept;

    //! Move-assigns a guard.
    DrawColorGuard &operator=(DrawColorGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous draw color back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;   // A borrowed copy of the Renderer; empty if not active.
    SDL_FColor saved_{};  // The draw color to restore.
    bool active_ = false; // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's draw blend mode.
//!
//! The guard sets a new draw blend mode when it is created and puts the previous one back when it is destroyed, so a
//! block of drawing code can blend its own way without disturbing its caller's:
//!
//! @code{.cpp}
//! {
//!     Renderer::DrawBlendModeGuard guard(renderer, BlendMode::BLEND);
//!     renderer.fillRect(&shadeRect);
//! } // the previous draw blend mode is back
//! @endcode
//!
//! The draw blend mode belongs to the renderer, not to a render target, so the guard may end while any target is
//! current.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderDrawBlendMode, SDL_SetRenderDrawBlendMode
class Renderer::DrawBlendModeGuard {
  public:
    DrawBlendModeGuard() noexcept;

    //! Sets a new draw blend mode and saves the previous one.
    DrawBlendModeGuard(Renderer &renderer, BlendMode blendMode) noexcept;

    //! Ends the guard, putting the previous draw blend mode back.
    ~DrawBlendModeGuard();

    DrawBlendModeGuard(DrawBlendModeGuard const &) = delete;

    //! Not allowed: a DrawBlendModeGuard can be moved but not copied.
    DrawBlendModeGuard &operator=(DrawBlendModeGuard const &) = delete;

    //! Moves a guard.
    DrawBlendModeGuard(DrawBlendModeGuard &&other) noexcept;

    //! Move-assigns a guard.
    DrawBlendModeGuard &operator=(DrawBlendModeGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous draw blend mode back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;                 // A borrowed copy of the Renderer; empty if not active.
    BlendMode saved_ = BlendMode::NONE; // The draw blend mode to restore.
    bool active_ = false;               // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's viewport.
//!
//! The guard sets a new viewport when it is created and puts the previous one back when it is destroyed, so a block
//! of drawing code can use its own viewport without disturbing its caller's:
//!
//! @code{.cpp}
//! {
//!     Renderer::ViewportGuard guard(renderer, &panelRect);
//!     drawPanel(renderer);
//! } // the previous viewport is back
//! @endcode
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Each render target has its own viewport, so the guard must end while the target that was current when
//!             it was made is current again. To change both, make the TargetGuard first.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderViewport, SDL_SetRenderViewport
class Renderer::ViewportGuard {
  public:
    ViewportGuard() noexcept;

    //! Sets a new viewport and saves the previous one.
    ViewportGuard(Renderer &renderer, SDL_Rect const *rect) noexcept;

    //! Ends the guard, putting the previous viewport back.
    ~ViewportGuard();

    ViewportGuard(ViewportGuard const &) = delete;

    //! Not allowed: a ViewportGuard can be moved but not copied.
    ViewportGuard &operator=(ViewportGuard const &) = delete;

    //! Moves a guard.
    ViewportGuard(ViewportGuard &&other) noexcept;

    //! Move-assigns a guard.
    ViewportGuard &operator=(ViewportGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous viewport back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;   // A borrowed copy of the Renderer; empty if not active.
    SDL_Rect saved_{};    // The viewport to restore.
    bool wasSet_ = false; // True if a viewport was set when the guard was made.
    bool active_ = false; // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's clip rectangle.
//!
//! The guard sets a new clip rectangle when it is created and puts the previous one back when it is destroyed, so a
//! block of drawing code can clip its own way without disturbing its caller's clipping:
//!
//! @code{.cpp}
//! {
//!     Renderer::ClipRectGuard guard(renderer, &listRect);
//!     drawList(renderer);
//! } // the previous clip rectangle is back
//! @endcode
//!
//! If clipping was disabled when the guard was made, the guard disables it again when it ends.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Each render target has its own clip rectangle, so the guard must end while the target that was current
//!             when it was made is current again. To change both, make the TargetGuard first.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderClipRect, SDL_SetRenderClipRect
class Renderer::ClipRectGuard {
  public:
    ClipRectGuard() noexcept;

    //! Sets a new clip rectangle and saves the previous one.
    ClipRectGuard(Renderer &renderer, SDL_Rect const *rect) noexcept;

    //! Ends the guard, putting the previous clip rectangle back.
    ~ClipRectGuard();

    ClipRectGuard(ClipRectGuard const &) = delete;

    //! Not allowed: a ClipRectGuard can be moved but not copied.
    ClipRectGuard &operator=(ClipRectGuard const &) = delete;

    //! Moves a guard.
    ClipRectGuard(ClipRectGuard &&other) noexcept;

    //! Move-assigns a guard.
    ClipRectGuard &operator=(ClipRectGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous clip rectangle back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;       // A borrowed copy of the Renderer; empty if not active.
    SDL_Rect saved_{};        // The clip rect to restore.
    bool wasEnabled_ = false; // True if clipping was enabled when the guard was made.
    bool active_ = false;     // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's scale.
//!
//! The guard sets a new scale when it is created and puts the previous one back when it is destroyed, so a block of
//! drawing code can use its own scale without disturbing its caller's:
//!
//! @code{.cpp}
//! {
//!     Renderer::ScaleGuard guard(renderer, 2.0f, 2.0f);
//!     renderer.drawDebugText(8.0f, 8.0f, "PAUSED");
//! } // the previous scale is back
//! @endcode
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Each render target has its own scale, so the guard must end while the target that was current when it
//!             was made is current again. To change both, make the TargetGuard first.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderScale, SDL_SetRenderScale
class Renderer::ScaleGuard {
  public:
    ScaleGuard() noexcept;

    //! Sets a new scale and saves the previous one.
    ScaleGuard(Renderer &renderer, float scaleX, float scaleY) noexcept;

    //! Ends the guard, putting the previous scale back.
    ~ScaleGuard();

    ScaleGuard(ScaleGuard const &) = delete;

    //! Not allowed: a ScaleGuard can be moved but not copied.
    ScaleGuard &operator=(ScaleGuard const &) = delete;

    //! Moves a guard.
    ScaleGuard(ScaleGuard &&other) noexcept;

    //! Move-assigns a guard.
    ScaleGuard &operator=(ScaleGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous scale back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;   // A borrowed copy of the Renderer; empty if not active.
    float savedX_ = 1.0f; // The horizontal scale to restore.
    float savedY_ = 1.0f; // The vertical scale to restore.
    bool active_ = false; // True if the constructor saved the state and set a new value.
};

//! A scoped change of a renderer's color scale.
//!
//! The guard sets a new color scale when it is created and puts the previous one back when it is destroyed, so a block
//! of drawing code can use its own brightness without disturbing its caller's:
//!
//! @code{.cpp}
//! {
//!     Renderer::ColorScaleGuard guard(renderer, 2.0f);
//!     renderer.drawTexture(sun, nullptr, &sunRect);
//! } // the previous color scale is back
//! @endcode
//!
//! The color scale belongs to the renderer, not to a render target, so the guard may end while any target is current.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. A guard whose renderer has been destroyed does nothing when it ends. The Renderer may be moved while a
//! guard exists. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards of one kind must end in the reverse of the order they were made.
//! @warning    Use the guard on the main thread.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetRenderColorScale, SDL_SetRenderColorScale
class Renderer::ColorScaleGuard {
  public:
    ColorScaleGuard() noexcept;

    //! Sets a new color scale and saves the previous one.
    ColorScaleGuard(Renderer &renderer, float scale) noexcept;

    //! Ends the guard, putting the previous color scale back.
    ~ColorScaleGuard();

    ColorScaleGuard(ColorScaleGuard const &) = delete;

    //! Not allowed: a ColorScaleGuard can be moved but not copied.
    ColorScaleGuard &operator=(ColorScaleGuard const &) = delete;

    //! Moves a guard.
    ColorScaleGuard(ColorScaleGuard &&other) noexcept;

    //! Move-assigns a guard.
    ColorScaleGuard &operator=(ColorScaleGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now, putting the previous color scale back.
    void reset() noexcept;

  private:
    // Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_;   // A borrowed copy of the Renderer; empty if not active.
    float saved_ = 1.0f;  // The color scale to restore.
    bool active_ = false; // True if the constructor saved the state and set a new value.
};

} // namespace Sdlx
