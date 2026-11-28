#include "Surface.h"

#include "Lifetime.h"
#include "Take.h"

#include <cassert>
#include <utility>

namespace Sdlx
{

namespace
{

// SDL checks none of these and its copy loops overrun or never end.
bool validBlock(int width, int height, int srcPitch, int dstPitch) noexcept
{
    if (width < 0)
    {
        return SDL_InvalidParamError("width");
    }
    if (height < 0)
    {
        return SDL_InvalidParamError("height");
    }
    if (srcPitch < 0)
    {
        return SDL_InvalidParamError("src_pitch");
    }
    if (dstPitch < 0)
    {
        return SDL_InvalidParamError("dst_pitch");
    }
    return true;
}

} // anonymous namespace

bool Surface::convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                            SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept
{
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_ConvertPixels(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch);
}

bool Surface::convertPixelsAndColorspace(int width, int height, SDL_PixelFormat srcFormat,
                                         SDL_Colorspace srcColorspace, Properties const &srcProperties,
                                         void const *src, int srcPitch, SDL_PixelFormat dstFormat,
                                         SDL_Colorspace dstColorspace, Properties const &dstProperties, void *dst,
                                         int dstPitch) noexcept
{
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_ConvertPixelsAndColorspace(width, height, srcFormat, srcColorspace, srcProperties.get(), src, srcPitch, dstFormat, dstColorspace, dstProperties.get(), dst, dstPitch);
}

bool Surface::premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                               SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept
{
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_PremultiplyAlpha(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch, linear);
}

Surface::Surface(SDL_Surface *surface) noexcept
{
    if (surface != nullptr)
    {
        std::uint64_t session = detail::currentSession();
        if (session == 0)
        {
            SDL_DestroySurface(surface);
        }
        else
        {
            surface_ = surface;
            session_ = session;
        }
    }
}

Surface::Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept
{
    if (pixels == nullptr)
    {
        SDL_InvalidParamError("pixels");
        return;
    }
    // SDL only reads the pixels here, so the const_cast is safe
    SDL_Surface *view = SDL_CreateSurfaceFrom(width, height, format, const_cast<void *>(pixels), pitch);
    if (view == nullptr)
    {
        return;
    }
    SDL_Surface *copy = SDL_DuplicateSurface(view);
    SDL_DestroySurface(view);
    Surface adopted(copy);
    swap(adopted);
}

Surface::Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept
    : surface_(surface), state_(std::move(state))
{
}

Surface Surface::share(SDL_Surface *surface) noexcept
{
    Surface result;
    if (surface != nullptr)
    {
        std::uint64_t session = detail::currentSession();
        if (session != 0)
        {
            ++surface->refcount;
            result.surface_ = surface;
            result.session_ = session;
        }
    }
    return result;
}

Surface Surface::borrow(SDL_Surface *surface) noexcept
{
    if (surface == nullptr)
    {
        return Surface();
    }
    SDL_PropertiesID props = SDL_GetSurfaceProperties(surface);
    if (props == 0)
    {
        return Surface();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr)
    {
        return Surface();
    }
    return Surface(surface, std::move(state));
}

// An owner frees its reference even after SDL_Quit: SDL_DestroySurface reads no format data, so it is safe then. This
// is the one deliberate use of the stored pointer instead of get().
Surface::~Surface()
{
    if (surface_ != nullptr && state_ == nullptr)
    {
        SDL_DestroySurface(surface_);
    }
}

Surface::Surface(Surface const &other) noexcept
{
    if (other.state_ != nullptr)
    {
        surface_ = other.surface_;
        state_ = other.state_;
    }
    else if (SDL_Surface *source = other.get())
    {
        ++source->refcount;
        surface_ = source;
        session_ = other.session_;
    }
}

Surface &Surface::operator=(Surface const &other) noexcept
{
    Surface copy(other);
    swap(copy);
    return *this;
}

Surface::Surface(Surface &&other) noexcept
    : surface_(other.surface_), session_(other.session_), state_(std::move(other.state_))
{
    other.surface_ = nullptr;
    other.session_ = 0;
    other.state_.reset();
}

Surface &Surface::operator=(Surface &&other) noexcept
{
    if (this != &other)
    {
        Surface moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Surface *Surface::get() const noexcept
{
    if (state_ != nullptr)
    {
        return state_->alive() ? surface_ : nullptr;
    }
    return detail::isCurrentSession(session_) ? surface_ : nullptr;
}

SDL_Surface *Surface::release() noexcept
{
    SDL_Surface *result = get();
    if (result == nullptr && surface_ != nullptr && state_ == nullptr)
    {
        // An owner after SDL_Quit: free its reference (see the destructor).
        SDL_DestroySurface(surface_);
    }
    surface_ = nullptr;
    session_ = 0;
    state_.reset();
    return result;
}

void Surface::reset(SDL_Surface *surface /* = nullptr */) noexcept
{
    if (owns() && surface == surface_)
    {
        return;
    }
    Surface adopted(surface);
    swap(adopted);
}

void Surface::swap(Surface &other) noexcept
{
    std::swap(surface_, other.surface_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
}

SDL_Surface *Surface::operator->() const noexcept
{
    assert(get() != nullptr);
    return get();
}

std::vector<Surface> Surface::getImages() const noexcept
{
    int count = 0;
    SDL_Surface *self = get();
    auto convert = [this, self](SDL_Surface *image) { return image == self ? Surface(*this) : Surface::share(image); };
    return detail::takeArray(SDL_GetSurfaceImages(self, &count), count, convert);
}

// The decision to unlock is made here and kept in locked_. The destructor can't use SDL_MUSTLOCK, because SDL sets
// SDL_SURFACE_LOCK_NEEDED while a surface is locked, so it is always true then.
Surface::Lock::Lock(Surface &surface) noexcept : surface_(surface)
{
    if (surface_.get() != nullptr && SDL_MUSTLOCK(surface_.get()))
    {
        locked_ = SDL_LockSurface(surface_.get());
        if (!locked_)
        {
            surface_.reset();
        }
    }
}

Surface::Lock::~Lock()
{
    if (locked_ && surface_.get() != nullptr)
    {
        SDL_UnlockSurface(surface_.get());
    }
}

Surface Surface::load(IOStream &&src)
{
    IOStream stream(std::move(src));
    Surface result = load(stream);
    stream.close();
    return result;
}

Surface Surface::loadBMP(IOStream &&src)
{
    IOStream stream(std::move(src));
    Surface result = loadBMP(stream);
    stream.close();
    return result;
}

Surface Surface::loadPNG(IOStream &&src)
{
    IOStream stream(std::move(src));
    Surface result = loadPNG(stream);
    stream.close();
    return result;
}

bool Surface::saveBMP(IOStream &&dst) const
{
    IOStream stream(std::move(dst));
    bool const saved = saveBMP(stream);
    bool const closed = stream.close();
    return saved && closed;
}

bool Surface::savePNG(IOStream &&dst) const
{
    IOStream stream(std::move(dst));
    bool const saved = savePNG(stream);
    bool const closed = stream.close();
    return saved && closed;
}

} // namespace Sdlx
