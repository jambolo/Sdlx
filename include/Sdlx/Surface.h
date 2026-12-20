#pragma once

#include "Enums.h"
#include "Palette.h"
#include "Properties.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <iosfwd>
#include <memory>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
class ObjectState;
} // namespace detail

//! An image in memory, whose pixels can be accessed directly.
//!
//! A surface holds an image's pixels in memory, where the program can read and write them. Create one with a size and
//! format, from existing pixel data, or by loading a BMP or PNG file (load, loadBMP, loadPNG). Read and write single
//! pixels, fill rectangles, blit other surfaces onto it, and make converted, scaled or rotated copies. To draw a
//! surface with a Renderer, create a Texture from it. Make a Lock before accessing the pixels directly.
//!
//! Copies of a Surface share one surface, which is destroyed with the last copy. A change made through one copy, such
//! as to its pixels or color key, is seen through all of them. Use clone for an independent copy. share makes a Surface
//! for a surface that something else owns, and keeps that surface alive.
//!
//! A Surface made by borrow, such as the one Window::getSurface returns, uses a surface without owning it. It never
//! destroys the surface and doesn't keep it alive: it becomes empty when the surface is destroyed. Copies of a borrowed
//! Surface are borrowed too; owns tells the two kinds apart.
//!
//! After SDL_Quit, every Surface made before it is empty: get returns nullptr and its functions fail. A Surface that
//! owns its surface still destroys it when the Surface is destroyed, reset or released. A default-constructed or
//! moved-from Surface is empty too.
//!
//! Functions report failure with false or an empty Surface; call SDL_GetError for the reason.
//!
//! get returns the SDL_Surface, for SDL functions that Surface doesn't provide.
//!
//! @warning    Don't copy or destroy Surfaces that share a surface on different threads at the same time.
//! @warning    Do not call SDL_DestroySurface on the pointer that get returns.
//! @see SDL_Surface, SDL_DestroySurface
class Surface {
  public:
    //! A color space.
    //!
    //! @see SDL_Colorspace
    enum class Colorspace : std::underlying_type_t<SDL_Colorspace> {
        //! The color space is not known.
        UNKNOWN = SDL_COLORSPACE_UNKNOWN,
        //! Equivalent to DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709.
        SRGB = SDL_COLORSPACE_SRGB,
        //! Equivalent to DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709.
        SRGB_LINEAR = SDL_COLORSPACE_SRGB_LINEAR,
        //! Equivalent to DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020.
        HDR10 = SDL_COLORSPACE_HDR10,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_FULL_G22_NONE_P709_X601.
        JPEG = SDL_COLORSPACE_JPEG,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P601.
        BT601_LIMITED = SDL_COLORSPACE_BT601_LIMITED,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P601.
        BT601_FULL = SDL_COLORSPACE_BT601_FULL,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709.
        BT709_LIMITED = SDL_COLORSPACE_BT709_LIMITED,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709.
        BT709_FULL = SDL_COLORSPACE_BT709_FULL,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P2020.
        BT2020_LIMITED = SDL_COLORSPACE_BT2020_LIMITED,
        //! Equivalent to DXGI_COLOR_SPACE_YCBCR_FULL_G22_LEFT_P2020.
        BT2020_FULL = SDL_COLORSPACE_BT2020_FULL,
        //! The default colorspace for RGB surfaces if no colorspace is specified.
        RGB_DEFAULT = SDL_COLORSPACE_RGB_DEFAULT,
        //! The default colorspace for YUV surfaces if no colorspace is specified.
        YUV_DEFAULT = SDL_COLORSPACE_YUV_DEFAULT,
    };

    //! The type of COPY_PIXELS, which selects the constructor that copies pixel data.
    struct CopyPixels {
        explicit CopyPixels() = default;
    };
    //! The tag that selects the constructor that copies pixel data.
    //!
    //! Usage: `Surface s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);`
    static constexpr CopyPixels COPY_PIXELS{};

    //! Creates a surface of a given size and format.
    //!
    //! The surface has its own pixels, cleared to zero.
    //!
    //! On failure, the Surface is empty; call SDL_GetError for the reason.
    //!
    //! @param width,height The size of the surface
    //! @param format The pixel format
    //! @see SDL_CreateSurface
    Surface(int width, int height, SDL_PixelFormat format) : Surface(SDL_CreateSurface(width, height, format)) {}

    //! Creates a surface that uses existing pixel data.
    //!
    //! The surface reads and writes the given memory directly, so a change made through either is seen through the
    //! other.
    //!
    //! On failure, the Surface is empty; call SDL_GetError for the reason.
    //!
    //! @param width,height The size of the surface
    //! @param format The pixel format of the data
    //! @param pixels The pixel data, or nullptr to set it later
    //! @param pitch The distance in bytes between rows, including padding, or 0 if pixels is nullptr
    //! @warning    The pixel data is not copied, and the Surface doesn't free it. The data must outlive the surface,
    //!             including any Surface or other code that keeps the surface alive. To own a copy of the pixels
    //!             instead, use the constructor that takes COPY_PIXELS.
    //! @see SDL_CreateSurfaceFrom
    Surface(int width, int height, SDL_PixelFormat format, void *pixels, int pitch)
        : Surface(SDL_CreateSurfaceFrom(width, height, format, pixels, pitch)) {}

