#include "Surface.h"

#include "ErrorSaver.h"
#include "Lifetime.h"
#include "StdStreamIO.h"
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

//! @details A negative width, height or pitch is refused with "Parameter 'width' is invalid" (or height, src_pitch,
//! dst_pitch). A null buffer or zero pitch is also refused.
//! @param	width,height	The size of the block in pixels.
//! @param	srcFormat		The format of the source pixels.
//! @param	src				The source pixels.
//! @param	srcPitch		The bytes per row of the source.
//! @param	dstFormat		The format of the destination pixels.
//! @param	dst				The destination pixels.
//! @param	dstPitch		The bytes per row of the destination.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
//! @see SDL_ConvertPixels
bool Surface::convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                            SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept
{
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_ConvertPixels(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch);
}

//! @details A negative width, height or pitch is refused with "Parameter 'width' is invalid" (or height, src_pitch,
//! dst_pitch). A null buffer or zero pitch is also refused.
//! @param	width,height	The size of the block in pixels.
//! @param	srcFormat		The format of the source pixels.
//! @param	srcColorspace	The colorspace of the source, or SDL_COLORSPACE_UNKNOWN for the format's default.
//! @param	srcProperties	Extra properties for the source, or an empty Properties.
//! @param	src				The source pixels.
//! @param	srcPitch		The bytes per row of the source.
//! @param	dstFormat		The format of the destination pixels.
//! @param	dstColorspace	The colorspace of the destination, or SDL_COLORSPACE_UNKNOWN for the format's default.
//! @param	dstProperties	Extra properties for the destination, or an empty Properties.
//! @param	dst				The destination pixels.
//! @param	dstPitch		The bytes per row of the destination.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
//! @see SDL_ConvertPixelsAndColorspace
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

//! @details src and dst may be the same buffer. A negative width, height or pitch is refused with "Parameter 'width' is
//! invalid" (or height, src_pitch, dst_pitch). A null buffer or zero pitch is also refused.
//! @param	width,height	The size of the block in pixels.
//! @param	srcFormat		The format of the source pixels.
//! @param	src				The source pixels.
//! @param	srcPitch		The bytes per row of the source.
//! @param	dstFormat		The format of the destination pixels.
//! @param	dst				The destination pixels.
//! @param	dstPitch		The bytes per row of the destination.
//! @param	linear			True to premultiply in linear space.
//! @return True on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
//! @see SDL_PremultiplyAlpha
bool Surface::premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                               SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept
{
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_PremultiplyAlpha(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch, linear);
}

//! @details If surface is nullptr, the Surface is empty and no SDL function is called. If there is no current session
//! (see SDL_GetError), the surface is destroyed and the Surface is empty.
//! @param	surface		The surface to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroySurface.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface): a reference added to it is never dropped, so it
//!            leaks and its pixels dangle. Use borrow.
//! @warning   The surface must not have been created before an SDL_Quit.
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

//! @details This is the owning alternative to Surface(width, height, format, pixels, pitch). Usage: `Surface
//! s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);`. The pixels are not referenced after the constructor returns.
//! On failure, the Surface is empty; call SDL_GetError for the reason.
//! @param	width,height	The size of the surface.
//! @param	format			The pixel format of the data.
//! @param	pixels			The pixel data to copy.
//! @param	pitch			The caller's distance in bytes between rows, at least the size of a row.
//! @see SDL_CreateSurfaceFrom, SDL_DuplicateSurface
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

//! @details The result is empty if surface is nullptr or there is no current session.
//! @param	surface		The surface to share. It may be nullptr.
//! @return An owner of the added reference.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface): a reference added to it is never dropped, so it
//!            leaks and its pixels dangle. Use borrow.
//! @warning   The surface must not have been created before an SDL_Quit.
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

//! @details The handle never touches the reference count, and reads as empty once the surface is freed. The result is
//! empty if surface is nullptr or on failure.
//! @param	surface		The surface to observe. It may be nullptr.
//! @return The borrowed handle.
//! @warning   The surface must not have been created before an SDL_Quit.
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

