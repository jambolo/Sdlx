#pragma once

#include "Event.h"
#include "GPUDevice.h"
#include "GPURenderState.h"
#include "Properties.h"
#include "Surface.h"
#include "Texture.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

namespace detail
{
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A wrapper for an SDL_Renderer.
//!
//! A Renderer is one of three kinds: empty (it refers to no renderer), owner (it destroys its renderer with
//! SDL_DestroyRenderer when it is destroyed or given a different renderer) or borrowed (see borrow; it observes a
//! renderer it never destroys and holds nothing). A default-constructed or moved-from Renderer is empty.
//!
//! Every Renderer reads as empty (get returns nullptr) once SDL destroys the renderer by any path: with its window
//! (directly or through a parent window), when the video subsystem quits, or at SDL_Quit. The window and its renderer
//! may be destroyed in either order.
//!
//! A renderer for a window holds the video subsystem; keep a Subsystem or Session at application scope. A renderer
//! without a window (a software renderer, or an offscreen GPU renderer) takes no video hold and works with video
//! uninitialized. A software renderer keeps its Surface alive. A GPU renderer keeps a copy of the GPUDevice it was
//! given.
//!
//! Destroying a renderer destroys all of its textures, after which every Texture of it reads as empty.
//!
//! When a Renderer destroys its renderer (destructor, reset or move assignment), the GPURenderStates created from it
//! are destroyed first and then read as empty. release leaves them alone.
//!
//! An SDL_Renderer has no reference count, so a Renderer can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_Renderer *. Call get to pass the renderer to an SDL function, or
//! release to give up ownership of it.
//!
//! Drawing is queued, and the queue is carried out when the renderer needs it to be, at the latest by present. Call
//! flush to carry it out sooner, for example before using the graphics API directly.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_DestroyRenderer on get of an owned renderer) is not
//!             detected.
//! @warning    Create, use and destroy Renderers only on the main thread, as SDL requires.

class Renderer
{
  public:
    //! Creates a renderer that draws to a window (wraps SDL_CreateRenderer).
    explicit Renderer(Window const &window, char const *name = nullptr);

    //! Creates a software renderer that draws to a surface (wraps SDL_CreateSoftwareRenderer).
    explicit Renderer(Surface const &surface);

    //! Creates a renderer with properties (wraps SDL_CreateRendererWithProperties).
    explicit Renderer(Properties const &props);

    //! Creates a GPU renderer, one that uses the "gpu" render driver (wraps SDL_CreateGPURenderer).
    Renderer(GPUDevice const &device, Window const &window);

    //! Takes ownership of a renderer.
    explicit Renderer(SDL_Renderer *renderer = nullptr) noexcept;

    //! Returns a Renderer that observes a renderer without owning it.
    [[nodiscard]] static Renderer borrow(SDL_Renderer *renderer) noexcept;

    //! Returns a borrowed Renderer for the window's renderer (wraps SDL_GetRenderer).
    //!
    //! It is empty if the window has no renderer or is empty. It never destroys the renderer, holds nothing, and reads
    //! as empty once the renderer is destroyed.
    //!
    //! @param	window	The window
    //! @return A borrowed Renderer for the window's renderer.
    [[nodiscard]] static Renderer fromWindow(Window const &window) noexcept { return Renderer::borrow(SDL_GetRenderer(window.get())); }

    //! Destroys the renderer if this Renderer owns it.
    ~Renderer();

    //! Not allowed: an SDL_Renderer has no reference count, so it has one owner.
    Renderer(Renderer const &) = delete;

    //! Not allowed: an SDL_Renderer has no reference count, so it has one owner.
    Renderer &operator=(Renderer const &) = delete;

    //! Moves a Renderer, transferring its renderer.
    Renderer(Renderer &&other) noexcept;

    //! Move-assigns a Renderer, transferring its renderer.
    Renderer &operator=(Renderer &&other) noexcept;

    //! Returns the renderer, or nullptr if the Renderer is empty or SDL destroyed the renderer.
    SDL_Renderer *get() const noexcept;

    //! Returns true if this Renderer is an owner of a live renderer.
    //!
    //! @return true if this Renderer owns a live renderer. It is false for an empty, borrowed, dead or stale
    //!         Renderer.
    bool owns() const noexcept
    {
        return owner_ && get() != nullptr;
    }

    //! Releases ownership of the SDL_Renderer and returns it, or nullptr if there is none.
    SDL_Renderer *release() noexcept;

    //! Gains ownership of a new SDL_Renderer, destroying the old one if there is one.
    void reset(SDL_Renderer *renderer = nullptr) noexcept;

    //! Exchanges the renderers of two Renderers.
    void swap(Renderer &other) noexcept;

    //! Exchanges the renderers of two Renderers.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Renderers to exchange
    friend void swap(Renderer &a, Renderer &b) noexcept
    {
        a.swap(b);
    }

    //! Returns true if the Renderer refers to a live renderer.
    //!
    //! @return true if the Renderer refers to a live renderer.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Creates a window and a renderer for it (wraps SDL_CreateWindowAndRenderer).
    static bool createWithWindow(char const *title, int width, int height, SDL_WindowFlags flags, Window &window,
                                 Renderer &renderer);

    //! @name Drivers
    //! These wrap the SDL functions that tell which rendering drivers are built in, before a renderer is created.
    //! @{

    //! Returns the number of rendering drivers built into SDL, including "software" (wraps SDL_GetNumRenderDrivers).
    //!
    //! @return The number of rendering drivers built into SDL, including "software".
    static int getNumDrivers() noexcept { return SDL_GetNumRenderDrivers(); }