    //! Creates a surface with its own copy of existing pixel data.
    //!
    //! @see SDL_CreateSurfaceFrom, SDL_DuplicateSurface
    Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept;

    //! Takes ownership of a surface.
    explicit Surface(SDL_Surface *surface = nullptr) noexcept;

    //! Makes a Surface that shares a surface with its owner.
    [[nodiscard]] static Surface share(SDL_Surface *surface) noexcept;

    //! Makes a Surface that uses a surface without owning it.
    [[nodiscard]] static Surface borrow(SDL_Surface *surface) noexcept;

    //! Destroys the Surface.
    //!
    //! @see SDL_DestroySurface
    ~Surface();

    //! Copies a Surface.
    Surface(Surface const &other) noexcept;

    //! Assigns a copy of a Surface.
    Surface &operator=(Surface const &other) noexcept;

    //! Moves a Surface.
    Surface(Surface &&other) noexcept;

    //! Move-assigns a Surface.
    Surface &operator=(Surface &&other) noexcept;

    //! Returns the surface.
    SDL_Surface *get() const noexcept;

    //! Tests whether the Surface owns its surface.
    //!
    //! A Surface owns its surface unless it is empty or was made by borrow, directly or as a copy.
    //!
    //! @return true if the Surface holds a surface and owns it.
    bool owns() const noexcept { return get() != nullptr && state_ == nullptr; }

    //! Gives up ownership of the surface.
    SDL_Surface *release() noexcept;

    //! Replaces the surface.
    //!
    //! @see SDL_DestroySurface
    void reset(SDL_Surface *surface = nullptr) noexcept;

    //! Exchanges the surfaces of two Surfaces.
    void swap(Surface &other) noexcept;

    //! Exchanges the surfaces of two Surfaces.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Surfaces to exchange
    friend void swap(Surface &a, Surface &b) noexcept { a.swap(b); }

    //! Tests whether the Surface holds a surface.
    //!
    //! A Surface is empty if it was default-constructed, moved from, released or reset to nullptr, or made before
    //! SDL_Quit. A borrowed Surface also becomes empty when its surface is destroyed.
    //!
    //! @return true if the Surface holds a surface.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Accesses the members of the surface.
    SDL_Surface *operator->() const noexcept;

    //! @name Surface values
    //! These get and set the surface's values. A function that returns bool returns false on failure, for example when
    //! the Surface is empty; call SDL_GetError for the reason.
    //! @{

    //! Sets or clears the color key.
    //!
    //! The color key is a pixel value that is transparent: blits from the surface skip the pixels that have it.
    //!
    //! @param enabled true to set the color key, false to clear it
    //! @param key The color key, a pixel value in the surface's format (see mapRGB)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetSurfaceColorKey
    bool setColorKey(bool enabled, std::uint32_t key) { return SDL_SetSurfaceColorKey(get(), enabled, key); }

    //! Tests whether the surface has a color key.
    //!
    //! Blits from a surface with a color key skip the pixels that have that value.
    //!
    //! @return true if the surface has a color key.
    //! @see SDL_SurfaceHasColorKey
    bool hasColorKey() const { return SDL_SurfaceHasColorKey(get()); }

    //! Gets the color key.
    //!
    //! The color key is a pixel value in the surface's format.
    //!
    //! @param key Receives the color key
    //! @return true on success; false if the surface has no color key, or on failure; call SDL_GetError for the
    //!         reason.
    //! @see SDL_GetSurfaceColorKey
    bool getColorKey(std::uint32_t &key) const { return SDL_GetSurfaceColorKey(get(), &key); }

    //! Sets the color modulation used in blits.
    //!
    //! In blits from the surface, each color component of its pixels is multiplied by the matching value divided by
    //! 255. The default, 255 for each, leaves the colors unchanged.
    //!
    //! @param r,g,b The values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetSurfaceColorMod
    bool setColorMod(std::uint8_t r, std::uint8_t g, std::uint8_t b) { return SDL_SetSurfaceColorMod(get(), r, g, b); }

    //! Gets the color modulation used in blits.
    //!
    //! In blits from the surface, each color component of its pixels is multiplied by the matching value divided by
    //! 255.
    //!
    //! @param r,g,b Receive the values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetSurfaceColorMod
    bool getColorMod(std::uint8_t &r, std::uint8_t &g, std::uint8_t &b) const {
        return SDL_GetSurfaceColorMod(get(), &r, &g, &b);
    }

    //! Sets the alpha modulation used in blits.
    //!
    //! In blits from the surface, the alpha component of its pixels is multiplied by the value divided by 255. The
    //! default, 255, leaves the alpha unchanged.
    //!
    //! @param alpha The value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetSurfaceAlphaMod
    bool setAlphaMod(std::uint8_t alpha) { return SDL_SetSurfaceAlphaMod(get(), alpha); }

    //! Gets the alpha modulation used in blits.
    //!
    //! In blits from the surface, the alpha component of its pixels is multiplied by the value divided by 255.
    //!
    //! @param alpha Receives the value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetSurfaceAlphaMod
    bool getAlphaMod(std::uint8_t &alpha) const { return SDL_GetSurfaceAlphaMod(get(), &alpha); }

