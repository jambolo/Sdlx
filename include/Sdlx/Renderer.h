#pragma once

#include "Event.h"
#include "GPUDevice.h"
#include "GPURenderState.h"
#include "Properties.h"
#include "Surface.h"
#include "Texture.h"
#include "Window.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an SDL_Renderer.
//
//! A Renderer owns at most one SDL_Renderer, and destroys it with SDL_DestroyRenderer when the Renderer is destroyed
//! or given a different renderer. A default-constructed or moved-from Renderer owns nothing.
//!
//! An SDL_Renderer has no reference count, so a Renderer can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_Renderer *. Call get to pass the renderer to an SDL function, or
//! release to give up ownership of it.
//!
//! Drawing is queued, and the queue is carried out when the renderer needs it to be, at the latest by present. Call
//! flush to carry it out sooner, for example before using the graphics API directly.
//!
//! @warning    Destroying a renderer destroys all of its textures, whatever their reference counts. Destroy or release
//!             every Texture created by a renderer before the Renderer.
//! @note       A window and its renderer can be destroyed in either order. Once the window is destroyed, the renderer
//!             can only be destroyed.
//! @warning    Create, use and destroy Renderers only on the main thread, as SDL requires.

class Renderer
{
  public:
    //! Creates a renderer that draws to a window. On failure, the Renderer owns nothing; call SDL_GetError for the
    //! reason.
    //!
    //! @param	window	The window to draw to. It can have only one renderer.
    //! @param	name	The name of the rendering driver to use (see SDL_GetRenderDriver), or nullptr to let SDL
    //!					choose
    explicit Renderer(Window const &window, char const *name = nullptr)
        : renderer_(SDL_CreateRenderer(window.get(), name))
    {
    }

    //! Creates a software renderer that draws to a surface. On failure, the Renderer owns nothing; call SDL_GetError
    //! for the reason.
    //!
    //! @param	surface		The surface to draw to
    //! @warning    The renderer doesn't add a reference to the surface. The surface must outlive the renderer.
    explicit Renderer(Surface const &surface) : renderer_(SDL_CreateSoftwareRenderer(surface.get())) {}

    //! Creates a renderer with properties (see SDL_CreateRendererWithProperties). On failure, the Renderer owns
    //! nothing; call SDL_GetError for the reason.
    //!
    //! @param	props	The properties of the renderer
    explicit Renderer(Properties const &props) : renderer_(SDL_CreateRendererWithProperties(props.get())) {}

    //! Creates a GPU renderer (one that uses the "gpu" render driver), which can use custom fragment shaders through
    //! GPURenderState. On failure, the Renderer owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	device	The GPU device to draw with, or a GPUDevice that owns nothing to let SDL create one (see
    //!					getGPUDevice)
    //! @param	window	The window to draw to, or a Window that owns nothing for an offscreen renderer, which draws only
    //!					to render targets (see setTarget)
    //! @warning    A device given here must outlive the renderer.
    Renderer(GPUDevice const &device, Window const &window)
        : renderer_(SDL_CreateGPURenderer(device.get(), window.get()))
    {
    }

    //! Takes ownership of a renderer.
    //!
    //! @param	renderer	The renderer to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer.
    explicit Renderer(SDL_Renderer *renderer = nullptr) noexcept : renderer_(renderer) {}

    // Destructor.
    ~Renderer() { destroy(renderer_); }

    Renderer(Renderer const &) = delete;
    Renderer &operator=(Renderer const &) = delete;

    //! Move constructor.
    Renderer(Renderer &&other) noexcept : renderer_(other.release()) {}

    //! Move-assignment operator.
    Renderer &operator=(Renderer &&other) noexcept;

    //! Returns the owned renderer, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyRenderer on it.
    SDL_Renderer *get() const noexcept { return renderer_; }

    //! Releases ownership of the owned SDL_Renderer and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_DestroyRenderer on the returned pointer.
    SDL_Renderer *release() noexcept;

    //! Gains ownership of a new SDL_Renderer, destroying the old one if there is one.
    //!
    //! @param	renderer	The SDL_Renderer to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroyRenderer.
    void reset(SDL_Renderer *renderer = nullptr) noexcept;

    //! Exchanges the SDL_Renderers of two Renderers.
    //!
    //! @param	other	The Renderer to exchange with
    void swap(Renderer &other) noexcept;

    //! Exchanges the SDL_Renderers of two Renderers. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Renderers to exchange
    friend void swap(Renderer &a, Renderer &b) noexcept { a.swap(b); }