    //! Returns the name of a rendering driver built into SDL, such as "software", or nullptr if the index is out of
    //! range (wraps SDL_GetRenderDriver).
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
    //! @return The name of a rendering driver built into SDL, such as "software", or nullptr if the index is out of
    //!         range.
    static char const *getDriverName(int index) noexcept { return SDL_GetRenderDriver(index); }

    //! @}

    //! @name Textures
    //! These create textures that belong to this renderer. Each returns a Texture that owns nothing on failure (for
    //! example, when this Renderer owns nothing); call SDL_GetError for the reason.
    //! @{

    //! Creates a texture (see the matching Texture constructor).
    //!
    //! @param	format			The pixel format
    //! @param	access			How the texture will be changed (an SDL_TextureAccess value)
    //! @param	width,height	The size of the texture, in pixels
    //! @return The new Texture.
    [[nodiscard]] Texture createTexture(SDL_PixelFormat format, SDL_TextureAccess access, int width, int height) const
    {
        return Texture(*this, format, access, width, height);
    }

    //! Creates a static texture with a copy of a surface's pixels (see the matching Texture constructor).
    //!
    //! @param	surface		The surface to copy
    //! @return The new Texture.
    [[nodiscard]] Texture createTexture(Surface const &surface) const
    {
        return Texture(*this, surface);
    }

    //! Creates a texture with properties (wraps SDL_CreateTextureWithProperties).
    //!
    //! @param	props	The properties of the texture
    //! @return The new Texture.
    [[nodiscard]] Texture createTexture(Properties const &props) const
    {
        return Texture(*this, props);
    }

    //! @}

    //! @name Custom shaders
    //! These work only with a GPU renderer (see the GPUDevice constructor). A function that returns bool returns
    //! false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the GPU device the renderer draws with (wraps SDL_GetGPURendererDevice).
    GPUDevice getGPUDevice() const;

