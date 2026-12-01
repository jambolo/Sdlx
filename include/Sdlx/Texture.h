#pragma once

#include "Palette.h"
#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <memory>

namespace Sdlx
{

namespace detail
{
class ObjectState;
} // namespace detail

class Renderer;

//! A texture.
//!
//! A Texture owns one reference to at most one texture, and releases it when the Texture is destroyed or given a
//! different texture. The texture is freed when its last reference is released. A default-constructed or moved-from
//! Texture owns nothing.
//!
//! Copying a Texture adds a reference, so the copies share one texture: a change made through one, such as to its
//! pixels or color modulation, is seen through all of them. Moving a Texture transfers its reference without changing
//! the count. share makes a Texture that adds a reference to an existing texture.
//!
//! A Texture is created from a Renderer, by the constructors or by Renderer::createTexture. Every Texture observes its
//! renderer and reads as empty (get is nullptr, and the destructor does nothing) once the renderer is destroyed:
//! directly, with its window (directly or through a parent window), when video quits, or at SDL_Quit. So a Texture may
//! outlive its renderer.
//!
//! A Texture never converts implicitly to SDL_Texture *. Call get for the pointer, or release to give up ownership of
//! it.
//!
//! @warning    The reference count is not atomic, and renderers must be used on the thread that created them. Use
//!             Textures only on their renderer's thread.
//! @warning    A raw SDL_DestroyTexture on get bypasses the reference count.
//! @see SDL_Texture, SDL_DestroyTexture
class Texture
{
  public:
    //! Creates a texture with undefined pixels.
    //!
    //! @see SDL_CreateTexture
    Texture(Renderer const &renderer, SDL_PixelFormat format, SDL_TextureAccess access, int width, int height);

    //! Creates a static texture with a copy of a surface's pixels.
    //!
    //! @see SDL_CreateTextureFromSurface
    Texture(Renderer const &renderer, Surface const &surface);

    //! Creates a texture with properties.
    //!
    //! @see SDL_CreateTextureWithProperties
    Texture(Renderer const &renderer, Properties const &props);

    //! Takes ownership of a texture.
    explicit Texture(SDL_Texture *texture = nullptr) noexcept;

    //! Makes a Texture that shares a texture, adding a reference to it.
    [[nodiscard]] static Texture share(SDL_Texture *texture) noexcept;

    //! Releases the texture's reference, unless the renderer is destroyed.
    //!
    //! @see SDL_DestroyTexture
    ~Texture();

    //! Copies a Texture by sharing its texture.
    Texture(Texture const &other) noexcept;

    //! Assigns a Texture by sharing its texture.
    Texture &operator=(Texture const &other) noexcept;

    //! Moves a Texture, transferring its reference.
    Texture(Texture &&other) noexcept;

    //! Move-assigns a Texture, transferring its reference.
    Texture &operator=(Texture &&other) noexcept;

    //! Returns the owned texture.
    SDL_Texture *get() const noexcept;

    //! Releases ownership of the owned texture.
    SDL_Texture *release() noexcept;

    //! Gains ownership of a new texture, releasing the old one if there is one.
    void reset(SDL_Texture *texture = nullptr) noexcept;

    //! Exchanges the textures of two Textures.
    void swap(Texture &other) noexcept;

    //! Exchanges the textures of two Textures.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Textures to exchange
    friend void swap(Texture &a, Texture &b) noexcept { a.swap(b); }

    //! Returns true if a texture is owned and its renderer is not destroyed.
    //! @return True if get is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Accesses the members of the owned texture.
    SDL_Texture *operator->() const noexcept;

    //! @name Texture values
    //! These get and set a texture's values. A function that returns bool returns false on failure (for example, when
    //! no texture is owned); call SDL_GetError for the reason. The color and alpha modulation and the blend and scale
    //! modes apply when the texture is rendered.
    //! @{

    //! Returns the texture's properties.
    //! @return A borrowed Properties that never destroys them, because they are destroyed with the texture; empty if
    //!         there is no texture.
    //! @see SDL_GetTextureProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetTextureProperties(get())); }

    //! Returns the renderer that created the texture.
    Renderer getRenderer() const;

    //! Gets the size of the texture, in pixels.
    //!
    //! @param	width,height	Receive the size, or 0 on failure
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureSize
    bool getSize(float &width, float &height) const { return SDL_GetTextureSize(get(), &width, &height); }

    //! Sets the color modulation.
    //!
    //! @param	r,g,b	The values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureColorMod
    bool setColorMod(Uint8 r, Uint8 g, Uint8 b) { return SDL_SetTextureColorMod(get(), r, g, b); }

    //! Sets the color modulation, as values from 0 to 1.
    //!
    //! @param	r,g,b	The values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureColorModFloat
    bool setColorModFloat(float r, float g, float b) { return SDL_SetTextureColorModFloat(get(), r, g, b); }

