#include "Texture.h"

#include "Lifetime.h"
#include "Renderer.h"

#include <cassert>
#include <utility>

namespace Sdlx
{

std::shared_ptr<detail::ObjectState> Texture::rendererStateOf(SDL_Texture *texture) noexcept
{
    SDL_Renderer *renderer = SDL_GetRendererFromTexture(texture);
    SDL_PropertiesID props = renderer != nullptr ? SDL_GetRendererProperties(renderer) : 0;
    return props != 0 ? detail::getObjectState(props) : nullptr;
}

//! @details The pixels are undefined until they are written. On failure (including an empty or destroyed Renderer),
//! the Texture owns nothing; call SDL_GetError for the reason.
//! @param	renderer		The renderer that will draw the texture.
//! @param	format			The pixel format.
//! @param	access			How the texture will be changed: SDL_TEXTUREACCESS_STATIC (rarely, with update),
//!							SDL_TEXTUREACCESS_STREAMING (often, with a Lock), or SDL_TEXTUREACCESS_TARGET (by
//!							rendering to it).
//! @param	width,height	The size of the texture, in pixels.
//!
//! @par Example
//! @code{.cpp}
//! class MovingRectangleApp : public Application
//! {
//!   public:
//!     Result init(std::vector<std::string> const &) override
//!     {
//!         window_ = Window("Moving Rectangle", 1024, 768, SDL_WINDOW_RESIZABLE);
//!         renderer_ = Renderer(window_);
//!         texture_ = Texture(renderer_, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, 1024, 768);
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
Texture::Texture(Renderer const &renderer, SDL_PixelFormat format, SDL_TextureAccess access, int width, int height)
    : Texture(SDL_CreateTexture(renderer.get(), format, access, width, height))
{
}

//! @details On failure, the Texture owns nothing; call SDL_GetError for the reason.
//! @param	renderer	The renderer that will draw the texture.
//! @param	surface		The surface to copy. It is unchanged, and may be destroyed afterward.
//! @note   The texture's format is the closest one the renderer supports to the surface's format. A surface with a
//!         color key or alpha gives a texture with alpha.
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
    : Texture(SDL_CreateTextureFromSurface(renderer.get(), surface.get()))
{
}

//! @details On failure, the Texture owns nothing; call SDL_GetError for the reason.
//! @param	renderer	The renderer that will draw the texture.
//! @param	props		The properties of the texture.
Texture::Texture(Renderer const &renderer, Properties const &props)
    : Texture(SDL_CreateTextureWithProperties(renderer.get(), props.get()))
{
}

//! @param	texture		The texture to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyTexture. The texture must be live.
Texture::Texture(SDL_Texture *texture) noexcept
{
    if (texture != nullptr)
    {
        std::shared_ptr<detail::ObjectState> state = rendererStateOf(texture);
        if (state != nullptr)
        {
            texture_ = texture;
            rendererState_ = std::move(state);
        }
        else
        {
            SDL_DestroyTexture(texture);
        }
    }
}

//! @param	texture		The texture to share. It may be nullptr, which gives an empty Texture.
//! @return A Texture that holds its own reference to the texture.
//! @warning   The texture must be live.
Texture Texture::share(SDL_Texture *texture) noexcept
{
    Texture result;
    if (texture != nullptr)
    {
        std::shared_ptr<detail::ObjectState> state = rendererStateOf(texture);
        if (state != nullptr)
        {
            ++texture->refcount;
            result.texture_ = texture;
            result.rendererState_ = std::move(state);
        }
    }
    return result;
}

//! @details The reference is released unless the renderer is destroyed.
Texture::~Texture()
{
    if (SDL_Texture *texture = get())
    {
        SDL_DestroyTexture(texture);
    }
}

//! @param	other	The Texture to share.
//! @note   The copy shares the other Texture's texture. A copy of an empty Texture is empty.
Texture::Texture(Texture const &other) noexcept
{
    if (SDL_Texture *texture = other.get())
    {
        ++texture->refcount;
        texture_ = texture;
        rendererState_ = other.rendererState_;
    }
}

//! @param	other	The Texture to share.
//! @return This Texture.
//! @note   The Texture shares the other Texture's texture.
Texture &Texture::operator=(Texture const &other) noexcept
{
    Texture copy(other);
    swap(copy);
    return *this;
}

//! @param	other	The Texture to move from; it owns nothing afterward.
Texture::Texture(Texture &&other) noexcept : texture_(other.texture_), rendererState_(std::move(other.rendererState_))
{
    other.texture_ = nullptr;
    other.rendererState_.reset();
}

//! @param	other	The Texture to move from; it owns nothing afterward.
//! @return This Texture.
// This doesn't use reset, because reset does nothing when given the texture it already holds. If both Textures share
// the texture, the other Texture's reference must still be released.
Texture &Texture::operator=(Texture &&other) noexcept
{
    if (this != &other)
    {
        Texture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @return The texture, or nullptr if there is none or the renderer is destroyed.
//! @note   The returned pointer is borrowed. Do not call SDL_DestroyTexture on it.
SDL_Texture *Texture::get() const noexcept
{
    return rendererState_ != nullptr && rendererState_->alive() ? texture_ : nullptr;
}

//! @return The texture, or nullptr if there is none.
//! @note   Ownership is transferred. The caller must call SDL_DestroyTexture on the returned pointer.
SDL_Texture *Texture::release() noexcept
{
    SDL_Texture *result = get();
    texture_ = nullptr;
    rendererState_.reset();
    return result;
}

//! @param	texture		The texture to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroyTexture. The texture must be live.
void Texture::reset(SDL_Texture *texture /* = nullptr */) noexcept
{
    if (texture != nullptr && texture == get())
    {
        return;
    }
    Texture adopted(texture);
    swap(adopted);
}

//! @param	other		The Texture to exchange with.
void Texture::swap(Texture &other) noexcept
{
    std::swap(texture_, other.texture_);
    rendererState_.swap(other.rendererState_);
}

//! @details The members are format, w and h (read-only), and refcount.
//! @return The owned texture.
//! @warning    The behavior is undefined if no texture is owned.
SDL_Texture *Texture::operator->() const noexcept
{
    assert(get() != nullptr);
    return get();
}

//! @details Include Renderer.h to call this.
//! @return A borrowed Renderer that never destroys the renderer and reads as empty once the renderer is destroyed;
//!         empty on failure.
//! @see SDL_GetRendererFromTexture
Renderer Texture::getRenderer() const
{
    return Renderer::borrow(SDL_GetRendererFromTexture(get()));
}

Texture::Lock::Lock(Texture const &texture, SDL_Rect const *rect, bool toSurface) noexcept
{
    SDL_Texture *t = texture.get();
    bool locked = false;
    SDL_Surface *lockedSurface = nullptr;
    if (toSurface)
    {
        locked = SDL_LockTextureToSurface(t, rect, &lockedSurface);
    }
    else
    {
        locked = SDL_LockTexture(t, rect, &pixels_, &pitch_);
    }
    if (locked)
    {
        texture_ = texture;
        if (lockedSurface != nullptr)
        {
            surface_ = Surface::borrow(lockedSurface);
            pixels_ = lockedSurface->pixels;
            pitch_ = lockedSurface->pitch;
        }
    }
    else
    {
        pixels_ = nullptr;
        pitch_ = 0;
    }
}

//! @details Unlocking uploads the changes.
Texture::Lock::~Lock()
{
    if (SDL_Texture *t = texture_.get())
    {
        SDL_UnlockTexture(t);
    }
}

//! @return True if the lock succeeded and the renderer is not destroyed.
Texture::Lock::operator bool() const noexcept
{
    return static_cast<bool>(texture_);
}

//! @return The locked pixels, or nullptr if the lock failed.
void *Texture::Lock::pixels() const noexcept
{
    return texture_ ? pixels_ : nullptr;
}

//! @return The distance in bytes between rows of the locked pixels, or 0 if the lock failed.
int Texture::Lock::pitch() const noexcept
{
    return texture_ ? pitch_ : 0;
}

//! @return A borrowed Surface for the locked pixels, which is empty once the lock ends; an empty Surface if the lock
//!         failed or the Lock wasn't made by lockToSurface.
//! @warning    Never share the surface (it belongs to the texture).
Surface Texture::Lock::surface() const noexcept
{
    return surface_;
}

} // namespace Sdlx
