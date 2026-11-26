#pragma once

#include "IOStream.h"
#include "Lifetime.h"
#include "Palette.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace Sdlx
{

//! A wrapper for an SDL_Surface, in one of three kinds.
//
//! An empty Surface has no surface (get is nullptr). A default-constructed or moved-from Surface is empty.
//!
//! An owner holds one reference to an SDL_Surface and releases it with SDL_DestroySurface when the Surface is
//! destroyed, reset or released. SDL frees the surface when its last reference is released. The constructors that
//! take a surface, and share, make owners. Copying an owner adds a reference (using the SDL_Surface's refcount), so
//! the copies share one SDL_Surface: a change made through one, such as to its pixels or color key, is seen through
//! all of them. Use clone for an independent copy. Moving a Surface transfers its reference without changing the
//! count. share adds a reference to a surface that something else already owns.
//!
//! A borrowed handle, made by borrow, observes a surface without owning a reference: it never touches the count. It
//! reads as empty (get is nullptr) once SDL frees the surface, by any path, including SDL_Quit. Copies of a borrowed
//! handle are borrowed handles.
//!
//! After SDL_Quit, every Surface made before it is empty (get is nullptr), because SDL frees the format data the
//! surface points into. An owner still frees its reference when it is destroyed, reset or released.
//!
//! The wrapper never converts implicitly to SDL_Surface *. Call get to pass the surface to an SDL function, or
//! release to give up the surface.
//!
//! @warning    SDL's reference count is not atomic. Don't copy or destroy Surfaces that share an SDL_Surface on
//!             different threads at the same time.

class Surface
{
  public:
    //! Selects the constructor that copies caller pixels.
    struct CopyPixels
    {
        explicit CopyPixels() = default;
    };
    static constexpr CopyPixels COPY_PIXELS{}; //!< The tag value: Surface s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);

    //! Creates a surface with its own pixel data, cleared to zero. On failure, the Surface is empty; call
    //! SDL_GetError for the reason.
    //!
    //! @param	width,height	The size of the surface
    //! @param	format			The pixel format
    Surface(int width, int height, SDL_PixelFormat format) : Surface(SDL_CreateSurface(width, height, format)) {}

    //! Creates a surface that uses existing pixel data. On failure, the Surface is empty; call SDL_GetError for
    //! the reason.
    //!
    //! @param	width,height	The size of the surface
    //! @param	format			The pixel format of the data
    //! @param	pixels			The pixel data, or nullptr to set it later
    //! @param	pitch			The distance in bytes between rows, including padding, or 0 if pixels is nullptr
    //! @warning    The pixel data is not copied, and the Surface doesn't free it. The data must outlive the surface,
    //!             including any references to the surface that SDL or other code holds. To own a copy of the pixels
    //!             instead, use COPY_PIXELS (a constructor that copies the pixels).
    Surface(int width, int height, SDL_PixelFormat format, void *pixels, int pitch)
        : Surface(SDL_CreateSurfaceFrom(width, height, format, pixels, pitch))
    {
    }

    //! Creates a surface with its own copy of existing pixel data. This is the owning alternative to
    //! Surface(width, height, format, pixels, pitch). Usage: Surface s(Surface::COPY_PIXELS, w, h, format, pixels,
    //! pitch); The pixels are not referenced after the constructor returns. On failure, the Surface is empty; call
    //! SDL_GetError for the reason.
    //!
    //! @param	width,height	The size of the surface
    //! @param	format			The pixel format of the data
    //! @param	pixels			The pixel data to copy
    //! @param	pitch			The caller's distance in bytes between rows, at least the size of a row
    Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept;

    //! Takes ownership of a reference to a surface. If surface is nullptr, the Surface is empty and no SDL function
    //! is called. If SDL has no current session (see SDL_GetError), the surface is destroyed and the Surface is empty.
    //!
    //! @param  surface		The surface to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroySurface.
    //! @warning   Never pass a window's surface (SDL_GetWindowSurface): SDL never drops a reference added to it, so
    //!            it leaks and its pixels dangle. Use borrow.
    //! @warning   The surface must not have been created before an SDL_Quit.
    explicit Surface(SDL_Surface *surface = nullptr) noexcept;

    //! Adds a reference to a surface and returns an owner of that reference. The result is empty if surface is
    //! nullptr or SDL has no current session.
    //!
    //! @param	surface		The surface to share. It may be nullptr.
    //! @warning   Never pass a window's surface (SDL_GetWindowSurface): SDL never drops a reference added to it, so
    //!            it leaks and its pixels dangle. Use borrow.
    //! @warning   The surface must not have been created before an SDL_Quit.
    [[nodiscard]] static Surface share(SDL_Surface *surface) noexcept;

    //! Returns a handle that observes a surface without owning a reference. It never touches the reference count, and
    //! reads as empty once SDL frees the surface. The result is empty if surface is nullptr or on failure.
    //!
    //! @param	surface		The surface to observe. It may be nullptr.
    //! @warning   The surface must not have been created before an SDL_Quit.
    [[nodiscard]] static Surface borrow(SDL_Surface *surface) noexcept;

    //! Destructor. An owner releases its reference, even after SDL_Quit.
    ~Surface();

    //! Copy constructor. A copy of an owner adds a reference; a copy of a borrowed handle is borrowed. The copy is
    //! empty if other is empty or an owner after SDL_Quit.
    //!
    //! @param	other	The Surface to copy
    //! @note   The copy shares the other Surface's SDL_Surface.
    Surface(Surface const &other) noexcept;

    //! Copy-assignment operator.
    //!
    //! @param	other	The Surface to copy
    //! @note   The copy shares the other Surface's SDL_Surface.
    Surface &operator=(Surface const &other) noexcept;

    //! Move constructor. The other Surface is left empty.
    //!
    //! @param	other	The Surface to move from
    Surface(Surface &&other) noexcept;

    //! Move-assignment operator. The other Surface is left empty.
    //!
    //! @param	other	The Surface to move from
    Surface &operator=(Surface &&other) noexcept;

    //! Returns the surface, or nullptr if there is none. It is nullptr after SDL_Quit (owner) or once SDL freed a
    //! borrowed surface.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroySurface on it.
    SDL_Surface *get() const noexcept
    {
        if (state_ != nullptr)
        {
            return state_->alive() ? surface_ : nullptr;
        }
        return detail::isCurrentSession(session_) ? surface_ : nullptr;
    }

    //! Returns true if this is an owner of a reference to a surface that is still usable.
    bool owns() const noexcept { return get() != nullptr && state_ == nullptr; }

    //! Releases the surface and returns it, or nullptr if there is none. Afterwards the Surface is empty.
    //!
    //! @note   For an owner, ownership is transferred: the caller must call SDL_DestroySurface on the returned
    //!         pointer. For a borrowed handle, the returned pointer carries no reference. After SDL_Quit, an owner
    //!         frees its reference and returns nullptr.
    SDL_Surface *release() noexcept;

    //! Gains ownership of a new SDL_Surface, releasing the old one if there is one. Does nothing if this is an
    //! owner of the surface already.
    //!
    //! @param	surface		The SDL_Surface to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_DestroySurface.
    //! @warning   Never pass a window's surface (SDL_GetWindowSurface); use borrow.
    //! @warning   The surface must not have been created before an SDL_Quit.
    void reset(SDL_Surface *surface = nullptr) noexcept;

    //! Exchanges the surfaces of two Surfaces.
    //!
    //! @param	other		The Surface to exchange with
    void swap(Surface &other) noexcept;

    //! Exchanges the surfaces of two Surfaces. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Surfaces to exchange
    friend void swap(Surface &a, Surface &b) noexcept { a.swap(b); }

    //! Returns true if a surface is available (get is not nullptr).
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Accesses the members of the SDL_Surface.
    //!
    //! @warning    The behavior is undefined if get is nullptr.
    SDL_Surface *operator->() const noexcept;

    //! @name Surface values
    //! These wrap the SDL_Surface get and set functions. A function that returns bool returns false on failure
    //! (for example, when no surface is owned); call SDL_GetError for the reason.
    //! @{

    //! Sets or clears the color key.
    //! 
    //! @param	enabled		true to set the color key, false to clear it
    //! @param	key			The color key, a pixel value in the surface's format (see SDL_MapSurfaceRGB)
    bool setColorKey(bool enabled, Uint32 key)
    {
        return SDL_SetSurfaceColorKey(get(), enabled, key);
    }

    //! Returns true if the surface has a color key.
    bool hasColorKey() const
    {
        return SDL_SurfaceHasColorKey(get());
    }

    //! Gets the color key.
    //! 
    //! @param	key		Receives the color key
    //! @return false if the surface has no color key.
    bool getColorKey(Uint32 &key) const
    {
        return SDL_GetSurfaceColorKey(get(), &key);
    }

    //! Sets the color modulation used in blits.
    //!
    //! @param	r,g,b	The values multiplied into each color component
    bool setColorMod(Uint8 r, Uint8 g, Uint8 b)
    {
        return SDL_SetSurfaceColorMod(get(), r, g, b);
    }

    //! Gets the color modulation used in blits.
    //!
    //! @param	r,g,b	Receive the values multiplied into each color component
    bool getColorMod(Uint8 &r, Uint8 &g, Uint8 &b) const
    {
        return SDL_GetSurfaceColorMod(get(), &r, &g, &b);
    }

    //! Sets the alpha modulation used in blits.
    //!
    //! @param	alpha	The value multiplied into the alpha component
    bool setAlphaMod(Uint8 alpha)
    {
        return SDL_SetSurfaceAlphaMod(get(), alpha);
    }

    //! Gets the alpha modulation used in blits.
    //!
    //! @param	alpha	Receives the value multiplied into the alpha component
    bool getAlphaMod(Uint8 &alpha) const
    {
        return SDL_GetSurfaceAlphaMod(get(), &alpha);
    }

    //! Sets the blend mode used in blits.
    //!
    //! @param	blendMode	The blend mode
    bool setBlendMode(SDL_BlendMode blendMode)
    {
        return SDL_SetSurfaceBlendMode(get(), blendMode);
    }

    //! Gets the blend mode used in blits.
    //!
    //! @param	blendMode	Receives the blend mode
    bool getBlendMode(SDL_BlendMode &blendMode) const
    {
        return SDL_GetSurfaceBlendMode(get(), &blendMode);
    }

    //! Sets the clip rectangle for blits to this surface.
    //! 
    //! @param	rect	The clip rectangle, or nullptr to clip to the whole surface
    //! @return false, if the rectangle doesn't intersect the surface.
    bool setClipRect(SDL_Rect const *rect)
    {
        return SDL_SetSurfaceClipRect(get(), rect);
    }

    //! Gets the clip rectangle for blits to this surface.
    //!
    //! @param	rect	Receives the clip rectangle
    bool getClipRect(SDL_Rect &rect) const
    {
        return SDL_GetSurfaceClipRect(get(), &rect);
    }

    //! Enables or disables RLE acceleration.
    //!
    //! @param	enabled		true to enable RLE acceleration
    //! @note	With SDL3, an RLE surface with an alpha channel ignores its color key when blitted.
    bool setRLE(bool enabled)
    {
        return SDL_SetSurfaceRLE(get(), enabled);
    }

    //! Returns true if RLE acceleration is enabled.
    bool hasRLE() const
    {
        return SDL_SurfaceHasRLE(get());
    }

    //! Sets the colorspace.
    //!
    //! @param	colorspace	The colorspace
    bool setColorspace(SDL_Colorspace colorspace)
    {
        return SDL_SetSurfaceColorspace(get(), colorspace);
    }

    //! Returns the colorspace, or SDL_COLORSPACE_UNKNOWN if no SDL_Surface is owned.
    SDL_Colorspace getColorspace() const
    {
        return SDL_GetSurfaceColorspace(get());
    }

    //! Creates a palette for an indexed surface, replacing any palette it has, and returns it, or a Palette that
    //! owns nothing on failure.
    //!
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It holds its own reference, so it stays valid if the surface is destroyed or its palette replaced.
    Palette createPalette() { return Palette::share(SDL_CreateSurfacePalette(get())); }

    //! Sets the palette of an indexed surface.
    //!
    //! @param	palette		The palette, or a Palette that owns nothing to remove the current palette
    //! @note   The surface adds its own reference to the palette, so the Palette may be destroyed afterward.
    bool setPalette(Palette const &palette) { return SDL_SetSurfacePalette(get(), palette.get()); }

    //! Returns the palette, or a Palette that owns nothing if there is none.
    //!
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It holds its own reference, so it stays valid if the surface is destroyed or its palette replaced.
    Palette getPalette() const { return Palette::share(SDL_GetSurfacePalette(get())); }

    //! Adds an alternate version of the image.
    //!
    //! @param	image	The alternate image. It must not be empty or a borrowed handle.
    //! @note   The surface adds its own reference to the image. A borrowed image is refused, because it may be a
    //!         window's surface, which must never gain a reference. clone() a borrowed surface to use it as an
    //!         alternate image.
    bool addAlternateImage(Surface const &image)
    {
        if (image.get() == nullptr)
        {
            return SDL_InvalidParamError("image");
        }
        if (!image.owns())
        {
            return SDL_SetError("A borrowed Surface can't be an alternate image");
        }
        return SDL_AddSurfaceAlternateImage(get(), image.get());
    }

    //! Returns true if the surface has alternate images.
    bool hasAlternateImages() const
    {
        return SDL_SurfaceHasAlternateImages(get());
    }

    //! Removes all alternate images.
    //! 
    //! @note The surface releases its references to the alternate images.
    void removeAlternateImages()
    {
        SDL_RemoveSurfaceAlternateImages(get());
    }

    //! Returns the surface image followed by its alternate images. Element 0 is this surface, then its alternate
    //! images. Each element shares its surface (element 0 is a borrowed handle if this Surface is one). The vector is
    //! empty on failure.
    std::vector<Surface> getImages() const noexcept;

    //! Returns the surface's properties as a borrowed `Properties` (it never destroys them; they are destroyed with the
    //! surface), or an empty `Properties` if there is no surface.
    Properties getProperties() const
    {
        return Properties::borrow(SDL_GetSurfaceProperties(get()));
    }

    //! @}

    //! @name Pixel access
    //! These wrap the SDL_Surface pixel functions. The read and write functions lock the surface themselves if
    //! necessary, so they don't need a Lock. A function that returns bool returns false on failure (for example,
    //! when no surface is owned or the coordinates are outside the surface); call SDL_GetError for the reason.
    //! @{

    //! Returns the pixel value of an opaque color in the surface's format.
    //!
    //! @param	r,g,b	The color components
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    Uint32 mapRGB(Uint8 r, Uint8 g, Uint8 b) const
    {
        return SDL_MapSurfaceRGB(get(), r, g, b);
    }

    //! Returns the pixel value of a color in the surface's format.
    //!
    //! @param	r,g,b,a		The color components
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    Uint32 mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a) const
    {
        return SDL_MapSurfaceRGBA(get(), r, g, b, a);
    }

    //! Reads the color of a pixel.
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		Receive the color components
    bool readPixel(int x, int y, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const
    {
        return SDL_ReadSurfacePixel(get(), x, y, &r, &g, &b, &a);
    }

    //! Reads the color of a pixel, as components from 0 to 1.
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		Receive the color components
    bool readPixelFloat(int x, int y, float &r, float &g, float &b, float &a) const
    {
        return SDL_ReadSurfacePixelFloat(get(), x, y, &r, &g, &b, &a);
    }

    //! Writes the color of a pixel.
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		The color components
    bool writePixel(int x, int y, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        return SDL_WriteSurfacePixel(get(), x, y, r, g, b, a);
    }

    //! Writes the color of a pixel, as components from 0 to 1.
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		The color components
    bool writePixelFloat(int x, int y, float r, float g, float b, float a)
    {
        return SDL_WriteSurfacePixelFloat(get(), x, y, r, g, b, a);
    }

    //! @}

    //! @name Changing the surface
    //! These wrap the SDL functions that change a surface in place. They return false on failure (for example,
    //! when no surface is owned); call SDL_GetError for the reason.
    //! @{

    //! Fills a rectangle with a color. The fill is clipped to the clip rectangle.
    //!
    //! @param	rect	The rectangle to fill, or nullptr to fill the whole surface
    //! @param	color	The color, a pixel value in the surface's format (see mapRGB)
    bool fillRect(SDL_Rect const *rect, Uint32 color)
    {
        return SDL_FillSurfaceRect(get(), rect, color);
    }

    //! Fills rectangles with a color. The fills are clipped to the clip rectangle.
    //!
    //! @param	rects	The rectangles to fill
    //! @param	count	The number of rectangles
    //! @param	color	The color, a pixel value in the surface's format (see mapRGB)
    bool fillRects(SDL_Rect const *rects, int count, Uint32 color)
    {
        return SDL_FillSurfaceRects(get(), rects, count, color);
    }

    //! Fills the whole surface with a color, ignoring the clip rectangle.
    //!
    //! @param	r,g,b,a		The color components, from 0 to 1. Values above 1 are allowed for HDR surfaces.
    bool clear(float r, float g, float b, float a)
    {
        return SDL_ClearSurface(get(), r, g, b, a);
    }

    //! Flips the image.
    //!
    //! @param	flipMode	The direction to flip
    bool flip(SDL_FlipMode flipMode)
    {
        return SDL_FlipSurface(get(), flipMode);
    }

    //! Multiplies the color components of each pixel by its alpha.
    //!
    //! @param	linear	true to convert from sRGB to linear space before multiplying, and back afterward
    bool premultiplyAlpha(bool linear)
    {
        return SDL_PremultiplySurfaceAlpha(get(), linear);
    }

    //! @}

    //! @name Blitting
    //! These wrap the SDL blit functions, with this surface as the destination. They return false on failure (for
    //! example, when either Surface owns nothing, or either surface is locked); call SDL_GetError for the reason.
    //!
    //! The source's blend mode, color key, color and alpha modulation apply, except for stretch, which copies the
    //! pixels. This surface's clip rectangle applies to all of them except the unchecked blits.
    //! @{

    //! Copies a rectangle of a source surface to a location in this surface, converting the format if needed.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The location in this surface (the width and height are ignored), or nullptr for (0, 0)
    bool blit(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurface(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to this surface, skipping the clipping and checks that blit does.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy. It must not be nullptr.
    //! @param	dstRect		The rectangle in this surface. It must not be nullptr.
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    bool blitUnchecked(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceUnchecked(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to a rectangle in this surface, scaling it to fit and converting the
    //! format if needed.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The rectangle in this surface, or nullptr for the whole surface
    //! @param	scaleMode	How to scale
    bool blitScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, SDL_ScaleMode scaleMode)
    {
        return SDL_BlitSurfaceScaled(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Copies and scales a rectangle of a source surface to this surface, skipping the clipping and checks that
    //! blitScaled does.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy. It must not be nullptr.
    //! @param	dstRect		The rectangle in this surface. It must not be nullptr.
    //! @param	scaleMode	How to scale
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    bool blitUncheckedScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect,
                             SDL_ScaleMode scaleMode)
    {
        return SDL_BlitSurfaceUncheckedScaled(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Copies the pixels of a rectangle of a source surface to a rectangle in this surface, scaling them to fit.
    //! Unlike blitScaled, it doesn't blend or apply a color key or modulation.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The rectangle in this surface, or nullptr for the whole surface
    //! @param	scaleMode	How to scale
    bool stretch(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, SDL_ScaleMode scaleMode)
    {
        return SDL_StretchSurface(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Fills a rectangle in this surface by repeating a rectangle of a source surface.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole source
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole surface
    bool blitTiled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceTiled(src.get(), srcRect, get(), dstRect);
    }

    //! Fills a rectangle in this surface by scaling and repeating a rectangle of a source surface.
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole source
    //! @param	scale		The scale applied to each tile (2 doubles its size)
    //! @param	scaleMode	How to scale
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole surface
    bool blitTiledWithScale(Surface const &src, SDL_Rect const *srcRect, float scale, SDL_ScaleMode scaleMode,
                            SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceTiledWithScale(src.get(), srcRect, scale, scaleMode, get(), dstRect);
    }

    //! Draws a rectangle of a source surface as a 9-grid into a rectangle in this surface. The corners keep their
    //! size (times scale), the edges are stretched along their length, and the center is stretched to fill the
    //! rest.
    //!
    //! @param	src				The source surface
    //! @param	srcRect			The rectangle to use as the 9-grid, or nullptr for the whole source
    //! @param	leftWidth		The width of the left corners in srcRect
    //! @param	rightWidth		The width of the right corners in srcRect
    //! @param	topHeight		The height of the top corners in srcRect
    //! @param	bottomHeight	The height of the bottom corners in srcRect
    //! @param	scale			The scale applied to the corners, or 0 for no scaling
    //! @param	scaleMode		How to scale
    //! @param	dstRect			The rectangle to fill, or nullptr for the whole surface
    bool blit9Grid(Surface const &src, SDL_Rect const *srcRect, int leftWidth, int rightWidth, int topHeight,
                   int bottomHeight, float scale, SDL_ScaleMode scaleMode, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurface9Grid(src.get(), srcRect, leftWidth, rightWidth, topHeight, bottomHeight, scale,
                                    scaleMode, get(), dstRect);
    }

    //! @}

    //! @name New surfaces
    //! These wrap the SDL functions that make a new surface from this one. This surface is unchanged. Each returns
    //! a new Surface that owns the result, or a Surface that owns nothing on failure (for example, when this
    //! Surface owns nothing); call SDL_GetError for the reason.
    //! @{

    //! Returns a copy of this surface.
    //!
    //! @note   The copy shares this surface's alternate images.
    [[nodiscard]] Surface clone() const { return Surface(SDL_DuplicateSurface(get())); }

    //! Returns a copy of this surface in another pixel format.
    //!
    //! @param	format	The pixel format of the copy
    //! @note   A surface converted to the format of the surface it will be blitted to blits faster. The copy shares
    //!         this surface's alternate images.
    [[nodiscard]] Surface converted(SDL_PixelFormat format) const
    {
        return Surface(SDL_ConvertSurface(get(), format));
    }

    //! Returns a copy of this surface in another pixel format and colorspace.
    //!
    //! @param	format		The pixel format of the copy
    //! @param	palette		The palette to map colors to for an indexed format, or an empty Palette
    //! @param	colorspace	The colorspace of the copy
    //! @param	props		Additional color properties, or an empty `Properties` for none.
    //! @note   The copy shares this surface's alternate images.
    [[nodiscard]] Surface converted(SDL_PixelFormat format, Palette const &palette, SDL_Colorspace colorspace,
                                    Properties const &props) const
    {
        return Surface(SDL_ConvertSurfaceAndColorspace(get(), format, palette.get(), colorspace, props.get()));
    }

    //! Returns a copy of this surface scaled to a new size.
    //!
    //! @param	width,height	The size of the copy
    //! @param	scaleMode		How to scale
    [[nodiscard]] Surface scaled(int width, int height, SDL_ScaleMode scaleMode) const
    {
        return Surface(SDL_ScaleSurface(get(), width, height, scaleMode));
    }

    //! Returns a copy of this surface rotated clockwise.
    //!
    //! @param	angle	The angle in degrees. A negative angle rotates counterclockwise.
    //! @note   Unless the angle is a multiple of 90 degrees, the copy is larger, to hold the rotated image. The
    //!         corners are filled with the color key, if there is one, or transparent white.
    [[nodiscard]] Surface rotated(float angle) const { return Surface(SDL_RotateSurface(get(), angle)); }

    //! @}

    //! @name Pixel conversion
    //! These convert and premultiply blocks of pixels in caller memory, without a surface. They return false on
    //! failure; call SDL_GetError for the reason.
    //! @{

    //! Converts a block of pixels from one format to another. A negative width, height or pitch is refused with
    //! `Parameter 'width' is invalid` (or height, src_pitch, dst_pitch) before SDL is called, because SDL checks none
    //! of them and its copy loops overrun or never end. A null buffer or zero pitch is refused by SDL.
    //!
    //! @param	width,height	The size of the block in pixels
    //! @param	srcFormat		The format of the source pixels
    //! @param	src				The source pixels
    //! @param	srcPitch		The bytes per row of the source
    //! @param	dstFormat		The format of the destination pixels
    //! @param	dst				The destination pixels
    //! @param	dstPitch		The bytes per row of the destination
    //! @return True on success, false on failure
    //! @warning src and dst must hold `height` rows of their pitch; SDL can't check buffer sizes.
    static bool convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch, SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept;

    //! Converts a block of pixels from one format and colorspace to another. A negative width, height or pitch is
    //! refused with `Parameter 'width' is invalid` (or height, src_pitch, dst_pitch) before SDL is called, because SDL
    //! checks none of them and its copy loops overrun or never end. A null buffer or zero pitch is refused by SDL.
    //!
    //! @param	width,height	The size of the block in pixels
    //! @param	srcFormat		The format of the source pixels
    //! @param	srcColorspace	The colorspace of the source, or SDL_COLORSPACE_UNKNOWN for the format's default
    //! @param	srcProperties	Extra properties for the source, or an empty Properties
    //! @param	src				The source pixels
    //! @param	srcPitch		The bytes per row of the source
    //! @param	dstFormat		The format of the destination pixels
    //! @param	dstColorspace	The colorspace of the destination, or SDL_COLORSPACE_UNKNOWN for the format's default
    //! @param	dstProperties	Extra properties for the destination, or an empty Properties
    //! @param	dst				The destination pixels
    //! @param	dstPitch		The bytes per row of the destination
    //! @return True on success, false on failure
    //! @warning src and dst must hold `height` rows of their pitch; SDL can't check buffer sizes.
    static bool convertPixelsAndColorspace(int width, int height, SDL_PixelFormat srcFormat, SDL_Colorspace srcColorspace, Properties const &srcProperties, void const *src, int srcPitch, SDL_PixelFormat dstFormat, SDL_Colorspace dstColorspace, Properties const &dstProperties, void *dst, int dstPitch) noexcept;

    //! Premultiplies the alpha of a block of pixels. src and dst may be the same buffer. A negative width, height or
    //! pitch is refused with `Parameter 'width' is invalid` (or height, src_pitch, dst_pitch) before SDL is called,
    //! because SDL checks none of them and its copy loops overrun or never end. A null buffer or zero pitch is refused
    //! by SDL.
    //!
    //! @param	width,height	The size of the block in pixels
    //! @param	srcFormat		The format of the source pixels
    //! @param	src				The source pixels
    //! @param	srcPitch		The bytes per row of the source
    //! @param	dstFormat		The format of the destination pixels
    //! @param	dst				The destination pixels
    //! @param	dstPitch		The bytes per row of the destination
    //! @param	linear			True to premultiply in linear space
    //! @return True on success, false on failure
    //! @warning src and dst must hold `height` rows of their pitch; SDL can't check buffer sizes.
    static bool premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch, SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept;

    //! @}

    //! @name Loading and saving
    //! These wrap SDL's own BMP and PNG functions; they don't use SDL3_image. A load function returns a Surface that
    //! owns nothing on failure, and a save function returns false; call SDL_GetError for the reason.
    //! A function that takes an `IOStream &` leaves the stream open, and one that takes an `IOStream &&` closes it
    //! afterwards, even if it fails.
    //! @{

    //! Loads a BMP or PNG file.
    //!
    //! @param	file	The file to load
    [[nodiscard]] static Surface load(char const *file) { return Surface(SDL_LoadSurface(file)); }

    //! Loads a BMP or PNG image from a stream, leaving the stream open.
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    [[nodiscard]] static Surface load(IOStream &src) { return Surface(SDL_LoadSurface_IO(src.get(), false)); }

    //! Loads a BMP or PNG image from a stream, then closes the stream, even if loading fails.
    //!
    //! @param	src	The stream to read from; it is closed afterwards (a borrowed stream is left open)
    [[nodiscard]] static Surface load(IOStream &&src);

    //! Loads a BMP file.
    //!
    //! @param	file	The file to load
    [[nodiscard]] static Surface loadBMP(char const *file) { return Surface(SDL_LoadBMP(file)); }

    //! Loads a BMP image from a stream, leaving the stream open.
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    [[nodiscard]] static Surface loadBMP(IOStream &src) { return Surface(SDL_LoadBMP_IO(src.get(), false)); }

    //! Loads a BMP image from a stream, then closes the stream, even if loading fails.
    //!
    //! @param	src	The stream to read from; it is closed afterwards (a borrowed stream is left open)
    [[nodiscard]] static Surface loadBMP(IOStream &&src);

    //! Loads a PNG file.
    //!
    //! @param	file	The file to load
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    [[nodiscard]] static Surface loadPNG(char const *file) { return Surface(SDL_LoadPNG(file)); }

    //! Loads a PNG image from a stream, leaving the stream open.
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    [[nodiscard]] static Surface loadPNG(IOStream &src) { return Surface(SDL_LoadPNG_IO(src.get(), false)); }

    //! Loads a PNG image from a stream, then closes the stream, even if loading fails.
    //!
    //! @param	src	The stream to read from; it is closed afterwards (a borrowed stream is left open)
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    [[nodiscard]] static Surface loadPNG(IOStream &&src);

    //! Saves the surface to a BMP file.
    //!
    //! @param	file	The file to save to
    //! @note   24-bit, 32-bit and 8-bit paletted surfaces are saved as they are. Other formats are converted to 24-bit,
    //!         or to 32-bit if they have alpha or a color key. YUV and 1-bit and 4-bit paletted formats can't be saved.
    bool saveBMP(char const *file) const { return SDL_SaveBMP(get(), file); }

    //! Saves the surface as a BMP image to a stream, leaving the stream open.
    //!
    //! @param	dst	The stream to write to; it is left open, at the position after what was written
    bool saveBMP(IOStream &dst) const { return SDL_SaveBMP_IO(get(), dst.get(), false); }

    //! Saves the surface as a BMP image to a stream, then closes the stream, even if saving fails.
    //!
    //! @param	dst	The stream to write to; it is closed afterwards (a borrowed stream is left open)
    //! @return true if the surface was saved and the stream was closed; false if either failed
    //! @note   The stream is closed even when SDL fails before writing anything: SDL_SaveBMP_IO returns without closing
    //!         it when the surface is invalid or can't be converted.
    bool saveBMP(IOStream &&dst) const;

    //! Saves the surface to a PNG file.
    //!
    //! @param	file	The file to save to
    bool savePNG(char const *file) const { return SDL_SavePNG(get(), file); }

    //! Saves the surface as a PNG image to a stream, leaving the stream open.
    //!
    //! @param	dst	The stream to write to; it is left open, at the position after what was written
    bool savePNG(IOStream &dst) const { return SDL_SavePNG_IO(get(), dst.get(), false); }

    //! Saves the surface as a PNG image to a stream, then closes the stream, even if saving fails.
    //!
    //! @param	dst	The stream to write to; it is closed afterwards (a borrowed stream is left open)
    //! @return true if the surface was saved and the stream was closed; false if either failed
    bool savePNG(IOStream &&dst) const;

    //! @}

    class Lock;

    //! Locks the surface, if it must be locked, for the lifetime of the returned Lock.
    //!
    //! @return A Lock on this Surface: `auto lock = surface.lock();`
    //! @warning    Keep the result. A discarded Lock unlocks the surface at the end of the statement.
    [[nodiscard]] Lock lock() &;

    //! Deleted: a temporary Surface would be destroyed at the end of the statement, leaving the Lock dangling.
    Lock lock() && = delete;

  private:
    //! Makes a borrowed handle.
    //!
    //! @param	surface		The surface to observe
    //! @param	state		The surface's state block
    Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept;

    SDL_Surface *surface_ = nullptr;             //!< The surface; nullptr if empty.
    std::uint64_t session_ = 0;                  //!< Owner only: the session its reference was taken in.
    std::shared_ptr<detail::ObjectState> state_; //!< Borrowed only: the surface's state block; nullptr for an owner.
};

//! A lock on a Surface's pixels, held for the lifetime of the Lock.
//
//! A Lock makes the pixels of a surface safe to access directly. The constructor locks the surface only if
//! SDL_MUSTLOCK says it must be locked, and the destructor unlocks it only if the constructor locked it. Locks
//! nest, so a surface stays locked until its last Lock is destroyed. A Lock can't be copied or moved.
//!
//! The Lock keeps its own copy of the Surface (a share for an owner, which adds a reference while the Lock exists),
//! so the Surface may be reset, moved or destroyed meanwhile. The Lock reads as false after SDL_Quit and once a
//! borrowed subject's surface is freed.
//!
//! @warning    Don't blit to or from a locked surface; SDL fails the blit.
//! @warning    Pointers to the pixels must not be used after the Lock is destroyed.

class Surface::Lock
{
  public:
    //! Locks the surface, if it must be locked.
    //!
    //! @param	surface		The Surface to lock. It may own nothing, in which case the Lock is not valid.
    explicit Lock(Surface &surface) noexcept;

    //! Unlocks the surface, if the constructor locked it.
    ~Lock();

    Lock(Lock const &) = delete;
    Lock &operator=(Lock const &) = delete;

    //! Returns true if the lock succeeded.
    explicit operator bool() const noexcept { return static_cast<bool>(surface_); }

  private:
    Surface surface_; //!< A copy of the locked Surface (a share, or a borrowed copy); empty if not valid.
    bool locked_ = false; //!< True if the constructor called SDL_LockSurface.
};

inline Surface::Lock Surface::lock() & { return Lock(*this); }

} // namespace Sdlx
