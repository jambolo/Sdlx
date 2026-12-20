#include "Texture.h"

#include "Lifetime.h"
#include "Renderer.h"

#include <cassert>
#include <utility>

namespace Sdlx {

std::shared_ptr<detail::ObjectState> Texture::rendererStateOf(SDL_Texture *texture) noexcept {
    SDL_Renderer *renderer = SDL_GetRendererFromTexture(texture);
    SDL_PropertiesID props = renderer != nullptr ? SDL_GetRendererProperties(renderer) : 0;
    return props != 0 ? detail::getObjectState(props) : nullptr;
}

//! @details The pixels are undefined until they are written. The access mode fixes how they can be changed afterward,
//! so choose it for how the texture will be used.
//!
//! On failure, the Texture is empty; call SDL_GetError for the reason.
//!
//! @param renderer The renderer that will draw the texture
//! @param format The pixel format
//! @param access How the pixels will be changed: Texture::Access::STATIC for rare changes with update,
//!               Texture::Access::STREAMING for frequent changes with a Lock, or Texture::Access::TARGET to
//!               render to it
//! @param width,height The size, in pixels
//!
//! @par Example
//! @code{.cpp}
//! class MovingRectangleApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         window_ = Window("Moving Rectangle", 1024, 768, Window::Flags::RESIZABLE);
//!         renderer_ = Renderer(window_);
//!         texture_ = Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, Texture::Access::TARGET, 1024, 768);
//!         return texture_ ? Result::CONTINUE : Result::FAILURE;
//!     }
//!
//!     Result iterate() override
//!     {
//!         SDL_FRect r{static_cast<float>(SDL_rand(500)), static_cast<float>(SDL_rand(500)), 100, 50};
//!
//!         {
//!             // Draw to the texture until the guard puts the window back as the target.
//!             Renderer::TargetGuard target(renderer_, texture_);
//!             renderer_.setDrawColor(0x00, 0x00, 0x00, 0xFF);
//!             renderer_.clear();
//!             renderer_.drawRect(&r);
//!             renderer_.setDrawColor(0xFF, 0x00, 0x00, 0xFF);
//!             renderer_.fillRect(&r);
//!         }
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
//!     return Application::run<MovingRectangleApp>(argc, argv);
//! }
//! @endcode
Texture::Texture(Renderer const &renderer, SDL_PixelFormat format, Texture::Access access, int width, int height)
    : Texture(SDL_CreateTexture(renderer.get(), format, static_cast<SDL_TextureAccess>(access), width, height)) {}

//! @details The texture is created with Texture::Access::STATIC, so change its pixels afterward with update. Its
//! format is the closest one the renderer supports to the surface's format, and a surface with a color key or alpha
//! gives a texture with alpha. The surface is unchanged, and may be destroyed afterward.
//!
//! On failure, the Texture is empty; call SDL_GetError for the reason.
//!
//! @param renderer The renderer that will draw the texture
//! @param surface The surface to copy
//!
//! @par Example
//! @code{.cpp}
//! Surface surface(640, 480, SDL_PIXELFORMAT_RGBA8888);
//! if (!surface)
//! {
//!     SDL_Log("Surface creation failed: %s", SDL_GetError());
//!     return;
//! }
//!
//! Texture texture(renderer, surface);
//! if (!texture)
//! {
//!     SDL_Log("Texture creation failed: %s", SDL_GetError());
//!     return;
//! }
//!
//! // The surface can go now; the texture has its own copy of the pixels.
//! surface.reset();
//!
//! // Use the texture in rendering; it is destroyed when it goes out of scope.
//! @endcode
Texture::Texture(Renderer const &renderer, Surface const &surface)
    : Texture(SDL_CreateTextureFromSurface(renderer.get(), surface.get())) {}

//! @details The properties give the texture's format, access mode, size and colorspace, and can make a texture from
//! one that a graphics API created (see the SDL_PROP_TEXTURE_CREATE_* names).
//!
//! On failure, the Texture is empty; call SDL_GetError for the reason.
//!
//! @param renderer The renderer that will draw the texture
//! @param props The properties of the texture
Texture::Texture(Renderer const &renderer, Properties const &props)
    : Texture(SDL_CreateTextureWithProperties(renderer.get(), props.get())) {}

//! @details The texture is destroyed when the Texture and every copy of it have been destroyed. With nullptr, which is
//! the default, the Texture is empty. For a texture that something else owns, use share instead.
//!
//! On failure, the texture is destroyed and the Texture is empty; call SDL_GetError for the reason.
//!
//! @param texture The texture to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyTexture on the texture afterward.
//! @warning   The texture must exist: not destroyed.
Texture::Texture(SDL_Texture *texture) noexcept {
    if (texture != nullptr) {
        std::shared_ptr<detail::ObjectState> state = rendererStateOf(texture);
        if (state != nullptr) {
            texture_ = texture;
            rendererState_ = std::move(state);
        } else {
            SDL_DestroyTexture(texture);
        }
    }
}

//! @details Use it for a texture that something else owns, such as the current render target. The texture is not
//! destroyed while the Texture or a copy of it exists, even if its owner destroys it, unless its renderer is
//! destroyed.
//!
//! @param texture The texture to share. It may be nullptr, which gives an empty Texture.
//! @return A Texture that shares the texture, or an empty Texture on failure.
//! @warning   The texture must exist: not destroyed.
Texture Texture::share(SDL_Texture *texture) noexcept {
    Texture result;
    if (texture != nullptr) {
        std::shared_ptr<detail::ObjectState> state = rendererStateOf(texture);
        if (state != nullptr) {
            ++texture->refcount;
            result.texture_ = texture;
            result.rendererState_ = std::move(state);
        }
    }
    return result;
}

//! @details The texture itself is destroyed only if no other Texture shares it.
Texture::~Texture() {
    if (SDL_Texture *texture = get()) {
        SDL_DestroyTexture(texture);
    }
}

//! @details The copy shares the texture of other: a change made through one is seen through the other. A copy of an
//! empty Texture is empty.
//!
//! @param other The Texture to copy
Texture::Texture(Texture const &other) noexcept {
    if (SDL_Texture *texture = other.get()) {
        ++texture->refcount;
        texture_ = texture;
        rendererState_ = other.rendererState_;
    }
}

//! @details Afterward this Texture shares the texture of other. The texture it had before is destroyed if no other
//! Texture shares it.
//!
//! @param other The Texture to copy
//! @return This Texture.
Texture &Texture::operator=(Texture const &other) noexcept {
    Texture copy(other);
    swap(copy);
    return *this;
}

//! @details The new Texture takes over the texture of other, and other is left empty.
//!
//! @param other The Texture to move from
Texture::Texture(Texture &&other) noexcept : texture_(other.texture_), rendererState_(std::move(other.rendererState_)) {
    other.texture_ = nullptr;
    other.rendererState_.reset();
}

//! @details This Texture takes over the texture of other, and other is left empty. The texture it had before is
//! destroyed if no other Texture shares it.
//!
//! @param other The Texture to move from
//! @return This Texture.
// This doesn't use reset, because reset does nothing when given the texture it already holds. If both Textures share
// the texture, the other Texture's reference must still be released.
Texture &Texture::operator=(Texture &&other) noexcept {
    if (this != &other) {
        Texture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The pointer is for SDL functions that Texture doesn't provide. The Texture keeps ownership of the texture.
//!
//! @return The texture, or nullptr if the Texture is empty, which it is once its renderer has been destroyed.
//! @note   Do not call SDL_DestroyTexture on the returned pointer.
SDL_Texture *Texture::get() const noexcept {
    return rendererState_ != nullptr && rendererState_->alive() ? texture_ : nullptr;
}

//! @details Afterward the Texture is empty, and the caller is responsible for the texture. Other Textures that share
//! the texture are unaffected.
//!
//! @return The texture, or nullptr if the Texture is empty.
//! @note   The caller must call SDL_DestroyTexture on the returned pointer.
SDL_Texture *Texture::release() noexcept {
    SDL_Texture *result = get();
    texture_ = nullptr;
    rendererState_.reset();
    return result;
}

//! @details The Texture gives up its texture, which is destroyed if no other Texture shares it, and takes ownership of
//! the new one, as the constructor that takes an SDL_Texture does: on failure, the new texture is destroyed and the
//! Texture is empty. Nothing changes if the Texture already holds the new texture. With nullptr, which is the default,
//! the Texture becomes empty.
//!
//! @param texture The texture to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyTexture on the texture afterward.
//! @warning   The texture must exist: not destroyed.
void Texture::reset(SDL_Texture *texture /* = nullptr */) noexcept {
    if (texture != nullptr && texture == get()) {
        return;
    }
    Texture adopted(texture);
    swap(adopted);
}

//! @details No texture is destroyed.
//!
//! @param other The Texture to exchange with
void Texture::swap(Texture &other) noexcept {
    std::swap(texture_, other.texture_);
    rendererState_.swap(other.rendererState_);
}

//! @details The members are format, w and h, which are read-only, and refcount.
//!
//! @return The texture.
//! @warning    The behavior is undefined if the Texture is empty.
SDL_Texture *Texture::operator->() const noexcept {
    assert(get() != nullptr);
    return get();
}

//! @details Include Renderer.h to call this. The returned Renderer doesn't own the renderer: it never destroys it, and
//! becomes empty when the renderer is destroyed.
//!
//! @return The renderer; empty on failure, for example when the Texture is empty.
Renderer Texture::getRenderer() const { return Renderer::borrow(SDL_GetRendererFromTexture(get())); }

Texture::Lock::Lock(Texture const &texture, SDL_Rect const *rect, bool toSurface) noexcept {
    SDL_Texture *t = texture.get();
    bool locked = false;
    SDL_Surface *lockedSurface = nullptr;
    if (toSurface) {
        locked = SDL_LockTextureToSurface(t, rect, &lockedSurface);
    } else {
        locked = SDL_LockTexture(t, rect, &pixels_, &pitch_);
    }
    if (locked) {
        texture_ = texture;
        if (lockedSurface != nullptr) {
            surface_ = Surface::borrow(lockedSurface);
            pixels_ = lockedSurface->pixels;
            pitch_ = lockedSurface->pitch;
        }
    } else {
        pixels_ = nullptr;
        pitch_ = 0;
    }
}

//! @details Unlocking uploads the changes to the texture. Nothing happens if locking failed or the renderer has been
//! destroyed.
Texture::Lock::~Lock() {
    if (SDL_Texture *t = texture_.get()) {
        SDL_UnlockTexture(t);
    }
}

//! @details A Lock is empty if locking failed or the renderer has been destroyed.
//!
//! @return true if the texture is locked.
Texture::Lock::operator bool() const noexcept { return static_cast<bool>(texture_); }

//! @details The pointer is to the first pixel of the locked rectangle, and its rows are pitch bytes apart.
//!
//! @return The locked pixels, or nullptr if the Lock is empty.
void *Texture::Lock::pixels() const noexcept { return texture_ ? pixels_ : nullptr; }

//! @details The pitch can be larger than the width of the rectangle times the size of a pixel.
//!
//! @return The distance in bytes between rows of the locked pixels, or 0 if the Lock is empty.
int Texture::Lock::pitch() const noexcept { return texture_ ? pitch_ : 0; }

//! @details Only a Lock made by lockToSurface has a surface. The surface belongs to the texture: the returned Surface
//! never destroys it, and becomes empty when the lock ends.
//!
//! @return The surface; empty if locking failed or the Lock wasn't made by lockToSurface.
//! @warning    Do not share the surface (with Surface::share, for example); it belongs to the texture.
Surface Texture::Lock::surface() const noexcept { return surface_; }

} // namespace Sdlx