    //! Sets the blend mode used in blits.
    //!
    //! The blend mode decides how the surface's pixels are combined with those of the destination in blits from the
    //! surface. To copy the pixels without blending, set BlendMode::NONE.
    //!
    //! @param blendMode The blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetSurfaceBlendMode
    bool setBlendMode(BlendMode blendMode) {
        return SDL_SetSurfaceBlendMode(get(), static_cast<SDL_BlendMode>(blendMode));
    }

    //! Gets the blend mode used in blits.
    //!
    //! The blend mode decides how the surface's pixels are combined with those of the destination in blits from the
    //! surface.
    //!
    //! @param blendMode Receives the blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetSurfaceBlendMode
    bool getBlendMode(BlendMode &blendMode) const {
        auto sdlMode = static_cast<SDL_BlendMode>(blendMode);
        bool const result = SDL_GetSurfaceBlendMode(get(), &sdlMode);
        blendMode = static_cast<BlendMode>(sdlMode);
        return result;
    }

    //! Sets the clip rectangle for blits to this surface.
    //!
    //! Blits and fills into the surface change only the pixels inside the clip rectangle. The rectangle is cut to fit
    //! the surface. To change it for a block of code only, use a ClipGuard.
    //!
    //! @param rect The clip rectangle, or nullptr to clip to the whole surface
    //! @return true if the rectangle intersects the surface; false if it doesn't, which leaves an empty clip rectangle
    //!         so that blits and fills change nothing, or on failure.
    //! @see SDL_SetSurfaceClipRect
    bool setClipRect(SDL_Rect const *rect) { return SDL_SetSurfaceClipRect(get(), rect); }

    //! Gets the clip rectangle for blits to this surface.
    //!
    //! Blits and fills into the surface change only the pixels inside the clip rectangle.
    //!
    //! @param rect Receives the clip rectangle
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetSurfaceClipRect
    bool getClipRect(SDL_Rect &rect) const { return SDL_GetSurfaceClipRect(get(), &rect); }

    //! Enables or disables RLE acceleration.
    //!
    //! RLE acceleration makes blits with a color key or alpha blending faster, but the surface must then be locked
    //! (see Lock) before its pixels are accessed directly.
    //!
    //! @param enabled true to enable RLE acceleration
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note An RLE surface with an alpha channel ignores its color key when blitted.
    //! @see SDL_SetSurfaceRLE
    bool setRLE(bool enabled) { return SDL_SetSurfaceRLE(get(), enabled); }

    //! Tests whether RLE acceleration is enabled.
    //!
    //! A surface with RLE acceleration must be locked (see Lock) before its pixels are accessed directly.
    //!
    //! @return true if RLE acceleration is enabled.
    //! @see SDL_SurfaceHasRLE
    bool hasRLE() const { return SDL_SurfaceHasRLE(get()); }

    //! Sets the colorspace.
    //!
    //! The pixels are unchanged; the colorspace changes only how they are interpreted in color operations, such as
    //! blits and conversions.
    //!
    //! @param colorspace The colorspace
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetSurfaceColorspace
    bool setColorspace(Colorspace colorspace) {
        return SDL_SetSurfaceColorspace(get(), static_cast<SDL_Colorspace>(colorspace));
    }

    //! Returns the colorspace.
    //!
    //! Unless it was set, the colorspace is Surface::Colorspace::SRGB_LINEAR for floating point formats,
    //! Surface::Colorspace::HDR10 for 10-bit formats and Surface::Colorspace::SRGB for other RGB formats.
    //!
    //! @return The colorspace, or Surface::Colorspace::UNKNOWN if the Surface is empty.
    //! @see SDL_GetSurfaceColorspace
    Colorspace getColorspace() const { return static_cast<Colorspace>(SDL_GetSurfaceColorspace(get())); }

    //! Creates a palette for an indexed surface, replacing any palette it has.
    //!
    //! The surface uses the new palette from then on. Change its colors through the returned Palette.
    //!
    //! @return The new palette, or an empty Palette on failure, for example when the surface's format isn't indexed.
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It keeps the palette alive, so it stays valid if the surface is destroyed or its palette replaced.
    //! @see SDL_CreateSurfacePalette
    Palette createPalette() { return Palette::share(SDL_CreateSurfacePalette(get())); }

    //! Sets the palette of an indexed surface.
    //!
    //! The palette gives the colors of the surface's pixel values. One palette can be used by many surfaces and
    //! textures; a later change to its colors is seen by all of them.
    //!
    //! @param palette The palette, or an empty Palette to remove the current palette
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The surface keeps the palette alive, so the Palette may be destroyed afterward.
    //! @see SDL_SetSurfacePalette
    bool setPalette(Palette const &palette) { return SDL_SetSurfacePalette(get(), palette.get()); }

    //! Returns the palette of the surface.
    //!
    //! Only a surface with an indexed format has a palette.
    //!
    //! @return The palette, or an empty Palette if there is none.
    //! @note   The returned Palette shares the surface's palette, so changes to its colors are seen by the surface.
    //!         It keeps the palette alive, so it stays valid if the surface is destroyed or its palette replaced.
    //! @see SDL_GetSurfacePalette
    Palette getPalette() const { return Palette::share(SDL_GetSurfacePalette(get())); }

