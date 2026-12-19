#pragma once

#include "Enums.h"
#include "Palette.h"
#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <type_traits>

namespace Sdlx {

namespace detail {
class ObjectState;
} // namespace detail

class Renderer;

//! An image that a Renderer can draw.
//!
//! A texture holds pixels in a form its renderer can draw efficiently. Create one from a Renderer, with a size and
//! format or from a Surface, and draw it with Renderer::drawTexture and its variants. Change its pixels with update,
//! with a Lock (streaming textures), or by rendering to it (Renderer::setTarget). Its color and alpha modulation,
//! blend mode and scale mode apply whenever it is drawn.
//!
//! Copies of a Texture share one texture, which is destroyed with the last copy. A change made through one copy is
//! seen through all of them.
//!
//! A texture belongs to its renderer. When the renderer is destroyed, every Texture made from it becomes empty: get
//! returns nullptr and its functions fail. A default-constructed or moved-from Texture is empty too.
//!
//! get returns the SDL_Texture, for SDL functions that Texture doesn't provide.
//!
//! @warning    Use a Texture only on its renderer's thread.
//! @warning    Do not call SDL_DestroyTexture on the pointer that get returns.
//! @see SDL_Texture, SDL_DestroyTexture
class Texture {
  public:
    //! How a texture is accessed.
    //!
    //! @see SDL_TextureAccess
    enum class Access : std::underlying_type_t<SDL_TextureAccess> {
        //! Changes rarely, not lockable.
        STATIC = SDL_TEXTUREACCESS_STATIC,
        //! Changes frequently, lockable.
        STREAMING = SDL_TEXTUREACCESS_STREAMING,
        //! Texture can be used as a render target.
        TARGET = SDL_TEXTUREACCESS_TARGET,
    };

    //! Creates a texture of a given size and format.
    //!
    //! @see SDL_CreateTexture
    Texture(Renderer const &renderer, SDL_PixelFormat format, Access access, int width, int height);

    //! Creates a texture with a copy of a surface's pixels.
    //!
    //! @see SDL_CreateTextureFromSurface
    Texture(Renderer const &renderer, Surface const &surface);

    //! Creates a texture with properties.
    //!
    //! @see SDL_CreateTextureWithProperties
    Texture(Renderer const &renderer, Properties const &props);

    //! Takes ownership of a texture.
    explicit Texture(SDL_Texture *texture = nullptr) noexcept;

    //! Makes a Texture that shares a texture with its owner.
    [[nodiscard]] static Texture share(SDL_Texture *texture) noexcept;

    //! Destroys the Texture.
    //!
    //! @see SDL_DestroyTexture
    ~Texture();

    //! Copies a Texture.
    Texture(Texture const &other) noexcept;

    //! Assigns a copy of a Texture.
    Texture &operator=(Texture const &other) noexcept;

    //! Moves a Texture.
    Texture(Texture &&other) noexcept;

    //! Move-assigns a Texture.
    Texture &operator=(Texture &&other) noexcept;

    //! Returns the texture.
    SDL_Texture *get() const noexcept;

    //! Gives up ownership of the texture.
    SDL_Texture *release() noexcept;

    //! Replaces the texture.
    void reset(SDL_Texture *texture = nullptr) noexcept;

    //! Exchanges the textures of two Textures.
    void swap(Texture &other) noexcept;

    //! Exchanges the textures of two Textures.
    //!
    //! Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Textures to exchange
    friend void swap(Texture &a, Texture &b) noexcept { a.swap(b); }

    //! Tests whether the Texture holds a texture.
    //!
    //! A Texture is empty if it was default-constructed, moved from or reset, or if its renderer has been destroyed.
    //!
    //! @return true if the Texture holds a texture.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Accesses the members of the texture.
    SDL_Texture *operator->() const noexcept;

    //! @name Texture values
    //! These get and set the texture's values. A function that returns bool returns false on failure, for example when
    //! the Texture is empty; call SDL_GetError for the reason. The color and alpha modulation and the blend and scale
    //! modes apply whenever the texture is drawn.
    //! @{

    //! Returns the texture's properties.
    //!
    //! The properties include the texture's format, access mode, size and colorspace (see the SDL_PROP_TEXTURE_*
    //! names). They belong to the texture and are destroyed with it, so the returned Properties never destroys them.
    //!
    //! @return The properties; empty if the Texture is empty.
    //! @see SDL_GetTextureProperties
    Properties getProperties() const { return Properties::borrow(SDL_GetTextureProperties(get())); }

    //! Returns the renderer that created the texture.
    //!
    //! @see SDL_GetRendererFromTexture
    Renderer getRenderer() const;

