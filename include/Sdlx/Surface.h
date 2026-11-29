#pragma once

#include "IOStream.h"
#include "Palette.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
} // namespace detail

//! A wrapper for an SDL_Surface, in one of three kinds.
//!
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
//! After SDL_Quit, every Surface made before it is empty (get is nullptr). An owner still frees its reference when it
//! is destroyed, reset or released.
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
        //! Creates the tag.
        explicit CopyPixels() = default;
    };
    //! The tag value that selects the constructor that copies caller pixels.
    //!
    //! Usage: `Surface s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);`
    static constexpr CopyPixels COPY_PIXELS{};

    //! Creates a surface with its own pixel data, cleared to zero (wraps SDL_CreateSurface).
    //!
    //! On failure, the Surface is empty; call SDL_GetError for the reason.
    //! @param	width,height	The size of the surface
    //! @param	format			The pixel format
    Surface(int width, int height, SDL_PixelFormat format) : Surface(SDL_CreateSurface(width, height, format)) {}

    //! Creates a surface that uses existing pixel data (wraps SDL_CreateSurfaceFrom).
    //!
    //! On failure, the Surface is empty; call SDL_GetError for the reason.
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

    //! Creates a surface with its own copy of existing pixel data.
    Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept;

    //! Takes ownership of a reference to an SDL_Surface.
    explicit Surface(SDL_Surface *surface = nullptr) noexcept;

    //! Adds a reference to an SDL_Surface and returns an owner of that reference.
    [[nodiscard]] static Surface share(SDL_Surface *surface) noexcept;

    //! Returns a handle that observes an SDL_Surface without owning a reference.
    [[nodiscard]] static Surface borrow(SDL_Surface *surface) noexcept;

    //! Releases the surface's reference (wraps SDL_DestroySurface), if the Surface is an owner.
    ~Surface();

    //! Copies a Surface.
    Surface(Surface const &other) noexcept;

    //! Assigns a Surface by copying it.
    Surface &operator=(Surface const &other) noexcept;

    //! Moves a Surface, leaving the other Surface empty.
    Surface(Surface &&other) noexcept;

    //! Move-assigns a Surface, leaving the other Surface empty.
    Surface &operator=(Surface &&other) noexcept;

    //! Returns the surface.
    SDL_Surface *get() const noexcept;

    //! Returns true if this is an owner of a reference to a surface that is still usable.
    //! @return True if the Surface owns a usable surface.
    bool owns() const noexcept { return get() != nullptr && state_ == nullptr; }

    //! Releases the surface and returns it.
    SDL_Surface *release() noexcept;

    //! Gains ownership of a new SDL_Surface, releasing the old one if there is one.
    void reset(SDL_Surface *surface = nullptr) noexcept;

    //! Exchanges the surfaces of two Surfaces.
    void swap(Surface &other) noexcept;

    //! Exchanges the surfaces of two Surfaces. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Surfaces to exchange
    friend void swap(Surface &a, Surface &b) noexcept { a.swap(b); }

    //! Returns true if a surface is available (get is not nullptr).
    //! @return True if get is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Accesses the members of the SDL_Surface.
    SDL_Surface *operator->() const noexcept;

    //! @name Surface values
    //! These wrap the SDL_Surface get and set functions. A function that returns bool returns false on failure
    //! (for example, when no surface is owned); call SDL_GetError for the reason.
    //! @{

    //! Sets or clears the color key (wraps SDL_SetSurfaceColorKey).
    //! 
    //! @param	enabled		true to set the color key, false to clear it
    //! @param	key			The color key, a pixel value in the surface's format (see SDL_MapSurfaceRGB)
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool setColorKey(bool enabled, Uint32 key)
    {
        return SDL_SetSurfaceColorKey(get(), enabled, key);
    }

    //! Returns true if the surface has a color key (wraps SDL_SurfaceHasColorKey).
    //! @return True if the surface has a color key.
    bool hasColorKey() const
    {
        return SDL_SurfaceHasColorKey(get());
    }

    //! Gets the color key (wraps SDL_GetSurfaceColorKey).
    //! 
    //! @param	key		Receives the color key
    //! @return false if the surface has no color key.
    bool getColorKey(Uint32 &key) const
    {
        return SDL_GetSurfaceColorKey(get(), &key);
    }

    //! Sets the color modulation used in blits (wraps SDL_SetSurfaceColorMod).
    //!
    //! @param	r,g,b	The values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool setColorMod(Uint8 r, Uint8 g, Uint8 b)
    {
        return SDL_SetSurfaceColorMod(get(), r, g, b);
    }

    //! Gets the color modulation used in blits (wraps SDL_GetSurfaceColorMod).
    //!
    //! @param	r,g,b	Receive the values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool getColorMod(Uint8 &r, Uint8 &g, Uint8 &b) const
    {
        return SDL_GetSurfaceColorMod(get(), &r, &g, &b);
    }

    //! Sets the alpha modulation used in blits (wraps SDL_SetSurfaceAlphaMod).
    //!
    //! @param	alpha	The value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool setAlphaMod(Uint8 alpha)
    {
        return SDL_SetSurfaceAlphaMod(get(), alpha);
    }

    //! Gets the alpha modulation used in blits (wraps SDL_GetSurfaceAlphaMod).
    //!
    //! @param	alpha	Receives the value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool getAlphaMod(Uint8 &alpha) const
    {
        return SDL_GetSurfaceAlphaMod(get(), &alpha);
    }

    //! Sets the blend mode used in blits (wraps SDL_SetSurfaceBlendMode).
    //!
    //! @param	blendMode	The blend mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool setBlendMode(SDL_BlendMode blendMode)
    {
        return SDL_SetSurfaceBlendMode(get(), blendMode);
    }

    //! Gets the blend mode used in blits (wraps SDL_GetSurfaceBlendMode).
    //!
    //! @param	blendMode	Receives the blend mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool getBlendMode(SDL_BlendMode &blendMode) const
    {
        return SDL_GetSurfaceBlendMode(get(), &blendMode);
    }

    //! Sets the clip rectangle for blits to this surface (wraps SDL_SetSurfaceClipRect).
    //! 
    //! @param	rect	The clip rectangle, or nullptr to clip to the whole surface
    //! @return false, if the rectangle doesn't intersect the surface.
    bool setClipRect(SDL_Rect const *rect)
    {
        return SDL_SetSurfaceClipRect(get(), rect);
    }

    //! Gets the clip rectangle for blits to this surface (wraps SDL_GetSurfaceClipRect).
    //!
    //! @param	rect	Receives the clip rectangle
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool getClipRect(SDL_Rect &rect) const
    {
        return SDL_GetSurfaceClipRect(get(), &rect);
    }

    //! Enables or disables RLE acceleration (wraps SDL_SetSurfaceRLE).
    //!
    //! @param	enabled		true to enable RLE acceleration
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @note	With SDL3, an RLE surface with an alpha channel ignores its color key when blitted.
    bool setRLE(bool enabled)
    {
        return SDL_SetSurfaceRLE(get(), enabled);
    }

    //! Returns true if RLE acceleration is enabled (wraps SDL_SurfaceHasRLE).
    //! @return True if RLE acceleration is enabled.
    bool hasRLE() const
    {
        return SDL_SurfaceHasRLE(get());
    }

    //! Sets the colorspace (wraps SDL_SetSurfaceColorspace).
    //!
    //! @param	colorspace	The colorspace
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool setColorspace(SDL_Colorspace colorspace)
    {
        return SDL_SetSurfaceColorspace(get(), colorspace);
    }

    //! Returns the colorspace (wraps SDL_GetSurfaceColorspace).
    //! @return The colorspace, or SDL_COLORSPACE_UNKNOWN if no SDL_Surface is owned.
    SDL_Colorspace getColorspace() const
    {
        return SDL_GetSurfaceColorspace(get());
    }

    //! Creates a palette for an indexed surface, replacing any palette it has (wraps SDL_CreateSurfacePalette).
    //!
    //! @return The new palette, or a Palette that owns nothing on failure.
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It holds its own reference, so it stays valid if the surface is destroyed or its palette replaced.
    Palette createPalette() { return Palette::share(SDL_CreateSurfacePalette(get())); }

    //! Sets the palette of an indexed surface (wraps SDL_SetSurfacePalette).
    //!
    //! @param	palette		The palette, or a Palette that owns nothing to remove the current palette
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @note   The surface adds its own reference to the palette, so the Palette may be destroyed afterward.
    bool setPalette(Palette const &palette) { return SDL_SetSurfacePalette(get(), palette.get()); }

    //! Returns the palette of the surface (wraps SDL_GetSurfacePalette).
    //!
    //! @return The palette, or a Palette that owns nothing if there is none.
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It holds its own reference, so it stays valid if the surface is destroyed or its palette replaced.
    Palette getPalette() const { return Palette::share(SDL_GetSurfacePalette(get())); }

    //! Adds an alternate version of the image (wraps SDL_AddSurfaceAlternateImage).
    //!
    //! @param	image	The alternate image. It must not be empty or a borrowed handle.
    //! @return True on success, false on failure; call SDL_GetError for the reason.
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

    //! Returns true if the surface has alternate images (wraps SDL_SurfaceHasAlternateImages).
    //! @return True if the surface has alternate images.
    bool hasAlternateImages() const
    {
        return SDL_SurfaceHasAlternateImages(get());
    }

    //! Removes all alternate images (wraps SDL_RemoveSurfaceAlternateImages).
    //! 
    //! @note The surface releases its references to the alternate images.
    void removeAlternateImages()
    {
        SDL_RemoveSurfaceAlternateImages(get());
    }

    //! Returns the surface image followed by its alternate images.
    std::vector<Surface> getImages() const noexcept;

    //! Returns the surface's properties (wraps SDL_GetSurfaceProperties).
    //! @return A borrowed Properties that never destroys them, because SDL destroys them with the surface; empty if
    //!         there is no surface.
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

    //! Returns the pixel value of an opaque color in the surface's format (wraps SDL_MapSurfaceRGB).
    //!
    //! @param	r,g,b	The color components
    //! @return The pixel value.
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    Uint32 mapRGB(Uint8 r, Uint8 g, Uint8 b) const
    {
        return SDL_MapSurfaceRGB(get(), r, g, b);
    }

    //! Returns the pixel value of a color in the surface's format (wraps SDL_MapSurfaceRGBA).
    //!
    //! @param	r,g,b,a		The color components
    //! @return The pixel value.
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    Uint32 mapRGBA(Uint8 r, Uint8 g, Uint8 b, Uint8 a) const
    {
        return SDL_MapSurfaceRGBA(get(), r, g, b, a);
    }

    //! Reads the color of a pixel (wraps SDL_ReadSurfacePixel).
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		Receive the color components
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool readPixel(int x, int y, Uint8 &r, Uint8 &g, Uint8 &b, Uint8 &a) const
    {
        return SDL_ReadSurfacePixel(get(), x, y, &r, &g, &b, &a);
    }

    //! Reads the color of a pixel, as components from 0 to 1 (wraps SDL_ReadSurfacePixelFloat).
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		Receive the color components
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool readPixelFloat(int x, int y, float &r, float &g, float &b, float &a) const
    {
        return SDL_ReadSurfacePixelFloat(get(), x, y, &r, &g, &b, &a);
    }

    //! Writes the color of a pixel (wraps SDL_WriteSurfacePixel).
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		The color components
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool writePixel(int x, int y, Uint8 r, Uint8 g, Uint8 b, Uint8 a)
    {
        return SDL_WriteSurfacePixel(get(), x, y, r, g, b, a);
    }

    //! Writes the color of a pixel, as components from 0 to 1 (wraps SDL_WriteSurfacePixelFloat).
    //!
    //! @param	x,y			The location of the pixel
    //! @param	r,g,b,a		The color components
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool writePixelFloat(int x, int y, float r, float g, float b, float a)
    {
        return SDL_WriteSurfacePixelFloat(get(), x, y, r, g, b, a);
    }

    //! @}

    //! @name Changing the surface
    //! These wrap the SDL functions that change a surface in place. They return false on failure (for example,
    //! when no surface is owned); call SDL_GetError for the reason.
    //! @{

    //! Fills a rectangle with a color, clipped to the clip rectangle (wraps SDL_FillSurfaceRect).
    //!
    //! @param	rect	The rectangle to fill, or nullptr to fill the whole surface
    //! @param	color	The color, a pixel value in the surface's format (see mapRGB)
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool fillRect(SDL_Rect const *rect, Uint32 color)
    {
        return SDL_FillSurfaceRect(get(), rect, color);
    }

    //! Fills rectangles with a color, clipped to the clip rectangle (wraps SDL_FillSurfaceRects).
    //!
    //! @param	rects	The rectangles to fill
    //! @param	count	The number of rectangles
    //! @param	color	The color, a pixel value in the surface's format (see mapRGB)
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool fillRects(SDL_Rect const *rects, int count, Uint32 color)
    {
        return SDL_FillSurfaceRects(get(), rects, count, color);
    }

    //! Fills the whole surface with a color, ignoring the clip rectangle (wraps SDL_ClearSurface).
    //!
    //! @param	r,g,b,a		The color components, from 0 to 1. Values above 1 are allowed for HDR surfaces.
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool clear(float r, float g, float b, float a)
    {
        return SDL_ClearSurface(get(), r, g, b, a);
    }

    //! Flips the image (wraps SDL_FlipSurface).
    //!
    //! @param	flipMode	The direction to flip
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool flip(SDL_FlipMode flipMode)
    {
        return SDL_FlipSurface(get(), flipMode);
    }

    //! Multiplies the color components of each pixel by its alpha (wraps SDL_PremultiplySurfaceAlpha).
    //!
    //! @param	linear	true to convert from sRGB to linear space before multiplying, and back afterward
    //! @return True on success, false on failure; call SDL_GetError for the reason.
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

    //! Copies a rectangle of a source surface to a location in this surface, converting the format if needed
    //! (wraps SDL_BlitSurface).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The location in this surface (the width and height are ignored), or nullptr for (0, 0)
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Surface surface = Surface::loadBMP("sprite.bmp");
    //! SDL_Rect sourceRect{0, 0, 32, 32};
    //! Surface target(64, 64, SDL_PIXELFORMAT_RGBA32);
    //! if (!target.blit(surface, &sourceRect, nullptr))
    //! {
    //!     SDL_Log("Blit failed: %s", SDL_GetError());
    //! }
    //! @endcode
    bool blit(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurface(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to this surface, skipping the clipping and checks that blit does
    //! (wraps SDL_BlitSurfaceUnchecked).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy. It must not be nullptr.
    //! @param	dstRect		The rectangle in this surface. It must not be nullptr.
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    bool blitUnchecked(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceUnchecked(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to a rectangle in this surface, scaling it to fit and converting the
    //! format if needed (wraps SDL_BlitSurfaceScaled).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The rectangle in this surface, or nullptr for the whole surface
    //! @param	scaleMode	How to scale
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool blitScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, SDL_ScaleMode scaleMode)
    {
        return SDL_BlitSurfaceScaled(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Copies and scales a rectangle of a source surface to this surface, skipping the clipping and checks that
    //! blitScaled does (wraps SDL_BlitSurfaceUncheckedScaled).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy. It must not be nullptr.
    //! @param	dstRect		The rectangle in this surface. It must not be nullptr.
    //! @param	scaleMode	How to scale
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    bool blitUncheckedScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect,
                             SDL_ScaleMode scaleMode)
    {
        return SDL_BlitSurfaceUncheckedScaled(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Copies the pixels of a rectangle of a source surface to a rectangle in this surface, scaling them to fit
    //! (wraps SDL_StretchSurface).
    //!
    //! Unlike blitScaled, it doesn't blend or apply a color key or modulation.
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to copy, or nullptr for the whole source
    //! @param	dstRect		The rectangle in this surface, or nullptr for the whole surface
    //! @param	scaleMode	How to scale
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool stretch(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, SDL_ScaleMode scaleMode)
    {
        return SDL_StretchSurface(src.get(), srcRect, get(), dstRect, scaleMode);
    }

    //! Fills a rectangle in this surface by repeating a rectangle of a source surface (wraps SDL_BlitSurfaceTiled).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole source
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole surface
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool blitTiled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceTiled(src.get(), srcRect, get(), dstRect);
    }

    //! Fills a rectangle in this surface by scaling and repeating a rectangle of a source surface
    //! (wraps SDL_BlitSurfaceTiledWithScale).
    //!
    //! @param	src			The source surface
    //! @param	srcRect		The rectangle to repeat, or nullptr for the whole source
    //! @param	scale		The scale applied to each tile (2 doubles its size)
    //! @param	scaleMode	How to scale
    //! @param	dstRect		The rectangle to fill, or nullptr for the whole surface
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool blitTiledWithScale(Surface const &src, SDL_Rect const *srcRect, float scale, SDL_ScaleMode scaleMode,
                            SDL_Rect const *dstRect)
    {
        return SDL_BlitSurfaceTiledWithScale(src.get(), srcRect, scale, scaleMode, get(), dstRect);
    }

    //! Draws a rectangle of a source surface as a 9-grid into a rectangle in this surface (wraps SDL_BlitSurface9Grid).
    //!
    //! The corners keep their size (times scale), the edges are stretched along their length, and the center is
    //! stretched to fill the rest.
    //! @param	src				The source surface
    //! @param	srcRect			The rectangle to use as the 9-grid, or nullptr for the whole source
    //! @param	leftWidth		The width of the left corners in srcRect
    //! @param	rightWidth		The width of the right corners in srcRect
    //! @param	topHeight		The height of the top corners in srcRect
    //! @param	bottomHeight	The height of the bottom corners in srcRect
    //! @param	scale			The scale applied to the corners, or 0 for no scaling
    //! @param	scaleMode		How to scale
    //! @param	dstRect			The rectangle to fill, or nullptr for the whole surface
    //! @return True on success, false on failure; call SDL_GetError for the reason.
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

    //! Returns a copy of this surface (wraps SDL_DuplicateSurface).
    //!
    //! @return The copy, which owns its own pixels.
    //! @note   The copy shares this surface's alternate images.
    [[nodiscard]] Surface clone() const { return Surface(SDL_DuplicateSurface(get())); }

    //! Returns a copy of this surface in another pixel format (wraps SDL_ConvertSurface).
    //!
    //! @param	format	The pixel format of the copy
    //! @return The converted copy.
    //! @note   A surface converted to the format of the surface it will be blitted to blits faster. The copy shares
    //!         this surface's alternate images.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Surface input = Surface::loadBMP("image.bmp");
    //! Surface output = input.converted(SDL_PIXELFORMAT_RGBA32);
    //! if (!output)
    //! {
    //!     SDL_Log("Conversion failed: %s", SDL_GetError());
    //! }
    //! @endcode
    [[nodiscard]] Surface converted(SDL_PixelFormat format) const
    {
        return Surface(SDL_ConvertSurface(get(), format));
    }

    //! Returns a copy of this surface in another pixel format and colorspace (wraps SDL_ConvertSurfaceAndColorspace).
    //!
    //! @param	format		The pixel format of the copy
    //! @param	palette		The palette to map colors to for an indexed format, or an empty Palette
    //! @param	colorspace	The colorspace of the copy
    //! @param	props		Additional color properties, or an empty `Properties` for none.
    //! @return The converted copy.
    //! @note   The copy shares this surface's alternate images.
    [[nodiscard]] Surface converted(SDL_PixelFormat format, Palette const &palette, SDL_Colorspace colorspace,
                                    Properties const &props) const
    {
        return Surface(SDL_ConvertSurfaceAndColorspace(get(), format, palette.get(), colorspace, props.get()));
    }

    //! Returns a copy of this surface scaled to a new size (wraps SDL_ScaleSurface).
    //!
    //! @param	width,height	The size of the copy
    //! @param	scaleMode		How to scale
    //! @return The scaled copy.
    [[nodiscard]] Surface scaled(int width, int height, SDL_ScaleMode scaleMode) const
    {
        return Surface(SDL_ScaleSurface(get(), width, height, scaleMode));
    }

    //! Returns a copy of this surface rotated clockwise (wraps SDL_RotateSurface).
    //!
    //! @param	angle	The angle in degrees. A negative angle rotates counterclockwise.
    //! @return The rotated copy.
    //! @note   Unless the angle is a multiple of 90 degrees, the copy is larger, to hold the rotated image. The
    //!         corners are filled with the color key, if there is one, or transparent white.
    [[nodiscard]] Surface rotated(float angle) const { return Surface(SDL_RotateSurface(get(), angle)); }

    //! @}

    //! @name Pixel conversion
    //! These convert and premultiply blocks of pixels in caller memory, without a surface. They return false on
    //! failure; call SDL_GetError for the reason.
    //! @{

    //! Converts a block of pixels from one format to another.
    static bool convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch, SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept;

    //! Converts a block of pixels from one format and colorspace to another.
    static bool convertPixelsAndColorspace(int width, int height, SDL_PixelFormat srcFormat, SDL_Colorspace srcColorspace, Properties const &srcProperties, void const *src, int srcPitch, SDL_PixelFormat dstFormat, SDL_Colorspace dstColorspace, Properties const &dstProperties, void *dst, int dstPitch) noexcept;

    //! Premultiplies the alpha of a block of pixels.
    static bool premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch, SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept;

    //! @}

    //! @name Loading and saving
    //! These wrap SDL's own BMP and PNG functions; they don't use SDL3_image. A load function returns a Surface that
    //! owns nothing on failure, and a save function returns false; call SDL_GetError for the reason.
    //! A function that takes an `IOStream &` leaves the stream open, and one that takes an `IOStream &&` closes it
    //! afterwards, even if it fails.
    //! @{

    //! Loads a BMP or PNG file (wraps SDL_LoadSurface).
    //!
    //! @param	file	The file to load
    //! @return The loaded Surface.
    [[nodiscard]] static Surface load(char const *file) { return Surface(SDL_LoadSurface(file)); }

    //! Loads a BMP or PNG image from a stream, leaving the stream open (wraps SDL_LoadSurface_IO).
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    //! @return The loaded Surface.
    [[nodiscard]] static Surface load(IOStream &src) { return Surface(SDL_LoadSurface_IO(src.get(), false)); }

    //! Loads a BMP or PNG image from a stream, then closes the stream, even if loading fails.
    [[nodiscard]] static Surface load(IOStream &&src);

    //! Loads a BMP file (wraps SDL_LoadBMP).
    //!
    //! @param	file	The file to load
    //! @return The loaded Surface.
    [[nodiscard]] static Surface loadBMP(char const *file) { return Surface(SDL_LoadBMP(file)); }

    //! Loads a BMP image from a stream, leaving the stream open (wraps SDL_LoadBMP_IO).
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    //! @return The loaded Surface.
    [[nodiscard]] static Surface loadBMP(IOStream &src) { return Surface(SDL_LoadBMP_IO(src.get(), false)); }

    //! Loads a BMP image from a stream, then closes the stream, even if loading fails.
    [[nodiscard]] static Surface loadBMP(IOStream &&src);

    //! Loads a PNG file (wraps SDL_LoadPNG).
    //!
    //! @param	file	The file to load
    //! @return The loaded Surface.
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    [[nodiscard]] static Surface loadPNG(char const *file) { return Surface(SDL_LoadPNG(file)); }

    //! Loads a PNG image from a stream, leaving the stream open (wraps SDL_LoadPNG_IO).
    //!
    //! @param	src	The stream to read from; it is left open, at the position after what was read
    //! @return The loaded Surface.
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    [[nodiscard]] static Surface loadPNG(IOStream &src) { return Surface(SDL_LoadPNG_IO(src.get(), false)); }

    //! Loads a PNG image from a stream, then closes the stream, even if loading fails.
    [[nodiscard]] static Surface loadPNG(IOStream &&src);

    //! Saves the surface to a BMP file (wraps SDL_SaveBMP).
    //!
    //! @param	file	The file to save to
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @note   24-bit, 32-bit and 8-bit paletted surfaces are saved as they are. Other formats are converted to 24-bit,
    //!         or to 32-bit if they have alpha or a color key. YUV and 1-bit and 4-bit paletted formats can't be saved.
    bool saveBMP(char const *file) const { return SDL_SaveBMP(get(), file); }

    //! Saves the surface as a BMP image to a stream, leaving the stream open (wraps SDL_SaveBMP_IO).
    //!
    //! @param	dst	The stream to write to; it is left open, at the position after what was written
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool saveBMP(IOStream &dst) const { return SDL_SaveBMP_IO(get(), dst.get(), false); }

    //! Saves the surface as a BMP image to a stream, then closes the stream, even if saving fails.
    bool saveBMP(IOStream &&dst) const;

    //! Saves the surface to a PNG file (wraps SDL_SavePNG).
    //!
    //! @param	file	The file to save to
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool savePNG(char const *file) const { return SDL_SavePNG(get(), file); }

    //! Saves the surface as a PNG image to a stream, leaving the stream open (wraps SDL_SavePNG_IO).
    //!
    //! @param	dst	The stream to write to; it is left open, at the position after what was written
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    bool savePNG(IOStream &dst) const { return SDL_SavePNG_IO(get(), dst.get(), false); }

    //! Saves the surface as a PNG image to a stream, then closes the stream, even if saving fails.
    bool savePNG(IOStream &&dst) const;

    //! @}

    class Lock;
    class ClipGuard;

    //! Locks the surface, if it must be locked (wraps SDL_LockSurface), for the lifetime of the returned Lock.
    //!
    //! @return A Lock on this Surface: `auto lock = surface.lock();`
    //! @warning    Keep the result. A discarded Lock unlocks the surface at the end of the statement.
    [[nodiscard]] Lock lock() &;

    //! Deleted: a temporary Surface would be destroyed at the end of the statement, leaving the Lock dangling.
    //!
    //! @return Never returns; the function is deleted.
    Lock lock() && = delete;

  private:
    // Makes a borrowed handle.
    Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept;

    SDL_Surface *surface_ = nullptr;             // The surface; nullptr if empty.
    std::uint64_t session_ = 0;                  // Owner only: the session its reference was taken in.
    std::shared_ptr<detail::ObjectState> state_; // Borrowed only: the surface's state block; nullptr for an owner.
};

//! A lock on a Surface's pixels, held for the lifetime of the Lock.
//!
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
    //! Locks a surface, if it must be locked.
    explicit Lock(Surface &surface) noexcept;

    //! Unlocks the surface, if the constructor locked it.
    ~Lock();

    //! Deleted: a Lock can't be copied.
    Lock(Lock const &) = delete;

    //! Deleted: a Lock can't be copied.
    //!
    //! @return Never returns; the function is deleted.
    Lock &operator=(Lock const &) = delete;

    //! Returns true if the lock succeeded.
    //! @return True if the Lock is valid.
    explicit operator bool() const noexcept { return static_cast<bool>(surface_); }

  private:
    Surface surface_;     // A copy of the locked Surface (a share, or a borrowed copy); empty if not valid.
    bool locked_ = false; // True if the constructor called SDL_LockSurface.
};

//! A scope guard that sets a surface's clip rect and restores the previous one when it ends.
//!
//! The constructor saves the surface's current clip rect, then sets a new one (nullptr means the whole surface).
//! When the guard ends (destructor, reset() or move assignment over it) it restores the saved clip rect into the
//! surface, whatever the surface's clip rect is at that moment.
//!
//! The guard keeps its own copy of the Surface like Surface::Lock (a share for an owner, which adds a reference while
//! the guard exists), so the Surface may be reset, moved or destroyed meanwhile. The guard reads as false after
//! SDL_Quit and once a borrowed subject's surface is freed; ending it then makes no SDL call. Ending a guard never
//! changes SDL_GetError().
//!
//! The guard stays active when the new rect misses the surface: SDL still changes the clip rect, to an empty rect.
//!
//! @warning    Guards on one surface must end in LIFO order. If an outer guard ends before an inner one, the inner
//!             guard's saved value is left in place afterwards.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
class Surface::ClipGuard
{
  public:
    //! Makes an empty guard: it reads as false and restores nothing.
    ClipGuard() noexcept;

    //! Saves the surface's clip rect and sets a new one.
    //!
    //! @param	surface		The Surface to clip. It may own nothing, in which case the guard is empty and
    //!                     SDL_GetError() says "Parameter 'surface' is invalid".
    //! @param	rect		The new clip rect; nullptr means the whole surface
    ClipGuard(Surface &surface, SDL_Rect const *rect) noexcept;

    //! Restores the saved clip rect, if the guard is active.
    ~ClipGuard();

    ClipGuard(ClipGuard const &) = delete;
    ClipGuard &operator=(ClipGuard const &) = delete;

    //! Takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    ClipGuard(ClipGuard &&other) noexcept;

    //! Restores this guard's saved clip rect, then takes over the saved state of another guard.
    //!
    //! @param	other	The guard to take over; it becomes empty and restores nothing
    //! @return This guard
    ClipGuard &operator=(ClipGuard &&other) noexcept;

    //! Returns true if the guard is active and its surface still exists.
    explicit operator bool() const noexcept;

    //! Restores the saved clip rect now, if the guard is active, and leaves the guard empty.
    void reset() noexcept;

  private:
    //! Restores the saved clip rect if the guard is active and its surface still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Surface surface_;      //!< A copy of the clipped Surface (a share, or a borrowed copy); empty if not active.
    SDL_Rect saved_{};     //!< The clip rect to restore.
    bool active_ = false;  //!< True if the constructor saved a clip rect and set a new one.
};

inline Surface::Lock Surface::lock() & { return Lock(*this); }

} // namespace Sdlx