    //! Adds an alternate version of the image.
    //!
    //! Alternate images are versions of the image for other display scales, such as for high-DPI cursors or icons.
    //! Their size, format and content need not match the surface, and they don't change when the surface does.
    //!
    //! @param image The alternate image. It must not be empty or borrowed.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The surface keeps the image alive. A borrowed image is refused, because it may be a window's surface,
    //!         which must never be kept alive this way. clone() a borrowed surface to use it as an alternate image.
    //! @see SDL_AddSurfaceAlternateImage
    bool addAlternateImage(Surface const &image) {
        if (image.get() == nullptr) {
            return SDL_InvalidParamError("image");
        }
        if (!image.owns()) {
            return SDL_SetError("A borrowed Surface can't be an alternate image");
        }
        return SDL_AddSurfaceAlternateImage(get(), image.get());
    }

    //! Tests whether the surface has alternate images.
    //!
    //! Alternate images are added with addAlternateImage.
    //!
    //! @return true if the surface has alternate images.
    //! @see SDL_SurfaceHasAlternateImages
    bool hasAlternateImages() const { return SDL_SurfaceHasAlternateImages(get()); }

    //! Removes all alternate images.
    //!
    //! An image is destroyed unless something else, such as a Surface, keeps it alive.
    //!
    //! @see SDL_RemoveSurfaceAlternateImages
    void removeAlternateImages() { SDL_RemoveSurfaceAlternateImages(get()); }

    //! Returns the surface image followed by its alternate images.
    //!
    //! @see SDL_GetSurfaceImages
    std::vector<Surface> getImages() const noexcept;

    //! Returns the surface's properties.
    //!
    //! The properties belong to the surface and are destroyed with it, so the returned Properties never destroys them.
    //!
    //! @return The properties; empty if the Surface is empty.
    //! @see SDL_GetSurfaceProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetSurfaceProperties(get())); }

    //! @}

    //! @name Pixel access
    //! These map colors to pixel values, and read and write single pixels. The read and write functions lock the
    //! surface themselves if necessary, so they don't need a Lock. A function that returns bool returns false on
    //! failure, for example when the Surface is empty or the coordinates are outside the surface; call SDL_GetError for
    //! the reason.
    //! @{

    //! Returns the pixel value of an opaque color in the surface's format.
    //!
    //! Use the value with the functions that take a pixel value, such as fillRect and setColorKey.
    //!
    //! @param r,g,b The color components
    //! @return The pixel value.
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    //! @see SDL_MapSurfaceRGB
    std::uint32_t mapRGB(std::uint8_t r, std::uint8_t g, std::uint8_t b) const {
        return SDL_MapSurfaceRGB(get(), r, g, b);
    }

    //! Returns the pixel value of a color in the surface's format.
    //!
    //! Use the value with the functions that take a pixel value, such as fillRect and setColorKey.
    //!
    //! @param r,g,b,a The color components
    //! @return The pixel value.
    //! @note   On a paletted surface, the value is the index of the nearest palette entry.
    //! @see SDL_MapSurfaceRGBA
    std::uint32_t mapRGBA(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) const {
        return SDL_MapSurfaceRGBA(get(), r, g, b, a);
    }

    //! Reads the color of a pixel.
    //!
    //! The components are from 0 to 255, scaled up from formats with fewer bits per component.
    //!
    //! @param x,y The location of the pixel
    //! @param r,g,b,a Receive the color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ReadSurfacePixel
    bool readPixel(int x, int y, std::uint8_t &r, std::uint8_t &g, std::uint8_t &b, std::uint8_t &a) const {
        return SDL_ReadSurfacePixel(get(), x, y, &r, &g, &b, &a);
    }

    //! Reads the color of a pixel, as components from 0 to 1.
    //!
    //! Use it for formats with more than 8 bits per component, whose precision readPixel would lose.
    //!
    //! @param x,y The location of the pixel
    //! @param r,g,b,a Receive the color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ReadSurfacePixelFloat
    bool readPixelFloat(int x, int y, float &r, float &g, float &b, float &a) const {
        return SDL_ReadSurfacePixelFloat(get(), x, y, &r, &g, &b, &a);
    }

    //! Writes the color of a pixel.
    //!
    //! The color is converted to the surface's format; on a paletted surface, the nearest palette entry is used.
    //!
    //! @param x,y The location of the pixel
    //! @param r,g,b,a The color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_WriteSurfacePixel
    bool writePixel(int x, int y, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
        return SDL_WriteSurfacePixel(get(), x, y, r, g, b, a);
    }

    //! Writes the color of a pixel, as components from 0 to 1.
    //!
    //! The color is converted to the surface's format. Use it for formats with more than 8 bits per component.
    //!
    //! @param x,y The location of the pixel
    //! @param r,g,b,a The color components
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_WriteSurfacePixelFloat
    bool writePixelFloat(int x, int y, float r, float g, float b, float a) {
        return SDL_WriteSurfacePixelFloat(get(), x, y, r, g, b, a);
    }

    //! @}

    //! @name Changing the surface
    //! These change a surface in place. They return false on failure, for example when the Surface is empty; call
    //! SDL_GetError for the reason.
    //! @{