    //! Gets the color modulation.
    //!
    //! @param	r,g,b	Receive the values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureColorMod
    bool getColorMod(Uint8 &r, Uint8 &g, Uint8 &b) const { return SDL_GetTextureColorMod(get(), &r, &g, &b); }

    //! Gets the color modulation, as values from 0 to 1.
    //!
    //! @param	r,g,b	Receive the values multiplied into each color component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureColorModFloat
    bool getColorModFloat(float &r, float &g, float &b) const
    {
        return SDL_GetTextureColorModFloat(get(), &r, &g, &b);
    }

    //! Sets the alpha modulation.
    //!
    //! @param	alpha	The value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureAlphaMod
    bool setAlphaMod(Uint8 alpha) { return SDL_SetTextureAlphaMod(get(), alpha); }

    //! Sets the alpha modulation, as a value from 0 to 1.
    //!
    //! @param	alpha	The value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureAlphaModFloat
    bool setAlphaModFloat(float alpha) { return SDL_SetTextureAlphaModFloat(get(), alpha); }

    //! Gets the alpha modulation.
    //!
    //! @param	alpha	Receives the value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureAlphaMod
    bool getAlphaMod(Uint8 &alpha) const { return SDL_GetTextureAlphaMod(get(), &alpha); }

    //! Gets the alpha modulation, as a value from 0 to 1.
    //!
    //! @param	alpha	Receives the value multiplied into the alpha component
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureAlphaModFloat
    bool getAlphaModFloat(float &alpha) const { return SDL_GetTextureAlphaModFloat(get(), &alpha); }

    //! Sets the blend mode.
    //!
    //! @param	blendMode	The blend mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureBlendMode
    bool setBlendMode(SDL_BlendMode blendMode) { return SDL_SetTextureBlendMode(get(), blendMode); }

    //! Gets the blend mode.
    //!
    //! @param	blendMode	Receives the blend mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureBlendMode
    bool getBlendMode(SDL_BlendMode &blendMode) const { return SDL_GetTextureBlendMode(get(), &blendMode); }

    //! Sets the scale mode used when the texture is scaled.
    //!
    //! @param	scaleMode	The scale mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureScaleMode
    bool setScaleMode(SDL_ScaleMode scaleMode) { return SDL_SetTextureScaleMode(get(), scaleMode); }

    //! Gets the scale mode used when the texture is scaled.
    //!
    //! @param	scaleMode	Receives the scale mode
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureScaleMode
    bool getScaleMode(SDL_ScaleMode &scaleMode) const { return SDL_GetTextureScaleMode(get(), &scaleMode); }

    //! Sets the palette of a texture with an indexed format.
    //!
    //! @param	palette		The palette
    //! @note   The texture adds its own reference to the palette, so the Palette may be destroyed afterward.
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTexturePalette
    bool setPalette(Palette const &palette) { return SDL_SetTexturePalette(get(), palette.get()); }

    //! Returns the palette of the texture.
    //!
    //! @return The palette, or a Palette that owns nothing if there is none.
    //! @note   The returned Palette shares the texture's palette, so changes to its colors are seen by the texture.
    //!         It holds its own reference, so it stays valid if the texture is destroyed or its palette replaced.
    //! @see SDL_GetTexturePalette
    Palette getPalette() const { return Palette::share(SDL_GetTexturePalette(get())); }

    //! @}

    //! @name Updating the pixels
    //! These copy new pixels into a texture. They are slow; for a texture that changes often, create it with
    //! SDL_TEXTUREACCESS_STREAMING and use a Lock. They return false on failure (for example, when no texture is
    //! owned); call SDL_GetError for the reason.
    //! @{

    //! Copies pixels into a rectangle of the texture.
    //!
    //! @param	rect	The rectangle to update, or nullptr for the whole texture
    //! @param	pixels	The pixel data, in the texture's format
    //! @param	pitch	The distance in bytes between rows of the pixel data
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateTexture
    bool update(SDL_Rect const *rect, void const *pixels, int pitch)
    {
        return SDL_UpdateTexture(get(), rect, pixels, pitch);
    }

    //! Copies planar YUV pixels into a rectangle of a YV12 or IYUV texture.
    //!
    //! @param	rect			The rectangle to update, or nullptr for the whole texture
    //! @param	yPlane,yPitch	The Y plane and the distance in bytes between its rows
    //! @param	uPlane,uPitch	The U plane and the distance in bytes between its rows
    //! @param	vPlane,vPitch	The V plane and the distance in bytes between its rows
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateYUVTexture
    bool updateYUV(SDL_Rect const *rect, Uint8 const *yPlane, int yPitch, Uint8 const *uPlane, int uPitch,
                   Uint8 const *vPlane, int vPitch)
    {
        return SDL_UpdateYUVTexture(get(), rect, yPlane, yPitch, uPlane, uPitch, vPlane, vPitch);
    }