    //! Gets the size of the texture.
    //!
    //! The width and height are in pixels. On failure, both are set to 0.
    //!
    //! @param width,height Receive the size, or 0 on failure
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureSize
    bool getSize(float &width, float &height) const { return SDL_GetTextureSize(get(), &width, &height); }

    //! Sets the color modulation.
    //!
    //! When the texture is drawn, each color component of its pixels is multiplied by the matching value divided by
    //! 255. The default, 255 for each, leaves the colors unchanged.
    //!
    //! @param r,g,b The values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureColorMod
    bool setColorMod(std::uint8_t r, std::uint8_t g, std::uint8_t b) { return SDL_SetTextureColorMod(get(), r, g, b); }

    //! Sets the color modulation, as values from 0 to 1.
    //!
    //! When the texture is drawn, each color component of its pixels is multiplied by the matching value. The default,
    //! 1 for each, leaves the colors unchanged.
    //!
    //! @param r,g,b The values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureColorModFloat
    bool setColorModFloat(float r, float g, float b) { return SDL_SetTextureColorModFloat(get(), r, g, b); }

    //! Gets the color modulation.
    //!
    //! The values are from 0 to 255, as setColorMod takes them. Values set with setColorModFloat are converted.
    //!
    //! @param r,g,b Receive the values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureColorMod
    bool getColorMod(std::uint8_t &r, std::uint8_t &g, std::uint8_t &b) const {
        return SDL_GetTextureColorMod(get(), &r, &g, &b);
    }

    //! Gets the color modulation, as values from 0 to 1.
    //!
    //! The values are as setColorModFloat takes them. Values set with setColorMod are divided by 255.
    //!
    //! @param r,g,b Receive the values multiplied into each color component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureColorModFloat
    bool getColorModFloat(float &r, float &g, float &b) const { return SDL_GetTextureColorModFloat(get(), &r, &g, &b); }

    //! Sets the alpha modulation.
    //!
    //! When the texture is drawn, the alpha component of its pixels is multiplied by the value divided by 255. The
    //! default, 255, leaves the alpha unchanged.
    //!
    //! @param alpha The value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureAlphaMod
    bool setAlphaMod(std::uint8_t alpha) { return SDL_SetTextureAlphaMod(get(), alpha); }

    //! Sets the alpha modulation, as a value from 0 to 1.
    //!
    //! When the texture is drawn, the alpha component of its pixels is multiplied by the value. The default, 1, leaves
    //! the alpha unchanged.
    //!
    //! @param alpha The value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureAlphaModFloat
    bool setAlphaModFloat(float alpha) { return SDL_SetTextureAlphaModFloat(get(), alpha); }

    //! Gets the alpha modulation.
    //!
    //! The value is from 0 to 255, as setAlphaMod takes it. A value set with setAlphaModFloat is converted.
    //!
    //! @param alpha Receives the value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureAlphaMod
    bool getAlphaMod(std::uint8_t &alpha) const { return SDL_GetTextureAlphaMod(get(), &alpha); }

    //! Gets the alpha modulation, as a value from 0 to 1.
    //!
    //! The value is as setAlphaModFloat takes it. A value set with setAlphaMod is divided by 255.
    //!
    //! @param alpha Receives the value multiplied into the alpha component
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureAlphaModFloat
    bool getAlphaModFloat(float &alpha) const { return SDL_GetTextureAlphaModFloat(get(), &alpha); }

    //! Sets the blend mode.
    //!
    //! The blend mode decides how the texture's pixels are combined with those of the render target when the texture
    //! is drawn. If the renderer doesn't support the mode, or the mode is BlendMode::INVALID, this returns false and
    //! the blend mode is unchanged.
    //!
    //! @param blendMode The blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureBlendMode
    bool setBlendMode(BlendMode blendMode) {
        return SDL_SetTextureBlendMode(get(), static_cast<SDL_BlendMode>(blendMode));
    }

    //! Gets the blend mode.
    //!
    //! The blend mode decides how the texture's pixels are combined with those of the render target when the texture
    //! is drawn.
    //!
    //! @param blendMode Receives the blend mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureBlendMode
    bool getBlendMode(BlendMode &blendMode) const {
        auto sdlMode = static_cast<SDL_BlendMode>(blendMode);
        bool const result = SDL_GetTextureBlendMode(get(), &sdlMode);
        blendMode = static_cast<BlendMode>(sdlMode);
        return result;
    }