    //! Fills a rectangle with a color, clipped to the clip rectangle.
    //!
    //! The pixels are set to the color, with no blending; a color with alpha sets the alpha of the pixels too.
    //!
    //! @param rect The rectangle to fill, or nullptr to fill the whole surface
    //! @param color The color, a pixel value in the surface's format (see mapRGB)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_FillSurfaceRect
    bool fillRect(SDL_Rect const *rect, std::uint32_t color) { return SDL_FillSurfaceRect(get(), rect, color); }

    //! Fills rectangles with a color, clipped to the clip rectangle.
    //!
    //! The pixels are set to the color, with no blending; a color with alpha sets the alpha of the pixels too.
    //!
    //! @param rects The rectangles to fill
    //! @param count The number of rectangles
    //! @param color The color, a pixel value in the surface's format (see mapRGB)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_FillSurfaceRects
    bool fillRects(SDL_Rect const *rects, int count, std::uint32_t color) {
        return SDL_FillSurfaceRects(get(), rects, count, color);
    }

    //! Fills the whole surface with a color, ignoring the clip rectangle.
    //!
    //! The color is in the surface's colorspace (sRGB for a YUV surface), and works with every format.
    //!
    //! @param r,g,b,a The color components, from 0 to 1. Values above 1 are allowed for HDR surfaces.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_ClearSurface
    bool clear(float r, float g, float b, float a) { return SDL_ClearSurface(get(), r, g, b, a); }

    //! Flips the image.
    //!
    //! The pixels are mirrored in place.
    //!
    //! @param flipMode The direction to flip
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_FlipSurface
    bool flip(FlipMode flipMode) { return SDL_FlipSurface(get(), static_cast<SDL_FlipMode>(flipMode)); }

    //! Multiplies the color components of each pixel by its alpha.
    //!
    //! The pixels are changed in place.
    //!
    //! @param linear true to convert from sRGB to linear space before multiplying, and back afterward
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_PremultiplySurfaceAlpha
    bool premultiplyAlpha(bool linear) { return SDL_PremultiplySurfaceAlpha(get(), linear); }

    //! @}

    //! @name Blitting
    //! These are the blit functions, with this surface as the destination. They return false on failure, for example
    //! when either Surface is empty or either surface is locked; call SDL_GetError for the reason.
    //!
    //! The source's blend mode, color key, color and alpha modulation apply, except for stretch, which copies the
    //! pixels. This surface's clip rectangle applies to all of them except the unchecked blits.
    //! @{

    //! Copies a rectangle of a source surface to a location in this surface, converting the format if needed.
    //!
    //! The copy is clipped to both surfaces and to this surface's clip rectangle.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to copy, or nullptr for the whole source
    //! @param dstRect The location in this surface (the width and height are ignored), or nullptr for (0, 0)
    //! @return true on success, false on failure; call SDL_GetError for the reason.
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
    //! @see SDL_BlitSurface
    bool blit(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect) {
        return SDL_BlitSurface(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to this surface, skipping the clipping and checks that blit does.
    //!
    //! Use it only where the rectangles are already known to be valid.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to copy. It must not be nullptr.
    //! @param dstRect The rectangle in this surface. It must not be nullptr.
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    //! @see SDL_BlitSurfaceUnchecked
    bool blitUnchecked(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect) {
        return SDL_BlitSurfaceUnchecked(src.get(), srcRect, get(), dstRect);
    }

    //! Copies a rectangle of a source surface to a rectangle in this surface, scaling it to fit and converting the
    //! format if needed.
    //!
    //! The copy is clipped to both surfaces and to this surface's clip rectangle.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to copy, or nullptr for the whole source
    //! @param dstRect The rectangle in this surface, or nullptr for the whole surface
    //! @param scaleMode How to scale
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_BlitSurfaceScaled
    bool blitScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, ScaleMode scaleMode) {
        return SDL_BlitSurfaceScaled(src.get(), srcRect, get(), dstRect, static_cast<SDL_ScaleMode>(scaleMode));
    }

    //! Copies and scales a rectangle of a source surface to this surface, skipping the clipping and checks that
    //! blitScaled does.
    //!
    //! Use it only where the rectangles are already known to be valid.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to copy. It must not be nullptr.
    //! @param dstRect The rectangle in this surface. It must not be nullptr.
    //! @param scaleMode How to scale
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @warning    The rectangles must already be clipped to both surfaces, and neither surface may be locked.
    //! @see SDL_BlitSurfaceUncheckedScaled
    bool blitUncheckedScaled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect,
                             ScaleMode scaleMode) {
        return SDL_BlitSurfaceUncheckedScaled(src.get(), srcRect, get(), dstRect,
                                              static_cast<SDL_ScaleMode>(scaleMode));
    }

    //! Copies the pixels of a rectangle of a source surface to a rectangle in this surface, scaling them to fit.
    //!
    //! Unlike blitScaled, it doesn't blend or apply a color key or modulation.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to copy, or nullptr for the whole source
    //! @param dstRect The rectangle in this surface, or nullptr for the whole surface
    //! @param scaleMode How to scale
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_StretchSurface
    bool stretch(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect, ScaleMode scaleMode) {
        return SDL_StretchSurface(src.get(), srcRect, get(), dstRect, static_cast<SDL_ScaleMode>(scaleMode));
    }