    //! Copies planar Y and interleaved UV pixels into a rectangle of an NV12 or NV21 texture.
    //!
    //! @param	rect				The rectangle to update, or nullptr for the whole texture
    //! @param	yPlane,yPitch		The Y plane and the distance in bytes between its rows
    //! @param	uvPlane,uvPitch		The UV plane and the distance in bytes between its rows
    //! @return True on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateNVTexture
    bool updateNV(SDL_Rect const *rect, Uint8 const *yPlane, int yPitch, Uint8 const *uvPlane, int uvPitch)
    {
        return SDL_UpdateNVTexture(get(), rect, yPlane, yPitch, uvPlane, uvPitch);
    }

    //! @}

    class Lock;

    //! Locks a rectangle of a streaming texture for direct access to its pixels.
    //!
    //! The texture stays locked for the lifetime of the returned Lock. On failure, the Lock is not valid; call
    //! SDL_GetError for the reason.
    //! @param	rect	The rectangle to lock, or nullptr for the whole texture
    //! @return A Lock on this Texture: `auto lock = texture.lock();`
    //! @warning    Keep the result. A discarded Lock unlocks the texture at the end of the statement.
    //! @see SDL_LockTexture
    [[nodiscard]] Lock lock(SDL_Rect const *rect = nullptr) &;

    //! Deleted: a temporary Texture would be destroyed at the end of the statement.
    //!
    //! @param	rect	The rectangle to lock
    Lock lock(SDL_Rect const *rect = nullptr) && = delete;

    //! Locks a rectangle of a streaming texture for access to its pixels through a surface.
    //!
    //! The texture stays locked for the lifetime of the returned Lock. On failure, the Lock is not valid; call
    //! SDL_GetError for the reason.
    //! @param	rect	The rectangle to lock, or nullptr for the whole texture
    //! @return A Lock on this Texture, whose surface is the locked rectangle: `auto lock = texture.lockToSurface();`
    //! @warning    Keep the result. A discarded Lock unlocks the texture at the end of the statement.
    //! @see SDL_LockTextureToSurface
    [[nodiscard]] Lock lockToSurface(SDL_Rect const *rect = nullptr) &;

    //! Deleted: a temporary Texture would be destroyed at the end of the statement.
    //!
    //! @param	rect	The rectangle to lock
    Lock lockToSurface(SDL_Rect const *rect = nullptr) && = delete;

  private:
    // Returns the state block of a texture's renderer, or nullptr if there is none.
    static std::shared_ptr<detail::ObjectState> rendererStateOf(SDL_Texture *texture) noexcept;

    SDL_Texture *texture_ = nullptr;                     // The texture; nullptr if empty.
    std::shared_ptr<detail::ObjectState> rendererState_; // The state block of the texture's renderer; nullptr if empty.
};

//! A lock on a rectangle of a streaming Texture's pixels, held for the lifetime of the Lock.
//!
//! While a texture is locked, its pixels can be written directly, through pixels and pitch, or through surface
//! if the Lock was made by lockToSurface. The destructor unlocks the texture, which uploads the changes. A Lock
//! can't be copied or moved.
//!
//! The Lock holds a share of its texture, so the Texture it was made from may be reset, moved or destroyed meanwhile.
//! It reads as false once the renderer is destroyed.
//!
//! Only a texture created with SDL_TEXTUREACCESS_STREAMING can be locked. The locked pixels are write-only: they
//! don't hold the texture's current contents, so write every pixel in the rectangle.
//!
//! @warning    Locks don't nest. Don't lock a texture that is already locked, and don't render a locked texture.
//! @warning    Pointers to the pixels must not be used after the Lock is destroyed.
class Texture::Lock
{
  public:
    //! Unlocks the texture, if it was locked.
    //!
    //! @see SDL_UnlockTexture
    ~Lock();

    //! Not allowed: a Lock is not copied.
    Lock(Lock const &) = delete;

    //! Not allowed: a Lock is not copied.
    Lock &operator=(Lock const &) = delete;

    //! Returns true if the lock succeeded and the renderer is not destroyed.
    explicit operator bool() const noexcept;

    //! Returns the locked pixels.
    void *pixels() const noexcept;

    //! Returns the distance in bytes between rows of the locked pixels.
    int pitch() const noexcept;

    //! Returns a surface for the locked pixels.
    Surface surface() const noexcept;

  private:
    friend class Texture;

    // Locks a texture, to a surface if toSurface is true.
    Lock(Texture const &texture, SDL_Rect const *rect, bool toSurface) noexcept;

    Texture texture_;        // A share of the locked texture; empty if the lock failed.
    void *pixels_ = nullptr; // The locked pixels.
    int pitch_ = 0;          // The distance in bytes between rows of the locked pixels.
    Surface surface_;        // lockToSurface only: the locked rectangle as a borrowed Surface.
};

inline Texture::Lock Texture::lock(SDL_Rect const *rect) &
{
    return Lock(*this, rect, false);
}

inline Texture::Lock Texture::lockToSurface(SDL_Rect const *rect) &
{
    return Lock(*this, rect, true);
}

} // namespace Sdlx
