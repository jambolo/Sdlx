#include "Cursor.h"

#include "Lifetime.h"

#include <utility>

namespace Sdlx
{

namespace
{

// Fails the creation: keeps SDL's message while the hold is released, since releasing it may quit video and clear the
// error.
void releaseKeepingError(detail::SubsystemHold &hold)
{
    char buffer[512];
    SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
    hold.reset();
    SDL_SetError("%s", buffer);
}

} // namespace

Cursor::Cursor(Surface const &surface, int hotX, int hotY)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateColorCursor(surface.get(), hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

Cursor::Cursor(SDL_SystemCursor id)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateSystemCursor(id);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

// SDL_CreateCursor reads the bitmaps without checking them, so it crashes on nullptr.
Cursor::Cursor(Uint8 const *data, Uint8 const *mask, int width, int height, int hotX, int hotY)
{
    if (data == nullptr)
    {
        SDL_InvalidParamError("data");
        return;
    }
    if (mask == nullptr)
    {
        SDL_InvalidParamError("mask");
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_Cursor *cursor = SDL_CreateCursor(data, mask, width, height, hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return;
    }
    adopt(cursor, std::move(hold));
}

Cursor::Cursor(SDL_Cursor *cursor) noexcept
{
    if (cursor == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        SDL_DestroyCursor(cursor); // Ownership was transferred
        return;
    }
    adopt(cursor, std::move(hold));
}

Cursor::Cursor(SDL_Cursor *cursor, std::uint64_t session, detail::SubsystemHold hold) noexcept
    : cursor_(cursor), session_(session), hold_(std::move(hold))
{
}

// Becomes the owner of a cursor, or destroys it (before the hold goes) if there is no session.
void Cursor::adopt(SDL_Cursor *cursor, detail::SubsystemHold hold) noexcept
{
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        SDL_DestroyCursor(cursor);
        return;
    }
    cursor_ = cursor;
    session_ = session;
    hold_ = std::move(hold);
}

Cursor Cursor::borrow(SDL_Cursor *cursor) noexcept
{
    if (cursor == nullptr)
    {
        return Cursor();
    }
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return Cursor();
    }
    return Cursor(cursor, session, detail::SubsystemHold());
}

Cursor::~Cursor()
{
    if (owns())
    {
        SDL_DestroyCursor(get());
    }
}

Cursor::Cursor(Cursor &&other) noexcept
    : cursor_(std::exchange(other.cursor_, nullptr)), session_(std::exchange(other.session_, 0)),
      hold_(std::move(other.hold_))
{
}

Cursor &Cursor::operator=(Cursor &&other) noexcept
{
    if (this != &other)
    {
        Cursor moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Cursor *Cursor::get() const noexcept
{
    return cursor_ != nullptr && detail::isCurrentSession(session_) ? cursor_ : nullptr;
}

bool Cursor::owns() const noexcept
{
    return get() != nullptr && detail::heldFlags(hold_) != 0;
}

SDL_Cursor *Cursor::release() noexcept
{
    SDL_Cursor *result = get();
    cursor_ = nullptr;
    session_ = 0;
    hold_.reset(); // Last: it may quit video
    return result;
}

void Cursor::reset(SDL_Cursor *cursor /* = nullptr */) noexcept
{
    if (owns() && cursor == cursor_)
    {
        return;
    }
    // The new cursor is adopted before the old one is destroyed
    Cursor adopted(cursor);
    swap(adopted);
}

void Cursor::swap(Cursor &other) noexcept
{
    std::swap(cursor_, other.cursor_);
    std::swap(session_, other.session_);
    hold_.swap(other.hold_);
}

Cursor Cursor::createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY)
{
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return Cursor();
    }
    // SDL_CreateAnimatedCursor takes a non-const array, but only reads it.
    SDL_Cursor *cursor = SDL_CreateAnimatedCursor(const_cast<SDL_CursorFrameInfo *>(frames), count, hotX, hotY);
    if (cursor == nullptr)
    {
        releaseKeepingError(hold);
        return Cursor();
    }
    Cursor result;
    result.adopt(cursor, std::move(hold));
    return result;
}

// SDL_SetCursor(nullptr) doesn't clear the cursor; it redraws the current one. So a Cursor that has none fails.
bool Cursor::set() const
{
    SDL_Cursor *cursor = get();
    if (cursor == nullptr)
    {
        return SDL_InvalidParamError("cursor");
    }
    return SDL_SetCursor(cursor);
}

} // namespace Sdlx
