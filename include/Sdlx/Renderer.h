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

//! A wrapper for an SDL_Renderer, in one of three kinds: empty (it refers to no renderer), owner (it destroys its
//! renderer with SDL_DestroyRenderer when it is destroyed or given a different renderer) or borrowed (see borrow; it
//! observes a renderer it never destroys and holds nothing). A default-constructed or moved-from Renderer is empty.
//!
//! Every Renderer observes its renderer, and reads as empty (get returns nullptr) once SDL destroys the renderer by
//! any path: with its window (directly or through a parent window), when the video subsystem quits, or at SDL_Quit.
//! The window and its renderer may be destroyed in either order. Once the window is destroyed the Renderer is empty,
//! and its destructor (or reset or release) still frees what SDL left allocated.
//!
//! A renderer for a window holds the video subsystem; keep a Subsystem or Session at application scope. A renderer
//! without a window (a software renderer, or an offscreen GPU renderer) takes no video hold and works with video
//! uninitialized. A software renderer keeps its Surface alive. A GPU renderer keeps a copy of the GPUDevice it was
//! given.
//!
//! Destroying a renderer destroys all of its textures, after which every Texture of it reads as empty.
//!
//! Before Sdlx destroys the renderer (destructor, reset or move assignment), it destroys the renderer's tracked
//! GPURenderStates through its pre-destroy steps, and they then read as empty. release leaves them alone.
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
    //! Creates a renderer that draws to a window. On failure, the Renderer is empty; call SDL_GetError for the
    //! reason.
    //!
    //! @param	window	The window to draw to. It can have only one renderer.
    //! @param	name	The name of the rendering driver to use (see SDL_GetRenderDriver), or nullptr to let SDL
    //!					choose
    explicit Renderer(Window const &window, char const *name = nullptr);

    //! Creates a software renderer that draws to a surface, and keeps a copy of the Surface. On failure, the Renderer
    //! is empty; call SDL_GetError for the reason.
    //!
    //! @param	surface		The surface to draw to
    //! @warning    A borrowed Surface, such as a window's surface, is not kept alive.
    explicit Renderer(Surface const &surface);

    //! Creates a renderer with properties (see SDL_CreateRendererWithProperties). On failure, the Renderer is empty;
    //! call SDL_GetError for the reason.
    //!
    //! @param	props	The properties of the renderer
    //! @warning    A renderer given in the properties must be live (not destroyed, not created before an SDL_Quit).
    //!             Never use a software renderer that draws to a window's surface.
    //! @warning    A device given in the properties (SDL_PROP_RENDERER_CREATE_GPU_DEVICE_POINTER) is not kept alive;
    //!             use the GPUDevice constructor.
    explicit Renderer(Properties const &props);

    //! Creates a GPU renderer (one that uses the "gpu" render driver), which can use custom fragment shaders through
    //! GPURenderState. The Renderer keeps a copy of device, so the device lives as long as the renderer (also when the
    //! window is destroyed first). With a GPUDevice that owns nothing, SDL creates its own device and destroys it with
    //! the renderer. On failure, the Renderer is empty; call SDL_GetError for the reason.
    //!
    //! @param	device	The GPU device to draw with, or a GPUDevice that owns nothing to let SDL create one (see
    //!					getGPUDevice)
    //! @param	window	The window to draw to, or a Window that owns nothing for an offscreen renderer, which draws only
    //!					to render targets (see setTarget)
    Renderer(GPUDevice const &device, Window const &window);

    //! Takes ownership of a renderer. If it has a window, the Renderer holds the video subsystem; if it draws to a
    //! surface, the Renderer keeps a reference to the surface. It keeps no GPUDevice alive.
    //!
    //! @param	renderer	The renderer to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer. The renderer must be live (not destroyed,
    //!            not created before an SDL_Quit). Never adopt a software renderer that draws to a window's surface.
    explicit Renderer(SDL_Renderer *renderer = nullptr) noexcept;

    //! Returns a Renderer that observes a renderer without owning it. It never destroys the renderer and holds
    //! nothing, not even a GPUDevice.
    //!
    //! @param	renderer	The renderer to observe. It may be nullptr, which gives an empty Renderer.
    //! @warning   The renderer must be live (not destroyed, not created before an SDL_Quit).
    [[nodiscard]] static Renderer borrow(SDL_Renderer *renderer) noexcept;

    //! Returns a borrowed Renderer for the window's renderer. It is empty if the window has no renderer or is empty. It
    //! never destroys the renderer, holds nothing, and reads as empty once the renderer is destroyed.
    //!
    //! @param	window	The window
    [[nodiscard]] static Renderer fromWindow(Window const &window) noexcept { return Renderer::borrow(SDL_GetRenderer(window.get())); }

    //! Destructor.
    ~Renderer();

    Renderer(Renderer const &) = delete;
    Renderer &operator=(Renderer const &) = delete;

    //! Move constructor. The source becomes empty.
    Renderer(Renderer &&other) noexcept;

    //! Move-assignment operator.
    Renderer &operator=(Renderer &&other) noexcept;

    //! Returns the renderer, or nullptr if the Renderer is empty or SDL destroyed the renderer.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyRenderer on it.
    SDL_Renderer *get() const noexcept;

    //! Returns true if this Renderer is an owner of a live renderer. It is false for an empty, borrowed, dead or stale
    //! Renderer.
    bool owns() const noexcept
    {
        return owner_ && get() != nullptr;
    }

    //! Releases ownership of the SDL_Renderer and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyRenderer on the returned pointer.
    //! @warning    Letting go of the video hold may quit video, which destroys the released renderer; keep a Subsystem
    //!             or Session. A released software renderer draws into a surface the Renderer no longer keeps
    //!             alive, and a released GPU renderer draws with a device the Renderer no longer keeps alive.
    SDL_Renderer *release() noexcept;

    //! Gains ownership of a new SDL_Renderer, destroying the old one if there is one.
    //!
    //! @param	renderer	The SDL_Renderer to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer. The renderer must be live.
    void reset(SDL_Renderer *renderer = nullptr) noexcept;

    //! Exchanges the renderers of two Renderers.
    //!
    //! @param	other	The Renderer to exchange with
    void swap(Renderer &other) noexcept;

    //! Exchanges the renderers of two Renderers. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Renderers to exchange
    friend void swap(Renderer &a, Renderer &b) noexcept
    {
        a.swap(b);
    }

    //! Returns true if the Renderer refers to a live renderer.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Creates a window and a renderer for it. On failure, both are empty; call SDL_GetError for the reason. It
    //! initializes video if needed; video stays up while the Window or Renderer lives.
    //!
    //! @param	title			The title of the window, in UTF-8
    //! @param	width,height	The size of the window, in screen coordinates
    //! @param	flags			Zero or more SDL_WINDOW_* flags, combined with |
    //! @param	window			Receives the window. Its old window, if any, is destroyed.
    //! @param	renderer		Receives the renderer. Its old renderer, if any, is destroyed.
    static bool createWithWindow(char const *title, int width, int height, SDL_WindowFlags flags, Window &window,
                                 Renderer &renderer);

    //! @name Drivers
    //! These wrap the SDL functions that tell which rendering drivers are built in, before a renderer is created.
    //! @{

    //! Returns the number of rendering drivers built into SDL, including "software".
    static int getNumDrivers() noexcept { return SDL_GetNumRenderDrivers(); }

    //! Returns the name of a rendering driver built into SDL, such as "software", or nullptr if the index is out of
    //! range.
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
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
    [[nodiscard]] Texture createTexture(SDL_PixelFormat format, SDL_TextureAccess access, int width, int height) const
    {
        return Texture(*this, format, access, width, height);
    }

    //! Creates a static texture with a copy of a surface's pixels (see the matching Texture constructor).
    //!
    //! @param	surface		The surface to copy
    [[nodiscard]] Texture createTexture(Surface const &surface) const
    {
        return Texture(*this, surface);
    }

    //! Creates a texture with properties (see SDL_CreateTextureWithProperties).
    //!
    //! @param	props	The properties of the texture
    [[nodiscard]] Texture createTexture(Properties const &props) const
    {
        return Texture(*this, props);
    }

    //! @}

    //! @name Custom shaders
    //! These work only with a GPU renderer (see the GPUDevice constructor). A function that returns bool returns
    //! false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the GPU device the renderer draws with: a copy of the GPUDevice this Renderer was given (an owner), or a
    //! borrowed GPUDevice for a device SDL created itself (it reads as empty once the renderer is destroyed) or for a
    //! borrowed or adopted renderer. It is an empty GPUDevice if this isn't a GPU renderer; call SDL_GetError for the
    //! reason. Create the shaders of a GPURenderState on this device.
    //!
    //! @warning    A borrowed result does not keep the device alive.
    GPUDevice getGPUDevice() const;

    //! Creates a GPU render state for this renderer (see the matching GPURenderState constructor). The result is
    //! tracked by this renderer.
    //!
    //! @param	info	The description of the state
    [[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const
    {
        return GPURenderState(*this, info);
    }

    //! Sets the custom GPU render state used by the drawing that follows, or, with an empty GPURenderState, clears it.
    //! It refuses a state of another renderer.
    //!
    //! @param	state	The state, created for this renderer, or a GPURenderState that owns nothing to clear it
    //! @return false on failure; call SDL_GetError for the reason.
    bool setGPURenderState(GPURenderState const &state);

    //! @}

    //! @name Renderer values
    //! These wrap the SDL_Renderer get and set functions. A function that returns bool returns false on failure (for
    //! example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the rendering driver, or nullptr on failure.
    char const *getName() const
    {
        return SDL_GetRendererName(get());
    }

    //! Returns the renderer's properties as a borrowed `Properties` (it never destroys them; they are destroyed with
    //! the renderer), or an empty `Properties` if there is no renderer.
    Properties getProperties() const
    {
        return Properties::borrow(SDL_GetRendererProperties(get()));
    }

    //! Returns the window the renderer draws to as a borrowed Window, which never destroys the window. It is empty for
    //! a renderer without a window, and once SDL destroys the window.
    Window getWindow() const
    {
        return Window::borrow(SDL_GetRenderWindow(get()));
    }

    //! Gets the size of the output (the window or surface), in pixels.
    //!
    //! @param	width,height	Receive the size
    bool getOutputSize(int &width, int &height) const
    {
        return SDL_GetRenderOutputSize(get(), &width, &height);
    }

    //! Gets the size of the current output (the render target, if one is set), in pixels.
    //!
    //! @param	width,height	Receive the size
    bool getCurrentOutputSize(int &width, int &height) const
    {
        return SDL_GetCurrentRenderOutputSize(get(), &width, &height);
    }

    //! Sets the texture to draw to.
    //!
    //! @param	target	A texture created with SDL_TEXTUREACCESS_TARGET, or a Texture that owns nothing to draw to the
    //!					output again
    //! @note   SDL resets the target if the texture is destroyed. The texture should stay alive while it is the target.
    bool setTarget(Texture const &target)
    {
        return SDL_SetRenderTarget(get(), target.get());
    }

    //! Returns the texture being drawn to. The result shares the target texture (it holds its own reference). It is
    //! empty when drawing to the output, or for an empty or dead Renderer, and reads as empty once the renderer is
    //! destroyed.
    Texture getTarget() const
    {
        return Texture::share(SDL_GetRenderTarget(get()));
    }

    //! Sets a resolution to draw at that doesn't depend on the output's size, and how to fit it to the output.
    //!
    //! @param	width,height	The logical size
    //! @param	mode			How to fit the logical size to the output, or SDL_LOGICAL_PRESENTATION_DISABLED
    bool setLogicalPresentation(int width, int height, SDL_RendererLogicalPresentation mode)
    {
        return SDL_SetRenderLogicalPresentation(get(), width, height, mode);
    }

    //! Gets the logical size and how it is fitted to the output.
    //!
    //! @param	width,height	Receive the logical size
    //! @param	mode			Receives how the logical size is fitted to the output
    bool getLogicalPresentation(int &width, int &height, SDL_RendererLogicalPresentation &mode) const
    {
        return SDL_GetRenderLogicalPresentation(get(), &width, &height, &mode);
    }

    //! Gets the rectangle of the output that the logical size is fitted to.
    //!
    //! @param	rect	Receives the rectangle, in pixels
    bool getLogicalPresentationRect(SDL_FRect &rect) const
    {
        return SDL_GetRenderLogicalPresentationRect(get(), &rect);
    }

    //! Converts a point in the window to a point in drawing coordinates.
    //!
    //! @param	windowX,windowY		The point in the window
    //! @param	x,y					Receive the point in drawing coordinates
    bool coordinatesFromWindow(float windowX, float windowY, float &x, float &y) const
    {
        return SDL_RenderCoordinatesFromWindow(get(), windowX, windowY, &x, &y);
    }

    //! Converts a point in drawing coordinates to a point in the window.
    //!
    //! @param	x,y					The point in drawing coordinates
    //! @param	windowX,windowY		Receive the point in the window
    bool coordinatesToWindow(float x, float y, float &windowX, float &windowY) const
    {
        return SDL_RenderCoordinatesToWindow(get(), x, y, &windowX, &windowY);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates.
    //!
    //! @param	event	The event to convert
    bool convertEventToRenderCoordinates(SDL_Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(get(), &event);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates.
    //!
    //! @param	event	The event to convert
    bool convertEventToRenderCoordinates(Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(get(), event.get());
    }

    //! Sets the area of the target to draw to.
    //!
    //! @param	rect	The area, or nullptr for the whole target
    bool setViewport(SDL_Rect const *rect)
    {
        return SDL_SetRenderViewport(get(), rect);
    }

    //! Gets the area of the target to draw to.
    //!
    //! @param	rect	Receives the area
    bool getViewport(SDL_Rect &rect) const
    {
        return SDL_GetRenderViewport(get(), &rect);
    }

    //! Returns true if a viewport was set, rather than being the whole target.
    bool isViewportSet() const
    {
        return SDL_RenderViewportSet(get());
    }

    //! Gets the area of the output that is safe for interactive content, away from notches and rounded corners.
    //!
    //! @param	rect	Receives the safe area
    bool getSafeArea(SDL_Rect &rect) const
    {
        return SDL_GetRenderSafeArea(get(), &rect);
    }

    //! Sets the clip rectangle, relative to the viewport.
    //!
    //! @param	rect	The clip rectangle, or nullptr to disable clipping
    bool setClipRect(SDL_Rect const *rect)
    {
        return SDL_SetRenderClipRect(get(), rect);
    }

    //! Gets the clip rectangle.
    //!
    //! @param	rect	Receives the clip rectangle, or an empty rectangle if clipping is disabled
    bool getClipRect(SDL_Rect &rect) const
    {
        return SDL_GetRenderClipRect(get(), &rect);
    }

    //! Returns true if clipping is enabled.
    bool isClipEnabled() const
    {
        return SDL_RenderClipEnabled(get());
    }

    //! Sets the scale applied to drawing coordinates.
    //!
    //! @param	scaleX,scaleY	The horizontal and vertical scales
    bool setScale(float scaleX, float scaleY)
    {
        return SDL_SetRenderScale(get(), scaleX, scaleY);
    }

    //! Gets the scale applied to drawing coordinates.
    //!
    //! @param	scaleX,scaleY	Receive the horizontal and vertical scales
    bool getScale(float &scaleX, float &scaleY) const
    {
        return SDL_GetRenderScale(get(), &scaleX, &scaleY);
    }

    //! Sets the color used to clear and to draw points, lines and rectangles.
    //!
    //! @param	r,g,b,a		The color components
    bool setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        return SDL_SetRenderDrawColor(get(), r, g, b, a);
    }

    //! Sets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1.
    //!
    //! @param	r,g,b,a		The color components
    bool setDrawColorFloat(float r, float g, float b, float a)
    {
        return SDL_SetRenderDrawColorFloat(get(), r, g, b, a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles.
    //!
    //! @param	r,g,b,a		Receive the color components
    bool getDrawColor(Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const
    {
        return SDL_GetRenderDrawColor(get(), &r, &g, &b, &a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1.
    //!
    //! @param	r,g,b,a		Receive the color components
    bool getDrawColorFloat(float &r, float &g, float &b, float &a) const
    {
        return SDL_GetRenderDrawColorFloat(get(), &r, &g, &b, &a);
    }

    //! Sets the scale applied to every color drawn, for HDR.
    //!
    //! @param	scale	The color scale
    bool setColorScale(float scale)
    {
        return SDL_SetRenderColorScale(get(), scale);
    }

    //! Gets the scale applied to every color drawn.
    //!
    //! @param	scale	Receives the color scale
    bool getColorScale(float &scale) const
    {
        return SDL_GetRenderColorScale(get(), &scale);
    }

    //! Sets the blend mode used to draw points, lines and rectangles.
    //!
    //! @param	blendMode	The blend mode
    bool setDrawBlendMode(SDL_BlendMode blendMode)
    {
        return SDL_SetRenderDrawBlendMode(get(), blendMode);
    }

    //! Gets the blend mode used to draw points, lines and rectangles.
    //!
    //! @param	blendMode	Receives the blend mode
    bool getDrawBlendMode(SDL_BlendMode &blendMode) const
    {
        return SDL_GetRenderDrawBlendMode(get(), &blendMode);
    }

    //! Sets how texture coordinates outside 0 to 1 are handled in drawGeometry.
    //!
    //! @param	uMode,vMode		The horizontal and vertical address modes
    bool setTextureAddressMode(SDL_TextureAddressMode uMode, SDL_TextureAddressMode vMode)
    {
        return SDL_SetRenderTextureAddressMode(get(), uMode, vMode);
    }

    //! Gets how texture coordinates outside 0 to 1 are handled in drawGeometry.
    //!
    //! @param	uMode,vMode		Receive the horizontal and vertical address modes
    bool getTextureAddressMode(SDL_TextureAddressMode &uMode, SDL_TextureAddressMode &vMode) const
    {
        return SDL_GetRenderTextureAddressMode(get(), &uMode, &vMode);
    }

    //! Sets the scale mode of textures created after this call.
    //!
    //! @param	scaleMode	The scale mode
    bool setDefaultTextureScaleMode(SDL_ScaleMode scaleMode)
    {
        return SDL_SetDefaultTextureScaleMode(get(), scaleMode);
    }

    //! Gets the scale mode of new textures.
    //!
    //! @param	scaleMode	Receives the scale mode
    bool getDefaultTextureScaleMode(SDL_ScaleMode &scaleMode) const
    {
        return SDL_GetDefaultTextureScaleMode(get(), &scaleMode);
    }

    //! Sets the vertical sync of present.
    //!
    //! @param	vsync	The number of vertical refreshes per present (1 to sync with every refresh),
    //!					SDL_RENDERER_VSYNC_DISABLED, or SDL_RENDERER_VSYNC_ADAPTIVE
    bool setVSync(int vsync)
    {
        return SDL_SetRenderVSync(get(), vsync);
    }

    //! Gets the vertical sync of present.
    //!
    //! @param	vsync	Receives the vertical sync (see setVSync)
    bool getVSync(int &vsync) const
    {
        return SDL_GetRenderVSync(get(), &vsync);
    }

    //! Returns the CAMetalLayer of a Metal renderer, as a `void *`. It is nullptr if this isn't a Metal renderer (no
    //! error is set) or if no renderer is owned. It flushes pending drawing first.
    void *getMetalLayer() { return SDL_GetRenderMetalLayer(get()); }

    //! Returns the id<MTLRenderCommandEncoder> of a Metal renderer, as a `void *`. It is nullptr if this isn't a Metal
    //! renderer (no error is set), if no renderer is owned, or when Metal gives no drawable. It flushes pending
    //! drawing first.
    void *getMetalCommandEncoder() { return SDL_GetRenderMetalCommandEncoder(get()); }

    //! Adds Vulkan semaphores for this frame's rendering. It returns false with `That operation is not supported` if
    //! this isn't a Vulkan renderer.
    //!
    //! @param	waitStageMask		The VkPipelineStageFlags of the wait
    //! @param	waitSemaphore		A VkSemaphore (as Sint64) to wait on before rendering
    //! @param	signalSemaphore		A VkSemaphore (as Sint64) to signal after rendering
    //! @warning    This is not safe to call from two threads at once.
    bool addVulkanSemaphores(Uint32 waitStageMask, Sint64 waitSemaphore, Sint64 signalSemaphore) { return SDL_AddVulkanRenderSemaphores(get(), waitStageMask, waitSemaphore, signalSemaphore); }

    //! @}

    //! @name Drawing
    //! These wrap the SDL drawing functions. They draw to the current target, within the viewport and the clip
    //! rectangle. They return false on failure (for example, when no renderer is owned); call SDL_GetError for the
    //! reason. Points, lines and rectangles use the draw color and draw blend mode. Textures use their own color and
    //! alpha modulation and blend mode.
    //! @{

    //! Fills the whole target with the draw color, ignoring the viewport and clip rectangle.
    bool clear()
    {
        return SDL_RenderClear(get());
    }

    //! Draws a point.
    //!
    //! @param	x,y		The location of the point
    bool drawPoint(float x, float y)
    {
        return SDL_RenderPoint(get(), x, y);
    }

    //! Draws points.
    //!
    //! @param	points	The points
    //! @param	count	The number of points
    bool drawPoints(SDL_FPoint const *points, int count)
    {
        return SDL_RenderPoints(get(), points, count);
    }

    //! Draws a line, including both end points.
    //!
    //! @param	x1,y1	The start of the line
    //! @param	x2,y2	The end of the line
    bool drawLine(float x1, float y1, float x2, float y2)
    {
        return SDL_RenderLine(get(), x1, y1, x2, y2);
    }

    //! Draws connected lines.
    //!
    //! @param	points	The points along the lines
    //! @param	count	The number of points
    bool drawLines(SDL_FPoint const *points, int count)
    {
        return SDL_RenderLines(get(), points, count);
    }

    //! Draws the outline of a rectangle.
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    bool drawRect(SDL_FRect const *rect)
    {
        return SDL_RenderRect(get(), rect);
    }

    //! Draws the outlines of rectangles.
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    bool drawRects(SDL_FRect const *rects, int count)
    {
        return SDL_RenderRects(get(), rects, count);
    }

    //! Fills a rectangle.
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    bool fillRect(SDL_FRect const *rect)
    {
        return SDL_RenderFillRect(get(), rect);
    }

    //! Fills rectangles.
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    bool fillRects(SDL_FRect const *rects, int count)
    {
        return SDL_RenderFillRects(get(), rects, count);
    }

    //! Draws a rectangle of a texture, scaled to fit a rectangle of the target.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	dstRect		The rectangle of the target, or nullptr for the whole target
    bool drawTexture(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect)
    {
        return SDL_RenderTexture(get(), texture.get(), srcRect, dstRect);
    }

    //! Draws a rectangle of a texture, scaled to fit a rectangle of the target, rotated and flipped.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	dstRect		The rectangle of the target, or nullptr for the whole target
    //! @param	angle		The clockwise rotation, in degrees
    //! @param	center		The point to rotate around, relative to dstRect, or nullptr for its center
    //! @param	flip		How to flip the texture
    bool drawTextureRotated(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect, double angle,
                            SDL_FPoint const *center, SDL_FlipMode flip)
    {
        return SDL_RenderTextureRotated(get(), texture.get(), srcRect, dstRect, angle, center, flip);
    }

    //! Draws a rectangle of a texture to a parallelogram of the target.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	origin		Where the top-left corner goes, or nullptr for the top-left of the target
    //! @param	right		Where the top-right corner goes, or nullptr for the top-right of the target
    //! @param	down		Where the bottom-left corner goes, or nullptr for the bottom-left of the target
    bool drawTextureAffine(Texture const &texture, SDL_FRect const *srcRect, SDL_FPoint const *origin,
                           SDL_FPoint const *right, SDL_FPoint const *down)
    {
        return SDL_RenderTextureAffine(get(), texture.get(), srcRect, origin, right, down);
    }

    //! Fills a rectangle of the target by repeating a rectangle of a texture.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole texture
    //! @param	scale		The scale applied to each tile (2 doubles its size)
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole target
    bool drawTextureTiled(Texture const &texture, SDL_FRect const *srcRect, float scale, SDL_FRect const *dstRect)
    {
        return SDL_RenderTextureTiled(get(), texture.get(), srcRect, scale, dstRect);
    }

    //! Draws a rectangle of a texture as a 9-grid into a rectangle of the target. The corners keep their size
    //! (times scale), the edges are stretched along their length, and the center is stretched to fill the rest.
    //!
    //! @param	texture			The texture, created by this renderer
    //! @param	srcRect			The rectangle to use as the 9-grid, or nullptr for the whole texture
    //! @param	leftWidth		The width of the left corners in srcRect
    //! @param	rightWidth		The width of the right corners in srcRect
    //! @param	topHeight		The height of the top corners in srcRect
    //! @param	bottomHeight	The height of the bottom corners in srcRect
    //! @param	scale			The scale applied to the corners, or 0 for no scaling
    //! @param	dstRect			The rectangle to fill, or nullptr for the whole target
    bool drawTexture9Grid(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                          float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect)
    {
        return SDL_RenderTexture9Grid(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight, bottomHeight,
                                      scale, dstRect);
    }

    //! Draws a rectangle of a texture as a 9-grid into a rectangle of the target, like drawTexture9Grid, but repeats
    //! the edges and center instead of stretching them.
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
    bool drawTexture9GridTiled(Texture const &texture, SDL_FRect const *srcRect, float leftWidth, float rightWidth,
                               float topHeight, float bottomHeight, float scale, SDL_FRect const *dstRect,
                               float tileScale)
    {
        return SDL_RenderTexture9GridTiled(get(), texture.get(), srcRect, leftWidth, rightWidth, topHeight,
                                           bottomHeight, scale, dstRect, tileScale);
    }

    //! Draws triangles, optionally textured.
    //!
    //! @param	texture			The texture, or a Texture that owns nothing for untextured triangles
    //! @param	vertices		The vertices
    //! @param	vertexCount		The number of vertices
    //! @param	indices			The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param	indexCount		The number of indices
    bool drawGeometry(Texture const &texture, SDL_Vertex const *vertices, int vertexCount, int const *indices,
                      int indexCount)
    {
        return SDL_RenderGeometry(get(), texture.get(), vertices, vertexCount, indices, indexCount);
    }

    //! Draws triangles, optionally textured, from separate arrays of positions, colors and texture coordinates.
    //!
    //! @param	texture			The texture, or a Texture that owns nothing for untextured triangles
    //! @param	xy,xyStride		The positions (pairs of floats), and the distance in bytes between them
    //! @param	color,colorStride	The colors, and the distance in bytes between them
    //! @param	uv,uvStride		The texture coordinates (pairs of floats), and the distance in bytes between them
    //! @param	vertexCount		The number of vertices
    //! @param	indices			The indices of the vertices of each triangle, or nullptr to use the vertices in order
    //! @param	indexCount		The number of indices
    //! @param	indexSize		The size in bytes of each index: 1, 2 or 4
    bool drawGeometryRaw(Texture const &texture, float const *xy, int xyStride, SDL_FColor const *color,
                         int colorStride, float const *uv, int uvStride, int vertexCount, void const *indices,
                         int indexCount, int indexSize)
    {
        return SDL_RenderGeometryRaw(get(), texture.get(), xy, xyStride, color, colorStride, uv, uvStride, vertexCount,
                                     indices, indexCount, indexSize);
    }

    //! Draws ASCII text with SDL's built-in 8x8 pixel font, in the draw color. It is meant for debugging.
    //!
    //! @param	x,y		The location of the top-left corner of the text
    //! @param	text	The text, in UTF-8. Characters outside ASCII are drawn as a box.
    bool drawDebugText(float x, float y, char const *text)
    {
        return SDL_RenderDebugText(get(), x, y, text);
    }

    //! Formats text like printf and draws it like drawDebugText. It refuses a null format (`Parameter 'fmt' is
    //! invalid`) because SDL_RenderDebugTextFormat dereferences it.
    //!
    //! @param	x,y		The location of the top-left corner of the text
    //! @param	fmt		A printf-style format (not null), followed by its arguments
    bool drawDebugTextFormat(float x, float y, SDL_PRINTF_FORMAT_STRING char const *fmt, ...) SDL_PRINTF_VARARG_FUNC(4);

    //! @}

    //! @name Output
    //! These return false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Shows what was drawn since the last present.
    //!
    //! @note   The contents of the output are undefined after this. Clear before drawing the next frame.
    bool present()
    {
        return SDL_RenderPresent(get());
    }

    //! Carries out the queued drawing now.
    bool flush();

    //! Returns a copy of pixels of the current target, or a Surface that owns nothing on failure.
    //!
    //! @param	rect	The rectangle to copy, relative to the viewport, or nullptr for the whole viewport
    //! @note   This is slow. Call it before present, which leaves the output undefined.
    [[nodiscard]] Surface readPixels(SDL_Rect const *rect = nullptr) const
    {
        return Surface(SDL_RenderReadPixels(get(), rect));
    }

    //! @}

  private:
    Renderer(SDL_Renderer *renderer, std::shared_ptr<detail::ObjectState> state, detail::SubsystemHold hold,
             Surface surface, bool owner) noexcept;

    void adopt(SDL_Renderer *renderer, Surface const &surface) noexcept;
    void destroy() noexcept;

    SDL_Renderer *renderer_ = nullptr;           //!< The renderer; nullptr if empty.
    std::shared_ptr<detail::ObjectState> state_; //!< The renderer's state block; nullptr if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< Owner of a renderer with a window only: the video hold.
    Surface surface_;    //!< Owner of a renderer without a window only: the surface it draws to.
    GPUDevice device_; //!< The GPUDevice a GPU renderer was given (a copy); empty otherwise.
    bool owner_ = false; //!< True for an owner; false if empty or borrowed.
};

} // namespace Sdlx