    //! Fills a rectangle in this surface by repeating a rectangle of a source surface.
    //!
    //! The source rectangle is repeated, unscaled, as many times as needed to fill the rectangle.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to repeat, or nullptr for the whole source
    //! @param dstRect The rectangle to fill, or nullptr for the whole surface
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_BlitSurfaceTiled
    bool blitTiled(Surface const &src, SDL_Rect const *srcRect, SDL_Rect const *dstRect) {
        return SDL_BlitSurfaceTiled(src.get(), srcRect, get(), dstRect);
    }

    //! Fills a rectangle in this surface by scaling and repeating a rectangle of a source surface.
    //!
    //! The source rectangle is scaled, then repeated as many times as needed to fill the rectangle.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to repeat, or nullptr for the whole source
    //! @param scale The scale applied to each tile (2 doubles its size)
    //! @param scaleMode How to scale
    //! @param dstRect The rectangle to fill, or nullptr for the whole surface
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_BlitSurfaceTiledWithScale
    bool blitTiledWithScale(Surface const &src, SDL_Rect const *srcRect, float scale, ScaleMode scaleMode,
                            SDL_Rect const *dstRect) {
        return SDL_BlitSurfaceTiledWithScale(src.get(), srcRect, scale, static_cast<SDL_ScaleMode>(scaleMode), get(),
                                             dstRect);
    }

    //! Draws a rectangle of a source surface as a 9-grid into a rectangle in this surface.
    //!
    //! The corners keep their size (times scale), the edges are stretched along their length, and the center is
    //! stretched to fill the rest.
    //!
    //! @param src The source surface
    //! @param srcRect The rectangle to use as the 9-grid, or nullptr for the whole source
    //! @param leftWidth The width of the left corners in srcRect
    //! @param rightWidth The width of the right corners in srcRect
    //! @param topHeight The height of the top corners in srcRect
    //! @param bottomHeight The height of the bottom corners in srcRect
    //! @param scale The scale applied to the corners, or 0 for no scaling
    //! @param scaleMode How to scale
    //! @param dstRect The rectangle to fill, or nullptr for the whole surface
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_BlitSurface9Grid
    bool blit9Grid(Surface const &src, SDL_Rect const *srcRect, int leftWidth, int rightWidth, int topHeight,
                   int bottomHeight, float scale, ScaleMode scaleMode, SDL_Rect const *dstRect) {
        return SDL_BlitSurface9Grid(src.get(), srcRect, leftWidth, rightWidth, topHeight, bottomHeight, scale,
                                    static_cast<SDL_ScaleMode>(scaleMode), get(), dstRect);
    }

    //! @}

    //! @name New surfaces
    //! These make a new surface from this one. This surface is unchanged. Each returns a new Surface that owns the
    //! result, or an empty Surface on failure, for example when this Surface is empty; call SDL_GetError for the
    //! reason.
    //! @{

    //! Returns a copy of this surface.
    //!
    //! Unlike a copy of the Surface, which shares the surface, the copy has its own pixels: a change to one doesn't
    //! affect the other.
    //!
    //! @return The copy.
    //! @note   The copy shares this surface's alternate images.
    //! @see SDL_DuplicateSurface
    [[nodiscard]] Surface clone() const { return Surface(SDL_DuplicateSurface(get())); }

    //! Returns a copy of this surface in another pixel format.
    //!
    //! A surface converted to the format of the surface it will be blitted to blits faster.
    //!
    //! @param format The pixel format of the copy
    //! @return The converted copy.
    //! @note   The copy shares this surface's alternate images.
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
    //! @see SDL_ConvertSurface
    [[nodiscard]] Surface converted(SDL_PixelFormat format) const { return Surface(SDL_ConvertSurface(get(), format)); }

    //! Returns a copy of this surface in another pixel format and colorspace.
    //!
    //! The colors are converted from this surface's colorspace to the new one.
    //!
    //! @param format The pixel format of the copy
    //! @param palette The palette to map colors to for an indexed format, or an empty Palette
    //! @param colorspace The colorspace of the copy
    //! @param props Additional color properties, or an empty Properties for none
    //! @return The converted copy.
    //! @note   The copy shares this surface's alternate images.
    //! @see SDL_ConvertSurfaceAndColorspace
    [[nodiscard]] Surface converted(SDL_PixelFormat format, Palette const &palette, Colorspace colorspace,
                                    Properties const &props) const {
        return Surface(SDL_ConvertSurfaceAndColorspace(get(), format, palette.get(),
                                                       static_cast<SDL_Colorspace>(colorspace), props.get()));
    }

    //! Returns a copy of this surface scaled to a new size.
    //!
    //! The copy has the same format as this surface.
    //!
    //! @param width,height The size of the copy
    //! @param scaleMode How to scale
    //! @return The scaled copy.
    //! @see SDL_ScaleSurface
    [[nodiscard]] Surface scaled(int width, int height, ScaleMode scaleMode) const {
        return Surface(SDL_ScaleSurface(get(), width, height, static_cast<SDL_ScaleMode>(scaleMode)));
    }