    //! Sets the scale mode used when the texture is scaled.
    //!
    //! The scale mode decides how the texture's pixels are sampled when it is drawn at a size other than its own. A
    //! new texture has its renderer's default scale mode (see Renderer::setDefaultTextureScaleMode), which is
    //! ScaleMode::LINEAR unless it was changed. ScaleMode::INVALID makes this fail.
    //!
    //! @param scaleMode The scale mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_SetTextureScaleMode
    bool setScaleMode(ScaleMode scaleMode) {
        return SDL_SetTextureScaleMode(get(), static_cast<SDL_ScaleMode>(scaleMode));
    }

    //! Gets the scale mode used when the texture is scaled.
    //!
    //! The scale mode decides how the texture's pixels are sampled when it is drawn at a size other than its own.
    //!
    //! @param scaleMode Receives the scale mode
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_GetTextureScaleMode
    bool getScaleMode(ScaleMode &scaleMode) const {
        auto sdlMode = static_cast<SDL_ScaleMode>(scaleMode);
        bool const result = SDL_GetTextureScaleMode(get(), &sdlMode);
        scaleMode = static_cast<ScaleMode>(sdlMode);
        return result;
    }

    //! Sets the palette of a texture with an indexed format.
    //!
    //! The palette gives the colors of the texture's pixel values when it is drawn. One palette can be used by many
    //! textures and surfaces; a later change to its colors is seen by all of them.
    //!
    //! @param palette The palette
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @note   The texture keeps the palette alive, so the Palette may be destroyed afterward.
    //! @see SDL_SetTexturePalette
    bool setPalette(Palette const &palette) { return SDL_SetTexturePalette(get(), palette.get()); }

    //! Returns the palette of the texture.
    //!
    //! Only a texture with an indexed format has a palette.
    //!
    //! @return The palette, or an empty Palette if there is none.
    //! @note   The returned Palette shares the texture's palette, so changes to its colors are seen by the texture.
    //!         It keeps the palette alive, so it stays valid if the texture is destroyed or its palette replaced.
    //! @see SDL_GetTexturePalette
    Palette getPalette() const { return Palette::share(SDL_GetTexturePalette(get())); }

    //! @}

    //! @name Updating the pixels
    //! These copy new pixels into a texture. They are slow; for a texture that changes often, create it with
    //! Texture::Access::STREAMING and use a Lock. They return false on failure, for example when the Texture is empty;
    //! call SDL_GetError for the reason.
    //! @{

    //! Copies pixels into a rectangle of the texture.
    //!
    //! The pixels must be in the texture's format. They are copied, so the buffer can be reused afterward.
    //!
    //! @param rect The rectangle to update, or nullptr for the whole texture
    //! @param pixels The pixel data, in the texture's format
    //! @param pitch The distance in bytes between rows of the pixel data
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateTexture
    bool update(SDL_Rect const *rect, void const *pixels, int pitch) {
        return SDL_UpdateTexture(get(), rect, pixels, pitch);
    }

    //! Copies planar YUV pixels into a rectangle of a YV12 or IYUV texture.
    //!
    //! The Y, U and V planes are given separately, so they need not be stored together.
    //!
    //! @param rect The rectangle to update, or nullptr for the whole texture
    //! @param yPlane,yPitch The Y plane and the distance in bytes between its rows
    //! @param uPlane,uPitch The U plane and the distance in bytes between its rows
    //! @param vPlane,vPitch The V plane and the distance in bytes between its rows
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateYUVTexture
    bool updateYUV(SDL_Rect const *rect, std::uint8_t const *yPlane, int yPitch, std::uint8_t const *uPlane, int uPitch,
                   std::uint8_t const *vPlane, int vPitch) {
        return SDL_UpdateYUVTexture(get(), rect, yPlane, yPitch, uPlane, uPitch, vPlane, vPitch);
    }

    //! Copies planar Y and interleaved UV pixels into a rectangle of an NV12 or NV21 texture.
    //!
    //! The Y plane and the UV plane are given separately, so they need not be stored together.
    //!
    //! @param rect The rectangle to update, or nullptr for the whole texture
    //! @param yPlane,yPitch The Y plane and the distance in bytes between its rows
    //! @param uvPlane,uvPitch The UV plane and the distance in bytes between its rows
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    //! @see SDL_UpdateNVTexture
    bool updateNV(SDL_Rect const *rect, std::uint8_t const *yPlane, int yPitch, std::uint8_t const *uvPlane,
                  int uvPitch) {
        return SDL_UpdateNVTexture(get(), rect, yPlane, yPitch, uvPlane, uvPitch);
    }

    //! @}

    class Lock;

