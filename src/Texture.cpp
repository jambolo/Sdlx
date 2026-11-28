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

Texture::Texture(Renderer const &renderer, SDL_PixelFormat format, SDL_TextureAccess access, int width, int height)
    : Texture(SDL_CreateTexture(renderer.get(), format, access, width, height))
{
}

Texture::Texture(Renderer const &renderer, Surface const &surface)
    : Texture(SDL_CreateTextureFromSurface(renderer.get(), surface.get()))
{
}

Texture::Texture(Renderer const &renderer, Properties const &props)
    : Texture(SDL_CreateTextureWithProperties(renderer.get(), props.get()))
{
}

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

Texture::~Texture()
{
    if (SDL_Texture *texture = get())
    {
        SDL_DestroyTexture(texture);
    }
}

Texture::Texture(Texture const &other) noexcept
{
    if (SDL_Texture *texture = other.get())
    {
        ++texture->refcount;
        texture_ = texture;
        rendererState_ = other.rendererState_;
    }
}

Texture &Texture::operator=(Texture const &other) noexcept
{
    Texture copy(other);
    swap(copy);
    return *this;
}

Texture::Texture(Texture &&other) noexcept : texture_(other.texture_), rendererState_(std::move(other.rendererState_))
{
    other.texture_ = nullptr;
    other.rendererState_.reset();
}

// This doesn't use reset, because reset does nothing when given the texture it already holds. If both Textures
// share the SDL_Texture, the other Texture's reference must still be released.
Texture &Texture::operator=(Texture &&other) noexcept
{
    if (this != &other)
    {
        Texture moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Texture *Texture::get() const noexcept
{
    return rendererState_ != nullptr && rendererState_->alive() ? texture_ : nullptr;
}

SDL_Texture *Texture::release() noexcept
{
    SDL_Texture *result = get();
    texture_ = nullptr;
    rendererState_.reset();
    return result;
}

void Texture::reset(SDL_Texture *texture /* = nullptr */) noexcept
{
    if (texture != nullptr && texture == get())
    {
        return;
    }
    Texture adopted(texture);
    swap(adopted);
}

void Texture::swap(Texture &other) noexcept
{
    std::swap(texture_, other.texture_);
    rendererState_.swap(other.rendererState_);
}

SDL_Texture *Texture::operator->() const noexcept
{
    assert(get() != nullptr);
    return get();
}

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

Texture::Lock::~Lock()
{
    if (SDL_Texture *t = texture_.get())
    {
        SDL_UnlockTexture(t);
    }
}

Texture::Lock::operator bool() const noexcept
{
    return static_cast<bool>(texture_);
}

void *Texture::Lock::pixels() const noexcept
{
    return texture_ ? pixels_ : nullptr;
}

int Texture::Lock::pitch() const noexcept
{
    return texture_ ? pitch_ : 0;
}

Surface Texture::Lock::surface() const noexcept
{
    return surface_;
}

} // namespace Sdlx