    //! Returns a copy of this surface rotated clockwise.
    //!
    //! Unless the angle is a multiple of 90 degrees, the copy is larger, to hold the rotated image. The corners are
    //! filled with the color key, if there is one, or transparent white.
    //!
    //! @param angle The angle in degrees. A negative angle rotates counterclockwise.
    //! @return The rotated copy.
    //! @see SDL_RotateSurface
    [[nodiscard]] Surface rotated(float angle) const { return Surface(SDL_RotateSurface(get(), angle)); }

    //! @}

    //! @name Pixel conversion
    //! These convert and premultiply blocks of pixels in caller memory, without a surface. They return false on
    //! failure; call SDL_GetError for the reason.
    //! @{

    //! Converts a block of pixels from one format to another.
    //!
    //! @see SDL_ConvertPixels
    static bool convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                              SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept;

    //! Converts a block of pixels from one format and colorspace to another.
    //!
    //! @see SDL_ConvertPixelsAndColorspace
    static bool convertPixelsAndColorspace(int width, int height, SDL_PixelFormat srcFormat, Colorspace srcColorspace,
                                           Properties const &srcProperties, void const *src, int srcPitch,
                                           SDL_PixelFormat dstFormat, Colorspace dstColorspace,
                                           Properties const &dstProperties, void *dst, int dstPitch) noexcept;

    //! Premultiplies the alpha of a block of pixels.
    //!
    //! @see SDL_PremultiplyAlpha
    static bool premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                                 SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept;

    //! @}

    //! @name Loading and saving
    //! These load and save BMP and PNG files; loadSurface loads other image formats too. A load function returns an
    //! empty Surface on failure, and a save function returns false; call SDL_GetError for the reason. A function that
    //! takes a `std::istream &` or a `std::ostream &` uses the stream from its current position and leaves it open. A
    //! `std::istream` must be seekable, as a file or string stream is.
    //! @{

    //! Loads a BMP or PNG file.
    //!
    //! The format is found from the file's contents.
    //!
    //! @param file The file to load
    //! @return The loaded Surface.
    //! @see SDL_LoadSurface
    [[nodiscard]] static Surface load(char const *file) { return Surface(SDL_LoadSurface(file)); }

    //! Loads a BMP or PNG image from a stream.
    //!
    //! @see SDL_LoadSurface_IO
    [[nodiscard]] static Surface load(std::istream &src);

    //! Loads a BMP file.
    //!
    //! Use load for a file that may be BMP or PNG.
    //!
    //! @param file The file to load
    //! @return The loaded Surface.
    //! @see SDL_LoadBMP
    [[nodiscard]] static Surface loadBMP(char const *file) { return Surface(SDL_LoadBMP(file)); }

    //! Loads a BMP image from a stream.
    //!
    //! @see SDL_LoadBMP_IO
    [[nodiscard]] static Surface loadBMP(std::istream &src);

    //! Loads a PNG file.
    //!
    //! Use load for a file that may be BMP or PNG.
    //!
    //! @param file The file to load
    //! @return The loaded Surface.
    //! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
    //! @see SDL_LoadPNG
    [[nodiscard]] static Surface loadPNG(char const *file) { return Surface(SDL_LoadPNG(file)); }

    //! Loads a PNG image from a stream.
    //!
    //! @see SDL_LoadPNG_IO
    [[nodiscard]] static Surface loadPNG(std::istream &src);

    //! Saves the surface to a BMP file.
    //!
    //! An existing file is replaced. 24-bit, 32-bit and 8-bit paletted surfaces are saved as they are. Other formats
    //! are converted to 24-bit, or to 32-bit if they have alpha or a color key. YUV and 1-bit and 4-bit paletted
    //! formats can't be saved.
    //!
    //! @param file The file to save to
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SaveBMP
    bool saveBMP(char const *file) const { return SDL_SaveBMP(get(), file); }

    //! Saves the surface as a BMP image to a stream.
    //!
    //! @see SDL_SaveBMP_IO
    bool saveBMP(std::ostream &dst) const;

    //! Saves the surface to a PNG file.
    //!
    //! An existing file is replaced.
    //!
    //! @param file The file to save to
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SavePNG
    bool savePNG(char const *file) const { return SDL_SavePNG(get(), file); }

    //! Saves the surface as a PNG image to a stream.
    //!
    //! @see SDL_SavePNG_IO
    bool savePNG(std::ostream &dst) const;

    //! @}

    class Lock;
    class ClipGuard;

    //! Locks the surface, if it must be locked.
    //!
    //! The surface stays locked while the returned Lock exists. This is the same as making a Lock on this Surface;
    //! Lock has an example.
    //!
    //! @return A Lock on this Surface: `auto lock = surface.lock();`
    //! @warning    Keep the result. A discarded Lock unlocks the surface at the end of the statement.
    //! @see SDL_LockSurface
    [[nodiscard]] Lock lock() &;