    //! Creates a GPU render state for this renderer (see the matching GPURenderState constructor).
    //!
    //! The result is tracked by this renderer.
    //!
    //! @param	info	The description of the state
    //! @return The new GPURenderState.
    [[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const
    {
        return GPURenderState(*this, info);
    }

    //! Sets the custom GPU render state used by the drawing that follows (wraps SDL_SetGPURenderState).
    bool setGPURenderState(GPURenderState const &state);

    //! @}

    //! @name Renderer values
    //! These wrap the SDL_Renderer get and set functions. A function that returns bool returns false on failure (for
    //! example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the rendering driver, or nullptr on failure (wraps SDL_GetRendererName).
    //!
    //! @return The name of the rendering driver, or nullptr on failure.
    char const *getName() const
    {
        return SDL_GetRendererName(get());
    }

    //! Returns the renderer's properties as a borrowed `Properties` (it never destroys them; they are destroyed with
    //! the renderer), or an empty `Properties` if there is no renderer (wraps SDL_GetRendererProperties).
    //!
    //! @return The renderer's properties as a borrowed `Properties` (it never destroys them; they are destroyed with
    //!         the renderer), or an empty `Properties` if there is no renderer.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Properties props = renderer.getProperties();
    //! int maxTextureSize = static_cast<int>(props.getNumber(SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER));
    //! (void)maxTextureSize;
    //! @endcode
    Properties getProperties() const
    {
        return Properties::borrow(SDL_GetRendererProperties(get()));
    }

    //! Returns the window the renderer draws to as a borrowed Window, which never destroys the window (wraps
    //! SDL_GetRenderWindow).
    //!
    //! It is empty for a renderer without a window, and once SDL destroys the window.
    //!
    //! @return The window the renderer draws to as a borrowed Window, which never destroys the window.
    Window getWindow() const
    {
        return Window::borrow(SDL_GetRenderWindow(get()));
    }

    //! Gets the size of the output (the window or surface), in pixels (wraps SDL_GetRenderOutputSize).
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getOutputSize(int &width, int &height) const
    {
        return SDL_GetRenderOutputSize(get(), &width, &height);
    }

    //! Gets the size of the current output (the render target, if one is set), in pixels (wraps
    //! SDL_GetCurrentRenderOutputSize).
    //!
    //! @param	width,height	Receive the size
    //! @return false on failure; call SDL_GetError for the reason.
    bool getCurrentOutputSize(int &width, int &height) const
    {
        return SDL_GetCurrentRenderOutputSize(get(), &width, &height);
    }

    //! Sets the texture to draw to (wraps SDL_SetRenderTarget).
    //!
    //! @param	target	A texture created with SDL_TEXTUREACCESS_TARGET, or a Texture that owns nothing to draw to the
    //!					output again
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   SDL resets the target if the texture is destroyed. The texture should stay alive while it is the target.
    bool setTarget(Texture const &target)
    {
        return SDL_SetRenderTarget(get(), target.get());
    }

    //! Returns the texture being drawn to (wraps SDL_GetRenderTarget).
    //!
    //! The result shares the target texture (it holds its own reference). It is empty when drawing to the output, or
    //! for an empty or dead Renderer, and reads as empty once the renderer is destroyed.
    //!
    //! @return The texture being drawn to.
    Texture getTarget() const
    {
        return Texture::share(SDL_GetRenderTarget(get()));
    }

    //! Sets a resolution to draw at that doesn't depend on the output's size, and how to fit it to the output (wraps
    //! SDL_SetRenderLogicalPresentation).
    //!
    //! @param	width,height	The logical size
    //! @param	mode			How to fit the logical size to the output, or SDL_LOGICAL_PRESENTATION_DISABLED
    //! @return false on failure; call SDL_GetError for the reason.
    bool setLogicalPresentation(int width, int height, SDL_RendererLogicalPresentation mode)
    {
        return SDL_SetRenderLogicalPresentation(get(), width, height, mode);
    }

    //! Gets the logical size and how it is fitted to the output (wraps SDL_GetRenderLogicalPresentation).
    //!
    //! @param	width,height	Receive the logical size
    //! @param	mode			Receives how the logical size is fitted to the output
    //! @return false on failure; call SDL_GetError for the reason.
    bool getLogicalPresentation(int &width, int &height, SDL_RendererLogicalPresentation &mode) const
    {
        return SDL_GetRenderLogicalPresentation(get(), &width, &height, &mode);
    }

    //! Gets the rectangle of the output that the logical size is fitted to
    //! (wraps SDL_GetRenderLogicalPresentationRect).
    //!
    //! @param	rect	Receives the rectangle, in pixels
    //! @return false on failure; call SDL_GetError for the reason.
    bool getLogicalPresentationRect(SDL_FRect &rect) const
    {
        return SDL_GetRenderLogicalPresentationRect(get(), &rect);
    }

    //! Converts a point in the window to a point in drawing coordinates (wraps SDL_RenderCoordinatesFromWindow).
    //!
    //! @param	windowX,windowY		The point in the window
    //! @param	x,y					Receive the point in drawing coordinates
    //! @return false on failure; call SDL_GetError for the reason.
    bool coordinatesFromWindow(float windowX, float windowY, float &x, float &y) const
    {
        return SDL_RenderCoordinatesFromWindow(get(), windowX, windowY, &x, &y);
    }

    //! Converts a point in drawing coordinates to a point in the window (wraps SDL_RenderCoordinatesToWindow).
    //!
    //! @param	x,y					The point in drawing coordinates
    //! @param	windowX,windowY		Receive the point in the window
    //! @return false on failure; call SDL_GetError for the reason.
    bool coordinatesToWindow(float x, float y, float &windowX, float &windowY) const
    {
        return SDL_RenderCoordinatesToWindow(get(), x, y, &windowX, &windowY);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates (wraps
    //! SDL_ConvertEventToRenderCoordinates).
    //!
    //! @param	event	The event to convert
    //! @return false on failure; call SDL_GetError for the reason.
    bool convertEventToRenderCoordinates(SDL_Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(get(), &event);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates (wraps
    //! SDL_ConvertEventToRenderCoordinates).
    //!
    //! @param	event	The event to convert
    //! @return false on failure; call SDL_GetError for the reason.
    bool convertEventToRenderCoordinates(Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(get(), event.get());
    }

    //! Sets the area of the target to draw to (wraps SDL_SetRenderViewport).
    //!
    //! @param	rect	The area, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool setViewport(SDL_Rect const *rect)
    {
        return SDL_SetRenderViewport(get(), rect);
    }

    //! Gets the area of the target to draw to (wraps SDL_GetRenderViewport).
    //!
    //! @param	rect	Receives the area
    //! @return false on failure; call SDL_GetError for the reason.
    bool getViewport(SDL_Rect &rect) const
    {
        return SDL_GetRenderViewport(get(), &rect);
    }

    //! Returns true if a viewport was set, rather than being the whole target (wraps SDL_RenderViewportSet).
    //!
    //! @return true if a viewport was set, rather than being the whole target.
    bool isViewportSet() const
    {
        return SDL_RenderViewportSet(get());
    }

    //! Gets the area of the output that is safe for interactive content, away from notches and rounded corners (wraps
    //! SDL_GetRenderSafeArea).
    //!
    //! @param	rect	Receives the safe area
    //! @return false on failure; call SDL_GetError for the reason.
    bool getSafeArea(SDL_Rect &rect) const
    {
        return SDL_GetRenderSafeArea(get(), &rect);
    }

    //! Sets the clip rectangle, relative to the viewport (wraps SDL_SetRenderClipRect).
    //!
    //! @param	rect	The clip rectangle, or nullptr to disable clipping
    //! @return false on failure; call SDL_GetError for the reason.
    bool setClipRect(SDL_Rect const *rect)
    {
        return SDL_SetRenderClipRect(get(), rect);
    }

    //! Gets the clip rectangle (wraps SDL_GetRenderClipRect).
    //!
    //! @param	rect	Receives the clip rectangle, or an empty rectangle if clipping is disabled
    //! @return false on failure; call SDL_GetError for the reason.
    bool getClipRect(SDL_Rect &rect) const
    {
        return SDL_GetRenderClipRect(get(), &rect);
    }

    //! Returns true if clipping is enabled (wraps SDL_RenderClipEnabled).
    //!
    //! @return true if clipping is enabled.
    bool isClipEnabled() const
    {
        return SDL_RenderClipEnabled(get());
    }

    //! Sets the scale applied to drawing coordinates (wraps SDL_SetRenderScale).
    //!
    //! @param	scaleX,scaleY	The horizontal and vertical scales
    //! @return false on failure; call SDL_GetError for the reason.
    bool setScale(float scaleX, float scaleY)
    {
        return SDL_SetRenderScale(get(), scaleX, scaleY);
    }

    //! Gets the scale applied to drawing coordinates (wraps SDL_GetRenderScale).
    //!
    //! @param	scaleX,scaleY	Receive the horizontal and vertical scales
    //! @return false on failure; call SDL_GetError for the reason.
    bool getScale(float &scaleX, float &scaleY) const
    {
        return SDL_GetRenderScale(get(), &scaleX, &scaleY);
    }

    //! Sets the color used to clear and to draw points, lines and rectangles (wraps SDL_SetRenderDrawColor).
    //!
    //! @param	r,g,b,a		The color components
    //! @return false on failure; call SDL_GetError for the reason.
    bool setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        return SDL_SetRenderDrawColor(get(), r, g, b, a);
    }

    //! Sets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1 (wraps
    //! SDL_SetRenderDrawColorFloat).
    //!
    //! @param	r,g,b,a		The color components
    //! @return false on failure; call SDL_GetError for the reason.
    bool setDrawColorFloat(float r, float g, float b, float a)
    {
        return SDL_SetRenderDrawColorFloat(get(), r, g, b, a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles (wraps SDL_GetRenderDrawColor).
    //!
    //! @param	r,g,b,a		Receive the color components
    //! @return false on failure; call SDL_GetError for the reason.
    bool getDrawColor(Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const
    {
        return SDL_GetRenderDrawColor(get(), &r, &g, &b, &a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1 (wraps
    //! SDL_GetRenderDrawColorFloat).
    //!
    //! @param	r,g,b,a		Receive the color components
    //! @return false on failure; call SDL_GetError for the reason.
    bool getDrawColorFloat(float &r, float &g, float &b, float &a) const
    {
        return SDL_GetRenderDrawColorFloat(get(), &r, &g, &b, &a);
    }

    //! Sets the scale applied to every color drawn, for HDR (wraps SDL_SetRenderColorScale).
    //!
    //! @param	scale	The color scale
    //! @return false on failure; call SDL_GetError for the reason.
    bool setColorScale(float scale)
    {
        return SDL_SetRenderColorScale(get(), scale);
    }

    //! Gets the scale applied to every color drawn (wraps SDL_GetRenderColorScale).
    //!
    //! @param	scale	Receives the color scale
    //! @return false on failure; call SDL_GetError for the reason.
    bool getColorScale(float &scale) const
    {
        return SDL_GetRenderColorScale(get(), &scale);
    }

    //! Sets the blend mode used to draw points, lines and rectangles (wraps SDL_SetRenderDrawBlendMode).
    //!
    //! @param	blendMode	The blend mode
    //! @return false on failure; call SDL_GetError for the reason.
    bool setDrawBlendMode(SDL_BlendMode blendMode)
    {
        return SDL_SetRenderDrawBlendMode(get(), blendMode);
    }

    //! Gets the blend mode used to draw points, lines and rectangles (wraps SDL_GetRenderDrawBlendMode).
    //!
    //! @param	blendMode	Receives the blend mode
    //! @return false on failure; call SDL_GetError for the reason.
    bool getDrawBlendMode(SDL_BlendMode &blendMode) const
    {
        return SDL_GetRenderDrawBlendMode(get(), &blendMode);
    }

    //! Sets how texture coordinates outside 0 to 1 are handled in drawGeometry (wraps SDL_SetRenderTextureAddressMode).
    //!
    //! @param	uMode,vMode		The horizontal and vertical address modes
    //! @return false on failure; call SDL_GetError for the reason.
    bool setTextureAddressMode(SDL_TextureAddressMode uMode, SDL_TextureAddressMode vMode)
    {
        return SDL_SetRenderTextureAddressMode(get(), uMode, vMode);
    }

    //! Gets how texture coordinates outside 0 to 1 are handled in drawGeometry (wraps SDL_GetRenderTextureAddressMode).
    //!
    //! @param	uMode,vMode		Receive the horizontal and vertical address modes
    //! @return false on failure; call SDL_GetError for the reason.
    bool getTextureAddressMode(SDL_TextureAddressMode &uMode, SDL_TextureAddressMode &vMode) const
    {
        return SDL_GetRenderTextureAddressMode(get(), &uMode, &vMode);
    }

    //! Sets the scale mode of textures created after this call (wraps SDL_SetDefaultTextureScaleMode).
    //!
    //! @param	scaleMode	The scale mode
    //! @return false on failure; call SDL_GetError for the reason.
    bool setDefaultTextureScaleMode(SDL_ScaleMode scaleMode)
    {
        return SDL_SetDefaultTextureScaleMode(get(), scaleMode);
    }

    //! Gets the scale mode of new textures (wraps SDL_GetDefaultTextureScaleMode).
    //!
    //! @param	scaleMode	Receives the scale mode
    //! @return false on failure; call SDL_GetError for the reason.
    bool getDefaultTextureScaleMode(SDL_ScaleMode &scaleMode) const
    {
        return SDL_GetDefaultTextureScaleMode(get(), &scaleMode);
    }

    //! Sets the vertical sync of present (wraps SDL_SetRenderVSync).
    //!
    //! @param	vsync	The number of vertical refreshes per present (1 to sync with every refresh),
    //!					SDL_RENDERER_VSYNC_DISABLED, or SDL_RENDERER_VSYNC_ADAPTIVE
    //! @return false on failure; call SDL_GetError for the reason.
    bool setVSync(int vsync)
    {
        return SDL_SetRenderVSync(get(), vsync);
    }

    //! Gets the vertical sync of present (wraps SDL_GetRenderVSync).
    //!
    //! @param	vsync	Receives the vertical sync (see setVSync)
    //! @return false on failure; call SDL_GetError for the reason.
    bool getVSync(int &vsync) const
    {
        return SDL_GetRenderVSync(get(), &vsync);
    }

    //! Returns the CAMetalLayer of a Metal renderer, as a `void *` (wraps SDL_GetRenderMetalLayer).
    //!
    //! It flushes pending drawing first.
    //!
    //! @return The CAMetalLayer, or nullptr if this isn't a Metal renderer (no error is set) or if no renderer is
    //!         owned.
    void *getMetalLayer() { return SDL_GetRenderMetalLayer(get()); }

    //! Returns the id<MTLRenderCommandEncoder> of a Metal renderer, as a `void *` (wraps
    //! SDL_GetRenderMetalCommandEncoder).
    //!
    //! It flushes pending drawing first.
    //!
    //! @return The command encoder, or nullptr if this isn't a Metal renderer (no error is set), if no
    //!         renderer is owned, or when Metal gives no drawable.
    void *getMetalCommandEncoder() { return SDL_GetRenderMetalCommandEncoder(get()); }

    //! Adds Vulkan semaphores for this frame's rendering (wraps SDL_AddVulkanRenderSemaphores).
    //!
    //! It returns false with `That operation is not supported` if this isn't a Vulkan renderer.
    //!
    //! @param	waitStageMask		The VkPipelineStageFlags of the wait
    //! @param	waitSemaphore		A VkSemaphore (as Sint64) to wait on before rendering
    //! @param	signalSemaphore		A VkSemaphore (as Sint64) to signal after rendering
    //! @return false on failure; call SDL_GetError for the reason.
    //! @warning    This is not safe to call from two threads at once.
    bool addVulkanSemaphores(Uint32 waitStageMask, Sint64 waitSemaphore, Sint64 signalSemaphore) { return SDL_AddVulkanRenderSemaphores(get(), waitStageMask, waitSemaphore, signalSemaphore); }

    //! @}

    //! @name Drawing
    //! These wrap the SDL drawing functions. They draw to the current target, within the viewport and the clip
    //! rectangle. They return false on failure (for example, when no renderer is owned); call SDL_GetError for the
    //! reason. Points, lines and rectangles use the draw color and draw blend mode. Textures use their own color and
    //! alpha modulation and blend mode.
    //! @{

    //! Fills the whole target with the draw color, ignoring the viewport and clip rectangle (wraps SDL_RenderClear).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    bool clear()
    {
        return SDL_RenderClear(get());
    }

    //! Draws a point (wraps SDL_RenderPoint).
    //!
    //! @param	x,y		The location of the point
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawPoint(float x, float y)
    {
        return SDL_RenderPoint(get(), x, y);
    }

    //! Draws points (wraps SDL_RenderPoints).
    //!
    //! @param	points	The points
    //! @param	count	The number of points
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawPoints(SDL_FPoint const *points, int count)
    {
        return SDL_RenderPoints(get(), points, count);
    }

    //! Draws a line, including both end points (wraps SDL_RenderLine).
    //!
    //! @param	x1,y1	The start of the line
    //! @param	x2,y2	The end of the line
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawLine(float x1, float y1, float x2, float y2)
    {
        return SDL_RenderLine(get(), x1, y1, x2, y2);
    }

    //! Draws connected lines (wraps SDL_RenderLines).
    //!
    //! @param	points	The points along the lines
    //! @param	count	The number of points
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawLines(SDL_FPoint const *points, int count)
    {
        return SDL_RenderLines(get(), points, count);
    }

    //! Draws the outline of a rectangle (wraps SDL_RenderRect).
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawRect(SDL_FRect const *rect)
    {
        return SDL_RenderRect(get(), rect);
    }

    //! Draws the outlines of rectangles (wraps SDL_RenderRects).
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawRects(SDL_FRect const *rects, int count)
    {
        return SDL_RenderRects(get(), rects, count);
    }

    //! Fills a rectangle (wraps SDL_RenderFillRect).
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool fillRect(SDL_FRect const *rect)
    {
        return SDL_RenderFillRect(get(), rect);
    }

    //! Fills rectangles (wraps SDL_RenderFillRects).
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    //! @return false on failure; call SDL_GetError for the reason.
    bool fillRects(SDL_FRect const *rects, int count)
    {
        return SDL_RenderFillRects(get(), rects, count);
    }

    //! Draws a rectangle of a texture, scaled to fit a rectangle of the target (wraps SDL_RenderTexture).
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	dstRect		The rectangle of the target, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTexture(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect)
    {
        return SDL_RenderTexture(get(), texture.get(), srcRect, dstRect);
    }

    //! Draws a rectangle of a texture, scaled to fit a rectangle of the target, rotated and flipped (wraps
    //! SDL_RenderTextureRotated).
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	dstRect		The rectangle of the target, or nullptr for the whole target
    //! @param	angle		The clockwise rotation, in degrees
    //! @param	center		The point to rotate around, relative to dstRect, or nullptr for its center
    //! @param	flip		How to flip the texture
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTextureRotated(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect, double angle,
                            SDL_FPoint const *center, SDL_FlipMode flip)
    {
        return SDL_RenderTextureRotated(get(), texture.get(), srcRect, dstRect, angle, center, flip);
    }

    //! Draws a rectangle of a texture to a parallelogram of the target (wraps SDL_RenderTextureAffine).
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	origin		Where the top-left corner goes, or nullptr for the top-left of the target
    //! @param	right		Where the top-right corner goes, or nullptr for the top-right of the target
    //! @param	down		Where the bottom-left corner goes, or nullptr for the bottom-left of the target
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTextureAffine(Texture const &texture, SDL_FRect const *srcRect, SDL_FPoint const *origin,
                           SDL_FPoint const *right, SDL_FPoint const *down)
    {
        return SDL_RenderTextureAffine(get(), texture.get(), srcRect, origin, right, down);
    }

    //! Fills a rectangle of the target by repeating a rectangle of a texture (wraps SDL_RenderTextureTiled).
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole texture
    //! @param	scale		The scale applied to each tile (2 doubles its size)
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTextureTiled(Texture const &texture, SDL_FRect const *srcRect, float scale, SDL_FRect const *dstRect)
    {
        return SDL_RenderTextureTiled(get(), texture.get(), srcRect, scale, dstRect);
    }

    //! Draws a rectangle of a texture as a 9-grid into a rectangle of the target (wraps SDL_RenderTexture9Grid).
    //!
    //! The corners keep their size (times scale), the edges are stretched along their length, and the center is
    //! stretched to fill the rest.
    //!
    //! @param	texture			The texture, created by this renderer
    //! @param	srcRect			The rectangle to use as the 9-grid, or nullptr for the whole texture
    //! @param	leftWidth		The width of the left corners in srcRect
    //! @param	rightWidth		The width of the right corners in srcRect
    //! @param	topHeight		The height of the top corners in srcRect
    //! @param	bottomHeight	The height of the bottom corners in srcRect
    //! @param	scale			The scale applied to the corners, or 0 for no scaling
    //! @param	dstRect			The rectangle to fill, or nullptr for the whole target
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTexture9Grid(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                          float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect)
    {
        return SDL_RenderTexture9Grid(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight, bottomHeight,
                                      scale, dstRect);
    }

    //! Draws a rectangle of a texture as a 9-grid into a rectangle of the target, like drawTexture9Grid, but repeats
    //! the edges and center instead of stretching them (wraps SDL_RenderTexture9GridTiled).
    //!
    //! @param	texture			The texture, created by this renderer
    //! @param	srcRect			The rectangle to use as the 9-grid, or nullptr for the whole texture
    //! @param	leftWidth		The width of the left corners in srcRect
    //! @param	rightWidth		The width of the right corners in srcRect
    //! @param	topHeight		The height of the top corners in srcRect
    //! @param	bottomHeight	The height of the bottom corners in srcRect
    //! @param	scale			The scale applied to the corners, or 0 for no scaling
    //! @param	dstRect			The rectangle to fill, or nullptr for the whole target
    //! @param	tileScale		The scale applied to the repeated edges and center
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawTexture9GridTiled(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                               float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect,
                               float tileScale)
    {
        return SDL_RenderTexture9GridTiled(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight,
                                           bottomHeight, scale, dstRect, tileScale);
    }

    //! Draws triangles, optionally textured (wraps SDL_RenderGeometry).
    //!
    //! @param	texture			The texture, or a Texture that owns nothing for untextured triangles
    //! @param	vertices		The vertices
    //! @param	vertexCount		The number of vertices
    //! @param	indices			The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param	indexCount		The number of indices
    //! @return false on failure; call SDL_GetError for the reason.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(SDL_INIT_VIDEO);
    //! Window window("Triangle Example", 800, 600);
    //! Renderer renderer(window);
    //!
    //! SDL_Vertex const vertices[3] = {
    //!     {{400, 150}, {1.0f, 0.0f, 0.0f, 1.0f}, {0, 0}}, // center
    //!     {{200, 450}, {0.0f, 0.0f, 1.0f, 1.0f}, {0, 0}}, // left
    //!     {{600, 450}, {0.0f, 1.0f, 0.0f, 1.0f}, {0, 0}}, // right
    //! };
    //!
    //! bool quit = false;
    //! while (!quit)
    //! {
    //!     Event event;
    //!     while (event.poll())
    //!     {
    //!         quit = quit || event.type() == SDL_EVENT_QUIT;
    //!     }
    //!     renderer.setDrawColor(0, 0, 0, 255);
    //!     renderer.clear();
    //!     renderer.drawGeometry(Texture(), vertices, 3, nullptr, 0);
    //!     renderer.present();
    //! }
    //! @endcode
    bool drawGeometry(Texture const &texture, SDL_Vertex const *vertices, int vertexCount, int const *indices,
                      int indexCount)
    {
        return SDL_RenderGeometry(get(), texture.get(), vertices, vertexCount, indices, indexCount);
    }

    //! Draws triangles, optionally textured, from separate arrays of positions, colors and texture coordinates (wraps
    //! SDL_RenderGeometryRaw).
    //!
    //! @param	texture			The texture, or a Texture that owns nothing for untextured triangles
    //! @param	xy,xyStride		The positions (pairs of floats), and the distance in bytes between them
    //! @param	color,colorStride	The colors, and the distance in bytes between them
    //! @param	uv,uvStride		The texture coordinates (pairs of floats), and the distance in bytes between them
    //! @param	vertexCount		The number of vertices
    //! @param	indices			The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param	indexCount		The number of indices
    //! @param	indexSize		The size in bytes of each index: 1, 2 or 4
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawGeometryRaw(Texture const &texture, float const *xy, int xyStride, SDL_FColor const *color,
                         int colorStride, float const *uv, int uvStride, int vertexCount, void const *indices,
                         int indexCount, int indexSize)
    {
        return SDL_RenderGeometryRaw(get(), texture.get(), xy, xyStride, color, colorStride, uv, uvStride, vertexCount,
                                     indices, indexCount, indexSize);
    }

    //! Draws ASCII text with SDL's built-in 8x8 pixel font, in the draw color (wraps SDL_RenderDebugText).
    //!
    //! It is meant for debugging.
    //!
    //! @param	x,y		The location of the top-left corner of the text
    //! @param	text	The text, in UTF-8. Characters outside ASCII are drawn as a box.
    //! @return false on failure; call SDL_GetError for the reason.
    bool drawDebugText(float x, float y, char const *text)
    {
        return SDL_RenderDebugText(get(), x, y, text);
    }

    //! Formats text like printf and draws it like drawDebugText (wraps SDL_RenderDebugTextFormat).
    bool drawDebugTextFormat(float x, float y, SDL_PRINTF_FORMAT_STRING char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(4);

    //! @}

    //! @name Output
    //! These return false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Shows what was drawn since the last present (wraps SDL_RenderPresent).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    //! @note   The contents of the output are undefined after this. Clear before drawing the next frame.
    bool present()
    {
        return SDL_RenderPresent(get());
    }

    //! Carries out the queued drawing now (wraps SDL_FlushRenderer).
    bool flush();

    //! Returns a copy of pixels of the current target, or a Surface that owns nothing on failure (wraps
    //! SDL_RenderReadPixels).
    //!
    //! @param	rect	The rectangle to copy, relative to the viewport, or nullptr for the whole viewport
    //! @return A copy of pixels of the current target, or a Surface that owns nothing on failure.
    //! @note   This is slow. Call it before present, which leaves the output undefined.
    [[nodiscard]] Surface readPixels(SDL_Rect const *rect = nullptr) const
    {
        return Surface(SDL_RenderReadPixels(get(), rect));
    }

    //! @}

    //! @name State guards
    //! Each guard saves part of the renderer's state, sets a new value and restores the saved value when it ends.
    //! @{

    //! Saves the render target, sets a new one and restores the saved one when it ends. See the class definition below.
    class TargetGuard;

    //! Saves the draw color, sets a new one and restores the saved one when it ends. See the class definition below.
    class DrawColorGuard;

    //! Saves the draw blend mode, sets a new one and restores the saved one when it ends. See the class definition below.
    class DrawBlendModeGuard;

    //! Saves the viewport, sets a new one and restores the saved one when it ends. See the class definition below.
    class ViewportGuard;

    //! Saves the clip rect, sets a new one and restores the saved one when it ends. See the class definition below.
    class ClipRectGuard;

    //! Saves the render scale, sets a new one and restores the saved one when it ends. See the class definition below.
    class ScaleGuard;

    //! Saves the color scale, sets a new one and restores the saved one when it ends. See the class definition below.
    class ColorScaleGuard;

    //! @}

  private:
    Renderer(SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold,
             Surface surface, bool owner) noexcept;

    void adopt(SDL_Renderer *renderer, Surface const &surface) noexcept;
    void destroy() noexcept;

    SDL_Renderer *renderer_ = nullptr;           // The renderer; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; // The renderer's state block; nullptr if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner of a renderer with a window only: the video hold.
    Surface surface_;    // Owner of a renderer without a window only: the surface it draws to.
    GPUDevice device_; // The GPUDevice a GPU renderer was given (a copy); empty otherwise.
    bool owner_ = false; // True for an owner; false if empty or borrowed.
};

//! Saves the render target, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the current render target (a Texture share that keeps the previous target alive; empty means the
//! output) and sets a new one, restoring the saved target into whatever is current when the guard ends. Switching
//! targets does not lose the output's viewport, clip rect or scale: each target keeps its own, and a fresh texture
//! starts with a whole-target viewport, clipping off and a scale of 1.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::TargetGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    TargetGuard() noexcept;

    //! Saves the renderer's target and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	target	The new render target, which must be created with SDL_TEXTUREACCESS_TARGET by this renderer; an empty Texture means the output
    TargetGuard(Renderer &renderer, Texture const &target) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~TargetGuard();

    TargetGuard(TargetGuard const &) = delete;
    TargetGuard &operator=(TargetGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    TargetGuard(TargetGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    TargetGuard &operator=(TargetGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    Texture previous_; //!< The previous render target (a share); empty means the output.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the draw color, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the renderer's draw color exactly (as floats) and sets a new one. The draw color belongs to the
//! renderer, not to a render target. The saved color is restored into whatever is current when the guard ends.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::DrawColorGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    DrawColorGuard() noexcept;

    //! Saves the draw color and sets a new one from 8-bit values.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	r	The new red value, 0 to 255
    //! @param	g	The new green value, 0 to 255
    //! @param	b	The new blue value, 0 to 255
    //! @param	a	The new alpha value, 0 to 255
    DrawColorGuard(Renderer &renderer, Uint8 r, Uint8 g, Uint8 b, Uint8 a) noexcept;

    //! Saves the draw color and sets a new one from float values.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	color	The new draw color, as floats
    DrawColorGuard(Renderer &renderer, SDL_FColor const &color) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~DrawColorGuard();

    DrawColorGuard(DrawColorGuard const &) = delete;
    DrawColorGuard &operator=(DrawColorGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    DrawColorGuard(DrawColorGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    DrawColorGuard &operator=(DrawColorGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    SDL_FColor saved_{}; //!< The draw color to restore.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the draw blend mode, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the renderer's draw blend mode and sets a new one. The blend mode belongs to the renderer, not to
//! a render target. The saved mode is restored into whatever is current when the guard ends.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::DrawBlendModeGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    DrawBlendModeGuard() noexcept;

    //! Saves the draw blend mode and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	blendMode	The new blend mode; SDL_BLENDMODE_INVALID leaves the guard empty and SDL_GetError() says "Parameter 'blendMode' is invalid"
    DrawBlendModeGuard(Renderer &renderer, SDL_BlendMode blendMode) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~DrawBlendModeGuard();

    DrawBlendModeGuard(DrawBlendModeGuard const &) = delete;
    DrawBlendModeGuard &operator=(DrawBlendModeGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    DrawBlendModeGuard(DrawBlendModeGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    DrawBlendModeGuard &operator=(DrawBlendModeGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    SDL_BlendMode saved_ = SDL_BLENDMODE_NONE; //!< The draw blend mode to restore.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the viewport, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the viewport of the current render target and whether one was set, and sets a new one. When it
//! ends, it restores the saved viewport (or the whole-target default if none was set) into whatever is current.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Viewports are per render target: the output and every target texture keep their own, and
//!             SDL_SetRenderTarget switches to the new target's values and back. The guard must end while the same
//!             target is current as when it was made, so make a TargetGuard outside (before) it, never inside.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::ViewportGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    ViewportGuard() noexcept;

    //! Saves the viewport and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	rect	The new viewport; nullptr means the whole target
    ViewportGuard(Renderer &renderer, SDL_Rect const *rect) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~ViewportGuard();

    ViewportGuard(ViewportGuard const &) = delete;
    ViewportGuard &operator=(ViewportGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    ViewportGuard(ViewportGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    ViewportGuard &operator=(ViewportGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    SDL_Rect saved_{}; //!< The viewport to restore.
    bool wasSet_ = false; //!< True if a viewport was set when the guard was made.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the clip rect, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the clip rect of the current render target and whether clipping was enabled, and sets a new
//! one. When it ends, it restores the saved clip rect (or turns clipping off if it was off) into whatever is current.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Clip rects and clipping flags are per render target: the output and every target texture keep their own, and
//!             SDL_SetRenderTarget switches to the new target's values and back. The guard must end while the same
//!             target is current as when it was made, so make a TargetGuard outside (before) it, never inside.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::ClipRectGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    ClipRectGuard() noexcept;

    //! Saves the clip rect and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	rect	The new clip rect; nullptr means clipping off
    ClipRectGuard(Renderer &renderer, SDL_Rect const *rect) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~ClipRectGuard();

    ClipRectGuard(ClipRectGuard const &) = delete;
    ClipRectGuard &operator=(ClipRectGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    ClipRectGuard(ClipRectGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    ClipRectGuard &operator=(ClipRectGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    SDL_Rect saved_{}; //!< The clip rect to restore.
    bool wasEnabled_ = false; //!< True if clipping was enabled when the guard was made.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the render scale, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the render scale of the current render target and sets a new one. The saved scale is restored into
//! whatever is current when the guard ends.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Scales are per render target: the output and every target texture keep their own, and
//!             SDL_SetRenderTarget switches to the new target's values and back. The guard must end while the same
//!             target is current as when it was made, so make a TargetGuard outside (before) it, never inside.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::ScaleGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    ScaleGuard() noexcept;

    //! Saves the render scale and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	scaleX	The new horizontal scale
    //! @param	scaleY	The new vertical scale
    ScaleGuard(Renderer &renderer, float scaleX, float scaleY) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~ScaleGuard();

    ScaleGuard(ScaleGuard const &) = delete;
    ScaleGuard &operator=(ScaleGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    ScaleGuard(ScaleGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    ScaleGuard &operator=(ScaleGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    float savedX_ = 1.0f; //!< The horizontal scale to restore.
    float savedY_ = 1.0f; //!< The vertical scale to restore.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

//! Saves the color scale, sets a new one and restores the saved one when it ends.
//!
//! The guard saves the renderer's color scale and sets a new one. The color scale belongs to the renderer, not to a
//! render target. The saved scale is restored into whatever is current when the guard ends.
//!
//! The guard holds a borrowed Renderer, never a pointer to the wrapper, so the Renderer may be moved meanwhile. It
//! reads as false after its renderer is destroyed by any path (including SDL_Quit), and ending it then makes no SDL
//! call. Ending a guard never changes SDL_GetError(). If a constructor fails the guard is empty and SDL_GetError()
//! says why.
//!
//! @warning    Guards of one kind must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @warning    Create, use and end the guard on the main thread, as SDL requires for renderers.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Renderer::ColorScaleGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    ColorScaleGuard() noexcept;

    //! Saves the color scale and sets a new one.
    //!
    //! @param	renderer	The Renderer to change. If it is empty or its renderer is gone, the guard is empty and SDL_GetError() says "Parameter 'renderer' is invalid".
    //! @param	scale	The new color scale
    ColorScaleGuard(Renderer &renderer, float scale) noexcept;

    //! Restores the saved value, if the guard is active and its renderer still exists.
    ~ColorScaleGuard();

    ColorScaleGuard(ColorScaleGuard const &) = delete;
    ColorScaleGuard &operator=(ColorScaleGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    ColorScaleGuard(ColorScaleGuard &&other) noexcept;

    //! Restores this guard's saved value, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return	This guard
    ColorScaleGuard &operator=(ColorScaleGuard &&other) noexcept;

    //! Returns true if the guard is active and its renderer still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved value now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved value if the guard is active and its renderer still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Renderer renderer_; //!< A borrowed copy of the Renderer; empty if not active.
    float saved_ = 1.0f; //!< The color scale to restore.
    bool active_ = false; //!< True if the constructor saved the state and set a new value.
};

} // namespace Sdlx