//! @details An owner releases its reference, even after SDL_Quit.
// An owner frees its reference even after SDL_Quit: SDL_DestroySurface reads no format data, so it is safe then. This
// is the one deliberate use of the stored pointer instead of get().
Surface::~Surface()
{
    if (surface_ != nullptr && state_ == nullptr)
    {
        SDL_DestroySurface(surface_);
    }
}

//! @details A copy of an owner adds a reference; a copy of a borrowed handle is borrowed. The copy is empty if other
//! is empty or an owner after SDL_Quit.
//! @param	other	The Surface to copy.
//! @note   The copy shares the other Surface's surface.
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

//! @param	other	The Surface to copy.
//! @return This Surface.
//! @note   The Surface shares the other Surface's surface.
Surface &Surface::operator=(Surface const &other) noexcept
{
    Surface copy(other);
    swap(copy);
    return *this;
}

//! @param	other	The Surface to move from.
Surface::Surface(Surface &&other) noexcept
    : surface_(other.surface_), session_(other.session_), state_(std::move(other.state_))
{
    other.surface_ = nullptr;
    other.session_ = 0;
    other.state_.reset();
}

//! @param	other	The Surface to move from.
//! @return This Surface.
Surface &Surface::operator=(Surface &&other) noexcept
{
    if (this != &other)
    {
        Surface moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @return The surface, or nullptr if there is none. It is nullptr after SDL_Quit (owner) or once a borrowed surface
//!         has been freed.
//! @note   The returned pointer is borrowed. Do not call SDL_DestroySurface on it.
SDL_Surface *Surface::get() const noexcept
{
    if (state_ != nullptr)
    {
        return state_->alive() ? surface_ : nullptr;
    }
    return detail::isCurrentSession(session_) ? surface_ : nullptr;
}

//! @details Afterwards the Surface is empty.
//! @return The surface, or nullptr if there is none.
//! @note   For an owner, ownership is transferred: the caller must call SDL_DestroySurface on the returned pointer.
//!         For a borrowed handle, the returned pointer carries no reference. After SDL_Quit, an owner frees its
//!         reference and returns nullptr.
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

//! @details The old reference is released, if this Surface is an owner. Does nothing if this is an owner of the surface
//! already.
//! @param	surface		The surface to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroySurface.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface); use borrow.
//! @warning   The surface must not have been created before an SDL_Quit.
//! @see SDL_DestroySurface
void Surface::reset(SDL_Surface *surface /* = nullptr */) noexcept
{
    if (owns() && surface == surface_)
    {
        return;
    }
    Surface adopted(surface);
    swap(adopted);
}

//! @param	other		The Surface to exchange with.
void Surface::swap(Surface &other) noexcept
{
    std::swap(surface_, other.surface_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
}

//! @return The surface.
//! @warning    The behavior is undefined if get is nullptr.
SDL_Surface *Surface::operator->() const noexcept
{
    assert(get() != nullptr);
    return get();
}

//! @details Element 0 is this surface, then its alternate images. Each element shares its surface (element 0 is a
//! borrowed handle if this Surface is one).
//! @return The images; empty on failure.
//! @see SDL_GetSurfaceImages
std::vector<Surface> Surface::getImages() const noexcept
{
    int count = 0;
    SDL_Surface *self = get();
    auto convert = [this, self](SDL_Surface *image) { return image == self ? Surface(*this) : Surface::share(image); };
    return detail::takeArray(SDL_GetSurfaceImages(self, &count), count, convert);
}

//! @details The surface is locked only if SDL_MUSTLOCK says it must be, and locks nest.
//! @param	surface		The Surface to lock. It may own nothing, in which case the Lock is not valid.
//! @see SDL_LockSurface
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

//! @see SDL_UnlockSurface
Surface::Lock::~Lock()
{
    if (locked_ && surface_.get() != nullptr)
    {
        SDL_UnlockSurface(surface_.get());
    }
}

Surface::ClipGuard::ClipGuard() noexcept = default;

//! @details The guard keeps a copy of the Surface (a share for an owner). It stays active when the rect misses the
//! surface, because the clip rect is still changed, to an empty rect.
//! @param	surface		The Surface to clip. It may own nothing, in which case the guard is empty and SDL_GetError()
//!                     says "Parameter 'surface' is invalid".
//! @param	rect		The new clip rect; nullptr means the whole surface.
Surface::ClipGuard::ClipGuard(Surface &surface, SDL_Rect const *rect) noexcept
{
    SDL_Surface *raw = surface.get();
    if (raw == nullptr)
    {
        SDL_InvalidParamError("surface");
        return;
    }
    if (!SDL_GetSurfaceClipRect(raw, &saved_))
    {
        return;
    }
    surface_ = surface;
    // SDL returns false without an error when the rect misses the surface, but the clip rect has still changed.
    SDL_SetSurfaceClipRect(raw, rect);
    active_ = true;
}

void Surface::ClipGuard::restore() noexcept
{
    if (active_ && surface_.get() != nullptr)
    {
        ErrorSaver saver;
        SDL_SetSurfaceClipRect(surface_.get(), &saved_);
    }
    active_ = false;
}

//! @details Nothing is restored once the surface is gone (after SDL_Quit, or once a borrowed subject's surface is
//! freed). SDL_GetError() is kept.
Surface::ClipGuard::~ClipGuard() { restore(); }

//! @param	other	The guard to take over; it becomes empty and restores nothing.
Surface::ClipGuard::ClipGuard(ClipGuard &&other) noexcept
    : surface_(std::move(other.surface_)), saved_(other.saved_), active_(other.active_)
{
    other.surface_.reset();
    other.active_ = false;
}

//! @details SDL_GetError() is kept.
//! @param	other	The guard to take over; it becomes empty and restores nothing.
//! @return This guard.
Surface::ClipGuard &Surface::ClipGuard::operator=(ClipGuard &&other) noexcept
{
    if (this != &other)
    {
        restore();
        surface_ = std::move(other.surface_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.surface_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @return True if the guard is active and its surface still exists; false after SDL_Quit, once a borrowed subject's
//!         surface is freed, and for an empty guard.
Surface::ClipGuard::operator bool() const noexcept { return active_ && surface_.get() != nullptr; }

//! @details Nothing is restored once the surface is gone. SDL_GetError() is kept.
void Surface::ClipGuard::reset() noexcept
{
    restore();
    surface_.reset();
}

//! @details The stream is left open, at the position after what was read.
//! @param	src	The stream to read from, which must be seekable.
//! @return The loaded Surface, empty on failure; call SDL_GetError for the reason.
//! @see SDL_LoadSurface_IO
Surface Surface::load(std::istream &src)
{
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadSurface_IO(io.get(), false)) : Surface();
}

//! @details The stream is left open, at the position after what was read.
//! @param	src	The stream to read from, which must be seekable.
//! @return The loaded Surface, empty on failure; call SDL_GetError for the reason.
//! @see SDL_LoadBMP_IO
Surface Surface::loadBMP(std::istream &src)
{
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadBMP_IO(io.get(), false)) : Surface();
}

//! @details The stream is left open, at the position after what was read.
//! @param	src	The stream to read from, which must be seekable.
//! @return The loaded Surface, empty on failure; call SDL_GetError for the reason.
//! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
//! @see SDL_LoadPNG_IO
Surface Surface::loadPNG(std::istream &src)
{
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadPNG_IO(io.get(), false)) : Surface();
}

//! @details The image is saved in memory first, so nothing is written to the stream if saving fails.
//! @param	dst	The stream to write to; it is left at the position after what was written.
//! @return True if the surface was saved and written; false on failure, and call SDL_GetError for the reason.
//! @see SDL_SaveBMP_IO
bool Surface::saveBMP(std::ostream &dst) const
{
    detail::IOHandle io = detail::openCollector();
    return io && SDL_SaveBMP_IO(get(), io.get(), false) && detail::drainCollector(io.get(), dst);
}

//! @details The image is saved in memory first, so nothing is written to the stream if saving fails.
//! @param	dst	The stream to write to; it is left at the position after what was written.
//! @return True if the surface was saved and written; false on failure, and call SDL_GetError for the reason.
//! @see SDL_SavePNG_IO
bool Surface::savePNG(std::ostream &dst) const
{
    detail::IOHandle io = detail::openCollector();
    return io && SDL_SavePNG_IO(get(), io.get(), false) && detail::drainCollector(io.get(), dst);
}

} // namespace Sdlx
