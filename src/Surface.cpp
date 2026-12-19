#include "Surface.h"

#include "ErrorSaver.h"
#include "Lifetime.h"
#include "StdStreamIO.h"
#include "Take.h"

#include <cassert>
#include <utility>

namespace Sdlx {

namespace {

// SDL checks none of these and its copy loops overrun or never end.
bool validBlock(int width, int height, int srcPitch, int dstPitch) noexcept {
    if (width < 0) {
        return SDL_InvalidParamError("width");
    }
    if (height < 0) {
        return SDL_InvalidParamError("height");
    }
    if (srcPitch < 0) {
        return SDL_InvalidParamError("src_pitch");
    }
    if (dstPitch < 0) {
        return SDL_InvalidParamError("dst_pitch");
    }
    return true;
}

} // anonymous namespace

//! @details It fails without changing anything if src or dst is nullptr, if width or height is negative, or if a pitch
//! is negative or 0.
//!
//! @param width,height The size of the block, in pixels
//! @param srcFormat The format of the source pixels
//! @param src The source pixels
//! @param srcPitch The distance in bytes between rows of the source
//! @param dstFormat The format of the destination pixels
//! @param dst The destination pixels
//! @param dstPitch The distance in bytes between rows of the destination
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
bool Surface::convertPixels(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                            SDL_PixelFormat dstFormat, void *dst, int dstPitch) noexcept {
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_ConvertPixels(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch);
}

//! @details It fails without changing anything if src or dst is nullptr, if width or height is negative, or if a pitch
//! is negative or 0.
//!
//! @param width,height The size of the block, in pixels
//! @param srcFormat The format of the source pixels
//! @param srcColorspace The colorspace of the source, or Surface::Colorspace::UNKNOWN for the format's default
//! @param srcProperties Extra properties for the source, or an empty Properties
//! @param src The source pixels
//! @param srcPitch The distance in bytes between rows of the source
//! @param dstFormat The format of the destination pixels
//! @param dstColorspace The colorspace of the destination, or Surface::Colorspace::UNKNOWN for the format's default
//! @param dstProperties Extra properties for the destination, or an empty Properties
//! @param dst The destination pixels
//! @param dstPitch The distance in bytes between rows of the destination
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
bool Surface::convertPixelsAndColorspace(int width, int height, SDL_PixelFormat srcFormat,
                                         Surface::Colorspace srcColorspace, Properties const &srcProperties,
                                         void const *src, int srcPitch, SDL_PixelFormat dstFormat,
                                         Surface::Colorspace dstColorspace, Properties const &dstProperties, void *dst,
                                         int dstPitch) noexcept {
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_ConvertPixelsAndColorspace(
        width, height, srcFormat, static_cast<SDL_Colorspace>(srcColorspace), srcProperties.get(), src, srcPitch,
        dstFormat, static_cast<SDL_Colorspace>(dstColorspace), dstProperties.get(), dst, dstPitch);
}

//! @details src and dst may be the same buffer. It fails without changing anything if src or dst is nullptr, if width
//! or height is negative, or if a pitch is negative or 0.
//!
//! @param width,height The size of the block, in pixels
//! @param srcFormat The format of the source pixels
//! @param src The source pixels
//! @param srcPitch The distance in bytes between rows of the source
//! @param dstFormat The format of the destination pixels
//! @param dst The destination pixels
//! @param dstPitch The distance in bytes between rows of the destination
//! @param linear true to premultiply in linear space
//! @return true on success, false on failure; call SDL_GetError for the reason.
//! @warning src and dst must hold height rows of their pitch; buffer sizes can't be checked.
bool Surface::premultiplyAlpha(int width, int height, SDL_PixelFormat srcFormat, void const *src, int srcPitch,
                               SDL_PixelFormat dstFormat, void *dst, int dstPitch, bool linear) noexcept {
    if (!validBlock(width, height, srcPitch, dstPitch))
        return false;
    return SDL_PremultiplyAlpha(width, height, srcFormat, src, srcPitch, dstFormat, dst, dstPitch, linear);
}

//! @details The surface is destroyed when the Surface and every copy of it have been destroyed. With nullptr, which is
//! the default, the Surface is empty. For a surface that something else owns, use share, or borrow for a window's
//! surface.
//!
//! On failure, the surface is destroyed and the Surface is empty; call SDL_GetError for the reason.
//!
//! @param surface The surface to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroySurface on the surface afterward.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface); use borrow. The window destroys its surface
//!            itself, which would leave the Surface with an invalid pointer.
//! @warning   The surface must not have been created before an SDL_Quit.
Surface::Surface(SDL_Surface *surface) noexcept {
    if (surface != nullptr) {
        std::uint64_t session = detail::currentSession();
        if (session == 0) {
            SDL_DestroySurface(surface);
        } else {
            surface_ = surface;
            session_ = session;
        }
    }
}

//! @details Select it with COPY_PIXELS: `Surface s(Surface::COPY_PIXELS, w, h, format, pixels, pitch);`. The pixels
//! are copied, so the data can be reused or freed once the constructor returns.
//!
//! On failure, for example when pixels is nullptr, the Surface is empty; call SDL_GetError for the reason.
//!
//! @param width,height The size of the surface
//! @param format The pixel format of the data
//! @param pixels The pixel data to copy
//! @param pitch The distance in bytes between rows of the data, at least the size of a row
Surface::Surface(CopyPixels, int width, int height, SDL_PixelFormat format, void const *pixels, int pitch) noexcept {
    if (pixels == nullptr) {
        SDL_InvalidParamError("pixels");
        return;
    }
    // SDL only reads the pixels here, so the const_cast is safe
    SDL_Surface *view = SDL_CreateSurfaceFrom(width, height, format, const_cast<void *>(pixels), pitch);
    if (view == nullptr) {
        return;
    }
    SDL_Surface *copy = SDL_DuplicateSurface(view);
    SDL_DestroySurface(view);
    Surface adopted(copy);
    swap(adopted);
}

Surface::Surface(SDL_Surface *surface, std::shared_ptr<detail::ObjectState> state) noexcept
    : surface_(surface), state_(std::move(state)) {}

//! @details Use it for a surface that something else owns, such as one that an SDL function returns without giving up
//! ownership. The surface is not destroyed while the Surface or a copy of it exists.
//!
//! @param surface The surface to share. It may be nullptr, which gives an empty Surface.
//! @return A Surface that shares the surface, or an empty Surface on failure.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface); use borrow. The surface would never be freed, and
//!            its pixels would become invalid.
//! @warning   The surface must not have been created before an SDL_Quit.
Surface Surface::share(SDL_Surface *surface) noexcept {
    Surface result;
    if (surface != nullptr) {
        std::uint64_t session = detail::currentSession();
        if (session != 0) {
            ++surface->refcount;
            result.surface_ = surface;
            result.session_ = session;
        }
    }
    return result;
}

//! @details Use it for a surface that something else owns and will destroy, such as a window's surface. The result
//! never destroys the surface and doesn't keep it alive: it becomes empty when the surface is destroyed, and after
//! SDL_Quit.
//!
//! @param surface The surface to use. It may be nullptr, which gives an empty Surface.
//! @return The borrowed Surface, or an empty Surface on failure.
//! @warning   The surface must not have been created before an SDL_Quit.
Surface Surface::borrow(SDL_Surface *surface) noexcept {
    if (surface == nullptr) {
        return Surface();
    }
    SDL_PropertiesID props = SDL_GetSurfaceProperties(surface);
    if (props == 0) {
        return Surface();
    }
    std::shared_ptr<detail::ObjectState> state = detail::getObjectState(props);
    if (state == nullptr) {
        return Surface();
    }
    return Surface(surface, std::move(state));
}

//! @details A Surface that owns its surface destroys it only if no other Surface shares it, also after SDL_Quit. A
//! borrowed Surface destroys nothing.
// An owner frees its reference even after SDL_Quit: SDL_DestroySurface reads no format data, so it is safe then. This
// is the one deliberate use of the stored pointer instead of get().
Surface::~Surface() {
    if (surface_ != nullptr && state_ == nullptr) {
        SDL_DestroySurface(surface_);
    }
}

//! @details A copy of a Surface that owns its surface shares it: a change made through one is seen through the other.
//! A copy of a borrowed Surface is borrowed too. A copy of an empty Surface is empty.
//!
//! @param other The Surface to copy
Surface::Surface(Surface const &other) noexcept {
    if (other.state_ != nullptr) {
        surface_ = other.surface_;
        state_ = other.state_;
    } else if (SDL_Surface *source = other.get()) {
        ++source->refcount;
        surface_ = source;
        session_ = other.session_;
    }
}

//! @details Afterward this Surface shares the surface of other, or borrows it if other is borrowed. The surface it had
//! before is destroyed if this Surface owned it and no other Surface shares it.
//!
//! @param other The Surface to copy
//! @return This Surface.
Surface &Surface::operator=(Surface const &other) noexcept {
    Surface copy(other);
    swap(copy);
    return *this;
}

//! @details The new Surface takes over the surface of other, and other is left empty.
//!
//! @param other The Surface to move from
Surface::Surface(Surface &&other) noexcept
    : surface_(other.surface_), session_(other.session_), state_(std::move(other.state_)) {
    other.surface_ = nullptr;
    other.session_ = 0;
    other.state_.reset();
}

//! @details This Surface takes over the surface of other, and other is left empty. The surface it had before is
//! destroyed if this Surface owned it and no other Surface shares it.
//!
//! @param other The Surface to move from
//! @return This Surface.
Surface &Surface::operator=(Surface &&other) noexcept {
    if (this != &other) {
        Surface moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The pointer is for SDL functions that Surface doesn't provide. The Surface keeps ownership of the surface.
//!
//! @return The surface, or nullptr if the Surface is empty, which it is after SDL_Quit and, for a borrowed Surface,
//!         once the surface is destroyed.
//! @note   Do not call SDL_DestroySurface on the returned pointer.
SDL_Surface *Surface::get() const noexcept {
    if (state_ != nullptr) {
        return state_->alive() ? surface_ : nullptr;
    }
    return detail::isCurrentSession(session_) ? surface_ : nullptr;
}

//! @details Afterward the Surface is empty. Other Surfaces that share the surface are unaffected.
//!
//! @return The surface, or nullptr if the Surface is empty.
//! @note   For a Surface that owns its surface, the caller becomes responsible for it and must call SDL_DestroySurface
//!         on the returned pointer. For a borrowed Surface, the caller gets the pointer without ownership. After
//!         SDL_Quit, a Surface that owns its surface gives it up as its destructor would, and returns nullptr.
SDL_Surface *Surface::release() noexcept {
    SDL_Surface *result = get();
    if (result == nullptr && surface_ != nullptr && state_ == nullptr) {
        // An owner after SDL_Quit: free its reference (see the destructor).
        SDL_DestroySurface(surface_);
    }
    surface_ = nullptr;
    session_ = 0;
    state_.reset();
    return result;
}

//! @details The Surface gives up its surface, which is destroyed if the Surface owned it and no other Surface shares
//! it, and takes ownership of the new one, as the constructor that takes an SDL_Surface does. Nothing changes if the
//! Surface already owns the new surface. With nullptr, which is the default, the Surface becomes empty.
//!
//! @param surface The surface to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_DestroySurface on the surface afterward.
//! @warning   Never pass a window's surface (SDL_GetWindowSurface); use borrow.
//! @warning   The surface must not have been created before an SDL_Quit.
void Surface::reset(SDL_Surface *surface /* = nullptr */) noexcept {
    if (owns() && surface == surface_) {
        return;
    }
    Surface adopted(surface);
    swap(adopted);
}

//! @details No surface is destroyed.
//!
//! @param other The Surface to exchange with
void Surface::swap(Surface &other) noexcept {
    std::swap(surface_, other.surface_);
    std::swap(session_, other.session_);
    state_.swap(other.state_);
}

//! @details The members include format, w, h, pitch and pixels. Make a Lock before using pixels.
//!
//! @return The surface.
//! @warning    The behavior is undefined if the Surface is empty.
SDL_Surface *Surface::operator->() const noexcept {
    assert(get() != nullptr);
    return get();
}

//! @details The first element is this surface, followed by its alternate images. Each element shares its surface;
//! the first is borrowed if this Surface is borrowed.
//!
//! @return The images; empty on failure.
std::vector<Surface> Surface::getImages() const noexcept {
    int count = 0;
    SDL_Surface *self = get();
    auto convert = [this, self](SDL_Surface *image) { return image == self ? Surface(*this) : Surface::share(image); };
    return detail::takeArray(SDL_GetSurfaceImages(self, &count), count, convert);
}

//! @details The surface is locked only if SDL_MUSTLOCK says it must be. Locks nest.
//!
//! @param surface The Surface to lock. If it is empty, the Lock tests false.
// The decision to unlock is made here and kept in locked_. The destructor can't use SDL_MUSTLOCK, because SDL sets
// SDL_SURFACE_LOCK_NEEDED while a surface is locked, so it is always true then.
Surface::Lock::Lock(Surface &surface) noexcept : surface_(surface) {
    if (surface_.get() != nullptr && SDL_MUSTLOCK(surface_.get())) {
        locked_ = SDL_LockSurface(surface_.get());
        if (!locked_) {
            surface_.reset();
        }
    }
}

//! @details Nothing happens if the surface didn't need locking, or if it is gone: after SDL_Quit, or once a borrowed
//! Surface's surface is destroyed.
Surface::Lock::~Lock() {
    if (locked_ && surface_.get() != nullptr) {
        SDL_UnlockSurface(surface_.get());
    }
}

Surface::ClipGuard::ClipGuard() noexcept = default;

//! @details The guard stays active when the rectangle misses the surface, because the clip rectangle is still changed,
//! to an empty one.
//!
//! If the Surface is empty or its clip rectangle can't be read, the guard is empty; call SDL_GetError for the reason.
//!
//! @param surface The Surface to clip
//! @param rect The new clip rectangle, or nullptr for the whole surface
Surface::ClipGuard::ClipGuard(Surface &surface, SDL_Rect const *rect) noexcept {
    SDL_Surface *raw = surface.get();
    if (raw == nullptr) {
        SDL_InvalidParamError("surface");
        return;
    }
    if (!SDL_GetSurfaceClipRect(raw, &saved_)) {
        return;
    }
    surface_ = surface;
    // SDL returns false without an error when the rect misses the surface, but the clip rect has still changed.
    SDL_SetSurfaceClipRect(raw, rect);
    active_ = true;
}

void Surface::ClipGuard::restore() noexcept {
    if (active_ && surface_.get() != nullptr) {
        ErrorSaver saver;
        SDL_SetSurfaceClipRect(surface_.get(), &saved_);
    }
    active_ = false;
}

//! @details Nothing is restored if the guard is empty, which it is after SDL_Quit and, for a borrowed Surface, once the
//! surface is destroyed. SDL_GetError is unchanged.
Surface::ClipGuard::~ClipGuard() { restore(); }

//! @details The new guard takes over the saved clip rectangle of other, which becomes empty and restores nothing.
//!
//! @param other The guard to move from
Surface::ClipGuard::ClipGuard(ClipGuard &&other) noexcept
    : surface_(std::move(other.surface_)), saved_(other.saved_), active_(other.active_) {
    other.surface_.reset();
    other.active_ = false;
}

//! @details This guard first restores its own saved clip rectangle, if it is active, then takes over the saved clip
//! rectangle of other, which becomes empty and restores nothing. SDL_GetError is unchanged.
//!
//! @param other The guard to move from
//! @return This guard.
Surface::ClipGuard &Surface::ClipGuard::operator=(ClipGuard &&other) noexcept {
    if (this != &other) {
        restore();
        surface_ = std::move(other.surface_);
        saved_ = other.saved_;
        active_ = other.active_;
        other.surface_.reset();
        other.active_ = false;
    }
    return *this;
}

//! @details A guard is empty if it was default-constructed, moved from or reset, or if its constructor failed. It also
//! becomes empty after SDL_Quit and, for a borrowed Surface, once the surface is destroyed.
//!
//! @return true if the guard is active and its surface still exists.
Surface::ClipGuard::operator bool() const noexcept { return active_ && surface_.get() != nullptr; }

//! @details The guard restores the saved clip rectangle, if it is active, and becomes empty. Nothing is restored once
//! the surface is gone. SDL_GetError is unchanged.
void Surface::ClipGuard::reset() noexcept {
    restore();
    surface_.reset();
}

//! @details The format is found from the stream's contents. The stream is left open, at the position after what was
//! read.
//!
//! @param src The stream to read from, which must be seekable
//! @return The loaded Surface, or an empty Surface on failure; call SDL_GetError for the reason.
Surface Surface::load(std::istream &src) {
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadSurface_IO(io.get(), false)) : Surface();
}

//! @details The stream is left open, at the position after what was read.
//!
//! @param src The stream to read from, which must be seekable
//! @return The loaded Surface, or an empty Surface on failure; call SDL_GetError for the reason.
Surface Surface::loadBMP(std::istream &src) {
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadBMP_IO(io.get(), false)) : Surface();
}

//! @details The stream is left open, at the position after what was read.
//!
//! @param src The stream to read from, which must be seekable
//! @return The loaded Surface, or an empty Surface on failure; call SDL_GetError for the reason.
//! @warning    Load PNG files only from trusted sources. SDL's PNG loader isn't hardened against malicious files.
Surface Surface::loadPNG(std::istream &src) {
    detail::IOHandle io = detail::openInput(src);
    return io ? Surface(SDL_LoadPNG_IO(io.get(), false)) : Surface();
}

//! @details The image is saved in memory first, so nothing is written to the stream if saving fails. The stream is
//! left open, at the position after what was written.
//!
//! @param dst The stream to write to
//! @return true if the surface was saved and written, false on failure; call SDL_GetError for the reason.
bool Surface::saveBMP(std::ostream &dst) const {
    detail::IOHandle io = detail::openCollector();
    return io && SDL_SaveBMP_IO(get(), io.get(), false) && detail::drainCollector(io.get(), dst);
}

//! @details The image is saved in memory first, so nothing is written to the stream if saving fails. The stream is
//! left open, at the position after what was written.
//!
//! @param dst The stream to write to
//! @return true if the surface was saved and written, false on failure; call SDL_GetError for the reason.
bool Surface::savePNG(std::ostream &dst) const {
    detail::IOHandle io = detail::openCollector();
    return io && SDL_SavePNG_IO(get(), io.get(), false) && detail::drainCollector(io.get(), dst);
}

} // namespace Sdlx
