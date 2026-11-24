#include "Texture.h"

#include <cassert>
#include <utility>

namespace Sdlx
{

// If both Textures already share the SDL_Texture, each already holds a reference, so nothing changes.
Texture &Texture::operator=(Texture const &other) noexcept
{
    if (other.texture_ != texture_)
    {
        if (other.texture_ != nullptr)
        {
            ++other.texture_->refcount;
        }
        SDL_Texture *old = texture_;
        texture_ = other.texture_;
        destroy(old);
    }
    return *this;
}

// This doesn't use reset, because reset does nothing when given the texture it already holds. If both Textures
// share the SDL_Texture, the other Texture's reference must still be released.
Texture &Texture::operator=(Texture &&other) noexcept
{
    if (this != &other)
    {
        SDL_Texture *old = texture_;
        texture_ = other.release();
        destroy(old);
    }
    return *this;
}

SDL_Texture *Texture::release() noexcept
{
    SDL_Texture *texture = texture_;
    texture_ = nullptr;
    return texture;
}

void Texture::reset(SDL_Texture *texture /* = nullptr */) noexcept
{
    if (texture != texture_)
    {
        SDL_Texture *old = texture_;
        texture_ = texture;
        destroy(old);
    }
}

void Texture::swap(Texture &other) noexcept
{
    std::swap(texture_, other.texture_);
}

SDL_Texture *Texture::operator->() const noexcept
{
    assert(texture_ != nullptr);
    return texture_;
}

void Texture::destroy(SDL_Texture *texture) noexcept
{
    if (texture != nullptr)
    {
        SDL_DestroyTexture(texture);
    }
}

Texture::Lock::Lock(SDL_Texture *texture, SDL_Rect const *rect, bool toSurface)
{
    bool locked = toSurface ? SDL_LockTextureToSurface(texture, rect, &surface_)
                            : SDL_LockTexture(texture, rect, &pixels_, &pitch_);
    if (locked)
    {
        texture_ = texture;
        if (surface_ != nullptr)
        {
            pixels_ = surface_->pixels;
            pitch_ = surface_->pitch;
        }
    }
    else
    {
        pixels_ = nullptr;
        pitch_ = 0;
        surface_ = nullptr;
    }
}

Texture::Lock::~Lock()
{
    if (texture_ != nullptr)
    {
        SDL_UnlockTexture(texture_);
    }
}

} // namespace Sdlx