    //! Not allowed: a temporary Surface would be destroyed at the end of the statement.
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

//! A scoped lock on a surface's pixels.
//!
//! Some surfaces, such as those with RLE acceleration, must be locked before their pixels are accessed directly. A Lock
//! locks such a surface while it exists, and does nothing to a surface that doesn't need it, so make one whenever the
//! pixels are accessed through get()->pixels:
//!
//! @code{.cpp}
//! {
//!     Surface::Lock lock(surface);
//!     if (lock)
//!     {
//!         auto *pixels = static_cast<std::uint32_t *>(surface->pixels); // a 32-bit format
//!         pixels[0] = surface.mapRGB(0xFF, 0x00, 0x00);
//!     }
//! } // the surface is unlocked here
//! @endcode
//!
//! Locks nest, so a surface stays locked until its last Lock is destroyed. The Lock tests false if the Surface is
//! empty or locking fails; call SDL_GetError for the reason of a failure.
//!
//! The Lock keeps its own copy of the Surface, so the Surface may be reset, moved or destroyed meanwhile. The Lock
//! becomes empty after SDL_Quit and, for a borrowed Surface, once the surface is destroyed. A Lock can't be copied or
//! moved.
//!
//! @warning    Don't blit to or from a locked surface; the blit fails.
//! @warning    Pointers to the pixels must not be used after the Lock is destroyed.
//! @note       Keep the Lock in a named variable. A temporary Lock ends at the end of its statement.
//! @see SDL_LockSurface, SDL_UnlockSurface
class Surface::Lock {
  public:
    //! Locks a surface, if it must be locked.
    //!
    //! @see SDL_LockSurface
    explicit Lock(Surface &surface) noexcept;

    //! Unlocks the surface, if the constructor locked it.
    //!
    //! @see SDL_UnlockSurface
    ~Lock();

    Lock(Lock const &) = delete;

    //! Not allowed: a Lock is not copied.
    //!
    //! @return Never returns; the function is deleted.
    Lock &operator=(Lock const &) = delete;

    //! Tests whether the pixels can be accessed.
    //!
    //! A Lock is empty if its Surface was empty or locking failed. It also becomes empty after SDL_Quit and, for a
    //! borrowed Surface, once the surface is destroyed.
    //!
    //! @return true if the lock succeeded and the surface still exists.
    explicit operator bool() const noexcept { return static_cast<bool>(surface_); }

  private:
    Surface surface_;     // A copy of the locked Surface (a share, or a borrowed copy); empty if not valid.
    bool locked_ = false; // True if the constructor called SDL_LockSurface.
};

//! A scoped change of a surface's clip rectangle.
//!
//! The guard sets a new clip rectangle when it is created and puts the previous one back when it ends, so a block of
//! code can draw into part of a surface without disturbing its caller's clipping:
//!
//! @code{.cpp}
//! {
//!     Surface::ClipGuard clip(surface, &panelRect);
//!     surface.blit(icon, nullptr, &iconPosition);
//! } // the previous clip rectangle is back
//! @endcode
//!
//! The guard ends when it is destroyed or reset, or when another guard is move-assigned to it. It then puts back the
//! saved clip rectangle, whatever the clip rectangle is at that moment. The guard stays active when the new rectangle
//! misses the surface: the clip rectangle is still changed, to an empty one.
//!
//! If the constructor fails, the guard is empty (it tests false) and restores nothing; call SDL_GetError for the
//! reason. The guard keeps its own copy of the Surface, so the Surface may be reset, moved or destroyed meanwhile. The
//! guard becomes empty after SDL_Quit and, for a borrowed Surface, once the surface is destroyed; it then restores
//! nothing. Ending a guard leaves SDL_GetError unchanged. A guard can be moved but not copied. A moved-from or
//! default-constructed guard is empty; move-assign a guard to it to make it active.
//!
//! @warning    Nested guards on one surface must end in the reverse of the order they were made. If an outer guard
//!             ends before an inner one, the inner guard's saved clip rectangle is left in place afterward.
//! @note       Keep the guard in a named variable. A temporary guard ends at the end of its statement.
//! @see SDL_GetSurfaceClipRect, SDL_SetSurfaceClipRect
class Surface::ClipGuard {
  public:
    ClipGuard() noexcept;

    //! Saves the surface's clip rectangle and sets a new one.
    //!
    //! @see SDL_GetSurfaceClipRect, SDL_SetSurfaceClipRect
    ClipGuard(Surface &surface, SDL_Rect const *rect) noexcept;

    //! Restores the saved clip rectangle, if the guard is active.
    //!
    //! @see SDL_SetSurfaceClipRect
    ~ClipGuard();

    ClipGuard(ClipGuard const &) = delete;

    //! Not allowed: a ClipGuard can be moved but not copied.
    ClipGuard &operator=(ClipGuard const &) = delete;

    //! Moves a guard.
    ClipGuard(ClipGuard &&other) noexcept;

    //! Ends this guard and takes over another one.
    //!
    //! @see SDL_SetSurfaceClipRect
    ClipGuard &operator=(ClipGuard &&other) noexcept;

    //! Tests whether the guard is active.
    explicit operator bool() const noexcept;

    //! Ends the guard now.
    //!
    //! @see SDL_SetSurfaceClipRect
    void reset() noexcept;

  private:
    // Restores the saved clip rect if the guard is active and its surface still exists; SDL_GetError() is kept.
    void restore() noexcept;

    Surface surface_;     // A copy of the clipped Surface (a share, or a borrowed copy); empty if not active.
    SDL_Rect saved_{};    // The clip rect to restore.
    bool active_ = false; // True if the constructor saved a clip rect and set a new one.
};

inline Surface::Lock Surface::lock() & { return Lock(*this); }

} // namespace Sdlx