    //! Locks a rectangle of a streaming texture for direct access to its pixels.
    //!
    //! The texture stays locked while the returned Lock exists, and Lock::pixels and Lock::pitch give the locked
    //! pixels. Only a texture created with Texture::Access::STREAMING can be locked. On failure, the Lock tests false;
    //! call SDL_GetError for the reason. Lock has an example.
    //!
    //! @param rect The rectangle to lock, or nullptr for the whole texture
    //! @return A Lock on the texture: `auto lock = texture.lock();`
    //! @warning    Keep the result. A discarded Lock unlocks the texture at the end of the statement.
    //! @see SDL_LockTexture
    [[nodiscard]] Lock lock(SDL_Rect const *rect = nullptr) &;

    //! Not allowed: a temporary Texture would be destroyed at the end of the statement.
    //!
    //! @param rect The rectangle to lock
    Lock lock(SDL_Rect const *rect = nullptr) && = delete;

    //! Locks a rectangle of a streaming texture for access to its pixels through a surface.
    //!
    //! The texture stays locked while the returned Lock exists, and Lock::surface gives the locked rectangle as a
    //! Surface, so the Surface functions can draw into it. Only a texture created with Texture::Access::STREAMING can
    //! be locked. On failure, the Lock tests false; call SDL_GetError for the reason.
    //!
    //! @param rect The rectangle to lock, or nullptr for the whole texture
    //! @return A Lock on the texture, whose surface is the locked rectangle: `auto lock = texture.lockToSurface();`
    //! @warning    Keep the result. A discarded Lock unlocks the texture at the end of the statement.
    //! @see SDL_LockTextureToSurface
    [[nodiscard]] Lock lockToSurface(SDL_Rect const *rect = nullptr) &;

    //! Not allowed: a temporary Texture would be destroyed at the end of the statement.
    //!
    //! @param rect The rectangle to lock
    Lock lockToSurface(SDL_Rect const *rect = nullptr) && = delete;

  private:
    // Returns the state block of a texture's renderer, or nullptr if there is none.
    static std::shared_ptr<detail::ObjectState> rendererStateOf(SDL_Texture *texture) noexcept;

    SDL_Texture *texture_ = nullptr;                     // The texture; nullptr if empty.
    std::shared_ptr<detail::ObjectState> rendererState_; // The state block of the texture's renderer; nullptr if empty.
};

//! A scoped lock on a rectangle of a streaming texture's pixels.
//!
//! A Lock gives direct access to the pixels of a texture created with Texture::Access::STREAMING. Make one with
//! Texture::lock, for the pixels and their pitch, or with Texture::lockToSurface, for a Surface of them as well. When
//! the Lock is destroyed, the texture is unlocked and the changes are uploaded:
//!
//! @code{.cpp}
//! {
//!     auto lock = texture.lock();
//!     if (lock)
//!     {
//!         auto *row = static_cast<std::uint8_t *>(lock.pixels());
//!         for (int y = 0; y < height; ++y, row += lock.pitch())
//!             SDL_memset(row, 0xFF, width * 4); // 4 bytes per pixel: white
//!     }
//! } // the texture is unlocked here
//! @endcode
//!
//! The locked pixels are write-only: they don't hold the texture's current contents, so write every pixel in the
//! rectangle.
//!
//! If locking fails, the Lock tests false; call SDL_GetError for the reason. The Lock keeps the texture alive, so the
//! Texture it was made from may be reset, moved or destroyed meanwhile. When the renderer is destroyed, the Lock
//! becomes empty. A Lock can't be copied or moved.
//!
//! @warning    Locks don't nest. Don't lock a texture that is already locked, and don't render a locked texture.
//! @warning    Pointers to the pixels must not be used after the Lock is destroyed.
//! @note       Keep the Lock in a named variable. A temporary Lock ends at the end of its statement.
//! @see SDL_LockTexture, SDL_LockTextureToSurface, SDL_UnlockTexture
class Texture::Lock {
  public:
    //! Unlocks the texture.
    //!
    //! @see SDL_UnlockTexture
    ~Lock();

    Lock(Lock const &) = delete;

    //! Not allowed: a Lock is not copied.
    Lock &operator=(Lock const &) = delete;

    //! Tests whether the texture is locked.
    explicit operator bool() const noexcept;

    //! Returns the locked pixels.
    void *pixels() const noexcept;

    //! Returns the distance in bytes between rows of the locked pixels.
    int pitch() const noexcept;

    //! Returns a Surface of the locked pixels.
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

inline Texture::Lock Texture::lock(SDL_Rect const *rect) & { return Lock(*this, rect, false); }

inline Texture::Lock Texture::lockToSurface(SDL_Rect const *rect) & { return Lock(*this, rect, true); }

} // namespace Sdlx