    //! Returns true if a renderer is owned.
    explicit operator bool() const noexcept { return renderer_ != nullptr; }

    //! Creates a window and a renderer for it. On failure, both own nothing; call SDL_GetError for the reason.
    //!
    //! @param	title			The title of the window, in UTF-8
    //! @param	width,height	The size of the window, in screen coordinates
    //! @param	flags			Zero or more SDL_WINDOW_* flags, combined with |
    //! @param	window			Receives the window. Its old window, if any, is destroyed.
    //! @param	renderer		Receives the renderer. Its old renderer, if any, is destroyed.
    static bool createWithWindow(char const *title, int width, int height, SDL_WindowFlags flags, Window &window,
                                 Renderer &renderer);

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
        return Texture(renderer_, format, access, width, height);
    }

    //! Creates a static texture with a copy of a surface's pixels (see the matching Texture constructor).
    //!
    //! @param	surface		The surface to copy
    [[nodiscard]] Texture createTexture(Surface const &surface) const { return Texture(renderer_, surface); }

    //! Creates a texture with properties (see SDL_CreateTextureWithProperties).
    //!
    //! @param	props	The properties of the texture
    [[nodiscard]] Texture createTexture(Properties const &props) const { return Texture(renderer_, props); }

    //! @}

    //! @name Custom shaders
    //! These work only with a GPU renderer (see the GPUDevice constructor). A function that returns bool returns
    //! false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the GPU device the renderer draws with, or nullptr if it isn't a GPU renderer. Create the shaders of
    //! a GPURenderState on this device.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyGPUDevice on it.
    SDL_GPUDevice *getGPUDevice() const { return SDL_GetGPURendererDevice(renderer_); }

    //! Creates a GPU render state for this renderer (see the matching GPURenderState constructor).
    //!
    //! @param	info	The description of the state
    //! @warning    The state must be destroyed or released before this renderer.
    [[nodiscard]] GPURenderState createGPURenderState(SDL_GPURenderStateCreateInfo const &info) const
    {
        return GPURenderState(renderer_, info);
    }

    //! Sets the custom GPU render state used by the drawing that follows, or clears it.
    //!
    //! @param	state	The state, created for this renderer, or a GPURenderState that owns nothing to clear it
    //! @warning    Clear the state before destroying it. SDL doesn't clear it when it is destroyed.
    bool setGPURenderState(GPURenderState const &state) { return SDL_SetGPURenderState(renderer_, state.get()); }

    //! @}

    //! @name Renderer values
    //! These wrap the SDL_Renderer get and set functions. A function that returns bool returns false on failure (for
    //! example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Returns the name of the rendering driver, or nullptr on failure.
    char const *getName() const { return SDL_GetRendererName(renderer_); }

    //! Returns the renderer's properties as a borrowed `Properties` (it never destroys them; they are destroyed with the
    //! renderer), or an empty `Properties` if there is no renderer.
    Properties getProperties() const { return Properties::borrow(SDL_GetRendererProperties(renderer_)); }

    //! Returns the window the renderer draws to, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyWindow on it.
    SDL_Window *getWindow() const { return SDL_GetRenderWindow(renderer_); }

    //! Gets the size of the output (the window or surface), in pixels.
    //!
    //! @param	width,height	Receive the size
    bool getOutputSize(int &width, int &height) const { return SDL_GetRenderOutputSize(renderer_, &width, &height); }

    //! Gets the size of the current output (the render target, if one is set), in pixels.
    //!
    //! @param	width,height	Receive the size
    bool getCurrentOutputSize(int &width, int &height) const
    {
        return SDL_GetCurrentRenderOutputSize(renderer_, &width, &height);
    }

    //! Sets the texture to draw to.
    //!
    //! @param	target	A texture created with SDL_TEXTUREACCESS_TARGET, or a Texture that owns nothing to draw to the
    //!					output again
    //! @warning    The texture must stay alive while it is the target.
    bool setTarget(Texture const &target) { return SDL_SetRenderTarget(renderer_, target.get()); }

    //! Returns the texture being drawn to, or nullptr if it is the output.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyTexture on it.
    SDL_Texture *getTarget() const { return SDL_GetRenderTarget(renderer_); }

    //! Sets a resolution to draw at that doesn't depend on the output's size, and how to fit it to the output.
    //!
    //! @param	width,height	The logical size
    //! @param	mode			How to fit the logical size to the output, or SDL_LOGICAL_PRESENTATION_DISABLED
    bool setLogicalPresentation(int width, int height, SDL_RendererLogicalPresentation mode)
    {
        return SDL_SetRenderLogicalPresentation(renderer_, width, height, mode);
    }

    //! Gets the logical size and how it is fitted to the output.
    //!
    //! @param	width,height	Receive the logical size
    //! @param	mode			Receives how the logical size is fitted to the output
    bool getLogicalPresentation(int &width, int &height, SDL_RendererLogicalPresentation &mode) const
    {
        return SDL_GetRenderLogicalPresentation(renderer_, &width, &height, &mode);
    }

    //! Gets the rectangle of the output that the logical size is fitted to.
    //!
    //! @param	rect	Receives the rectangle, in pixels
    bool getLogicalPresentationRect(SDL_FRect &rect) const
    {
        return SDL_GetRenderLogicalPresentationRect(renderer_, &rect);
    }

    //! Converts a point in the window to a point in drawing coordinates.
    //!
    //! @param	windowX,windowY		The point in the window
    //! @param	x,y					Receive the point in drawing coordinates
    bool coordinatesFromWindow(float windowX, float windowY, float &x, float &y) const
    {
        return SDL_RenderCoordinatesFromWindow(renderer_, windowX, windowY, &x, &y);
    }

    //! Converts a point in drawing coordinates to a point in the window.
    //!
    //! @param	x,y					The point in drawing coordinates
    //! @param	windowX,windowY		Receive the point in the window
    bool coordinatesToWindow(float x, float y, float &windowX, float &windowY) const
    {
        return SDL_RenderCoordinatesToWindow(renderer_, x, y, &windowX, &windowY);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates.
    //!
    //! @param	event	The event to convert
    bool convertEventToRenderCoordinates(SDL_Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(renderer_, &event);
    }

    //! Converts the coordinates in a mouse, touch or pen event to drawing coordinates.
    //!
    //! @param	event	The event to convert
    bool convertEventToRenderCoordinates(Event &event) const
    {
        return SDL_ConvertEventToRenderCoordinates(renderer_, event.get());
    }

    //! Sets the area of the target to draw to.
    //!
    //! @param	rect	The area, or nullptr for the whole target
    bool setViewport(SDL_Rect const *rect) { return SDL_SetRenderViewport(renderer_, rect); }

    //! Gets the area of the target to draw to.
    //!
    //! @param	rect	Receives the area
    bool getViewport(SDL_Rect &rect) const { return SDL_GetRenderViewport(renderer_, &rect); }

    //! Returns true if a viewport was set, rather than being the whole target.
    bool isViewportSet() const { return SDL_RenderViewportSet(renderer_); }

    //! Gets the area of the output that is safe for interactive content, away from notches and rounded corners.
    //!
    //! @param	rect	Receives the safe area
    bool getSafeArea(SDL_Rect &rect) const { return SDL_GetRenderSafeArea(renderer_, &rect); }

    //! Sets the clip rectangle, relative to the viewport.
    //!
    //! @param	rect	The clip rectangle, or nullptr to disable clipping
    bool setClipRect(SDL_Rect const *rect) { return SDL_SetRenderClipRect(renderer_, rect); }

    //! Gets the clip rectangle.
    //!
    //! @param	rect	Receives the clip rectangle, or an empty rectangle if clipping is disabled
    bool getClipRect(SDL_Rect &rect) const { return SDL_GetRenderClipRect(renderer_, &rect); }

    //! Returns true if clipping is enabled.
    bool isClipEnabled() const { return SDL_RenderClipEnabled(renderer_); }

    //! Sets the scale applied to drawing coordinates.
    //!
    //! @param	scaleX,scaleY	The horizontal and vertical scales
    bool setScale(float scaleX, float scaleY) { return SDL_SetRenderScale(renderer_, scaleX, scaleY); }

    //! Gets the scale applied to drawing coordinates.
    //!
    //! @param	scaleX,scaleY	Receive the horizontal and vertical scales
    bool getScale(float &scaleX, float &scaleY) const { return SDL_GetRenderScale(renderer_, &scaleX, &scaleY); }

    //! Sets the color used to clear and to draw points, lines and rectangles.
    //!
    //! @param	r,g,b,a		The color components
    bool setDrawColor(Uint8 r, Uint8 g, Uint8 b, Uint8 a) { return SDL_SetRenderDrawColor(renderer_, r, g, b, a); }

    //! Sets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1.
    //!
    //! @param	r,g,b,a		The color components
    bool setDrawColorFloat(float r, float g, float b, float a)
    {
        return SDL_SetRenderDrawColorFloat(renderer_, r, g, b, a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles.
    //!
    //! @param	r,g,b,a		Receive the color components
    bool getDrawColor(Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const
    {
        return SDL_GetRenderDrawColor(renderer_, &r, &g, &b, &a);
    }

    //! Gets the color used to clear and to draw points, lines and rectangles, as components from 0 to 1.
    //!
    //! @param	r,g,b,a		Receive the color components
    bool getDrawColorFloat(float &r, float &g, float &b, float &a) const
    {
        return SDL_GetRenderDrawColorFloat(renderer_, &r, &g, &b, &a);
    }

    //! Sets the scale applied to every color drawn, for HDR.
    //!
    //! @param	scale	The color scale
    bool setColorScale(float scale) { return SDL_SetRenderColorScale(renderer_, scale); }

    //! Gets the scale applied to every color drawn.
    //!
    //! @param	scale	Receives the color scale
    bool getColorScale(float &scale) const { return SDL_GetRenderColorScale(renderer_, &scale); }

    //! Sets the blend mode used to draw points, lines and rectangles.
    //!
    //! @param	blendMode	The blend mode
    bool setDrawBlendMode(SDL_BlendMode blendMode) { return SDL_SetRenderDrawBlendMode(renderer_, blendMode); }

    //! Gets the blend mode used to draw points, lines and rectangles.
    //!
    //! @param	blendMode	Receives the blend mode
    bool getDrawBlendMode(SDL_BlendMode &blendMode) const
    {
        return SDL_GetRenderDrawBlendMode(renderer_, &blendMode);
    }

    //! Sets how texture coordinates outside 0 to 1 are handled in drawGeometry.
    //!
    //! @param	uMode,vMode		The horizontal and vertical address modes
    bool setTextureAddressMode(SDL_TextureAddressMode uMode, SDL_TextureAddressMode vMode)
    {
        return SDL_SetRenderTextureAddressMode(renderer_, uMode, vMode);
    }

    //! Gets how texture coordinates outside 0 to 1 are handled in drawGeometry.
    //!
    //! @param	uMode,vMode		Receive the horizontal and vertical address modes
    bool getTextureAddressMode(SDL_TextureAddressMode &uMode, SDL_TextureAddressMode &vMode) const
    {
        return SDL_GetRenderTextureAddressMode(renderer_, &uMode, &vMode);
    }

    //! Sets the scale mode of textures created after this call.
    //!
    //! @param	scaleMode	The scale mode
    bool setDefaultTextureScaleMode(SDL_ScaleMode scaleMode)
    {
        return SDL_SetDefaultTextureScaleMode(renderer_, scaleMode);
    }

    //! Gets the scale mode of new textures.
    //!
    //! @param	scaleMode	Receives the scale mode
    bool getDefaultTextureScaleMode(SDL_ScaleMode &scaleMode) const
    {
        return SDL_GetDefaultTextureScaleMode(renderer_, &scaleMode);
    }

    //! Sets the vertical sync of present.
    //!
    //! @param	vsync	The number of vertical refreshes per present (1 to sync with every refresh),
    //!					SDL_RENDERER_VSYNC_DISABLED, or SDL_RENDERER_VSYNC_ADAPTIVE
    bool setVSync(int vsync) { return SDL_SetRenderVSync(renderer_, vsync); }

    //! Gets the vertical sync of present.
    //!
    //! @param	vsync	Receives the vertical sync (see setVSync)
    bool getVSync(int &vsync) const { return SDL_GetRenderVSync(renderer_, &vsync); }

    //! @}

    //! @name Drawing
    //! These wrap the SDL drawing functions. They draw to the current target, within the viewport and the clip
    //! rectangle. They return false on failure (for example, when no renderer is owned); call SDL_GetError for the
    //! reason. Points, lines and rectangles use the draw color and draw blend mode. Textures use their own color and
    //! alpha modulation and blend mode.
    //! @{

    //! Fills the whole target with the draw color, ignoring the viewport and clip rectangle.
    bool clear() { return SDL_RenderClear(renderer_); }

    //! Draws a point.
    //!
    //! @param	x,y		The location of the point
    bool drawPoint(float x, float y) { return SDL_RenderPoint(renderer_, x, y); }

    //! Draws points.
    //!
    //! @param	points	The points
    //! @param	count	The number of points
    bool drawPoints(SDL_FPoint const *points, int count) { return SDL_RenderPoints(renderer_, points, count); }

    //! Draws a line, including both end points.
    //!
    //! @param	x1,y1	The start of the line
    //! @param	x2,y2	The end of the line
    bool drawLine(float x1, float y1, float x2, float y2) { return SDL_RenderLine(renderer_, x1, y1, x2, y2); }

    //! Draws connected lines.
    //!
    //! @param	points	The points along the lines
    //! @param	count	The number of points
    bool drawLines(SDL_FPoint const *points, int count) { return SDL_RenderLines(renderer_, points, count); }

    //! Draws the outline of a rectangle.
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    bool drawRect(SDL_FRect const *rect) { return SDL_RenderRect(renderer_, rect); }

    //! Draws the outlines of rectangles.
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    bool drawRects(SDL_FRect const *rects, int count) { return SDL_RenderRects(renderer_, rects, count); }

    //! Fills a rectangle.
    //!
    //! @param	rect	The rectangle, or nullptr for the whole target
    bool fillRect(SDL_FRect const *rect) { return SDL_RenderFillRect(renderer_, rect); }

    //! Fills rectangles.
    //!
    //! @param	rects	The rectangles
    //! @param	count	The number of rectangles
    bool fillRects(SDL_FRect const *rects, int count) { return SDL_RenderFillRects(renderer_, rects, count); }

    //! Draws a rectangle of a texture, scaled to fit a rectangle of the target.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle of the texture, or nullptr for the whole texture
    //! @param	dstRect		The rectangle of the target, or nullptr for the whole target
    bool drawTexture(Texture const &texture, SDL_FRect const *srcRect, SDL_FRect const *dstRect)
    {
        return SDL_RenderTexture(renderer_, texture.get(), srcRect, dstRect);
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
        return SDL_RenderTextureRotated(renderer_, texture.get(), srcRect, dstRect, angle, center, flip);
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
        return SDL_RenderTextureAffine(renderer_, texture.get(), srcRect, origin, right, down);
    }

    //! Fills a rectangle of the target by repeating a rectangle of a texture.
    //!
    //! @param	texture		The texture, created by this renderer
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole texture
    //! @param	scale		The scale applied to each tile (2 doubles its size)
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole target
    bool drawTextureTiled(Texture const &texture, SDL_FRect const *srcRect, float scale, SDL_FRect const *dstRect)
    {
        return SDL_RenderTextureTiled(renderer_, texture.get(), srcRect, scale, dstRect);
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
        return SDL_RenderTexture9Grid(renderer_, texture.get(), srcRect, leftWidth, rightWidth, topHeight,
                                      bottomHeight, scale, dstRect);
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
        return SDL_RenderTexture9GridTiled(renderer_, texture.get(), srcRect, leftWidth, rightWidth, topHeight,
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
        return SDL_RenderGeometry(renderer_, texture.get(), vertices, vertexCount, indices, indexCount);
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
        return SDL_RenderGeometryRaw(renderer_, texture.get(), xy, xyStride, color, colorStride, uv, uvStride,
                                     vertexCount, indices, indexCount, indexSize);
    }

    //! Draws ASCII text with SDL's built-in 8x8 pixel font, in the draw color. It is meant for debugging.
    //!
    //! @param	x,y		The location of the top-left corner of the text
    //! @param	text	The text, in UTF-8. Characters outside ASCII are drawn as a box.
    bool drawDebugText(float x, float y, char const *text) { return SDL_RenderDebugText(renderer_, x, y, text); }

    //! @}

    //! @name Output
    //! These return false on failure (for example, when no renderer is owned); call SDL_GetError for the reason.
    //! @{

    //! Shows what was drawn since the last present.
    //!
    //! @note   The contents of the output are undefined after this. Clear before drawing the next frame.
    bool present() { return SDL_RenderPresent(renderer_); }

    //! Carries out the queued drawing now.
    bool flush();

    //! Returns a copy of pixels of the current target, or a Surface that owns nothing on failure.
    //!
    //! @param	rect	The rectangle to copy, relative to the viewport, or nullptr for the whole viewport
    //! @note   This is slow. Call it before present, which leaves the output undefined.
    [[nodiscard]] Surface readPixels(SDL_Rect const *rect = nullptr) const
    {
        return Surface(SDL_RenderReadPixels(renderer_, rect));
    }

    //! @}

  private:
    // Destroys a renderer, if there is one. SDL_DestroyRenderer(nullptr) would set SDL's error message.
    static void destroy(SDL_Renderer *renderer) noexcept;

    SDL_Renderer *renderer_ = nullptr; // The owned renderer
};

} // namespace Sdlx
