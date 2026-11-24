#include "Cursor.h"

#include <utility>

namespace Sdlx
{

// SDL_CreateCursor reads the bitmaps without checking them, so it crashes on nullptr.
Cursor::Cursor(Uint8 const *data, Uint8 const *mask, int width, int height, int hotX, int hotY)
{
    if (data == nullptr)
    {
        SDL_InvalidParamError("data");
    }
    else if (mask == nullptr)
    {
        SDL_InvalidParamError("mask");
    }
    else
    {
        cursor_ = SDL_CreateCursor(data, mask, width, height, hotX, hotY);
    }
}

// Self-move leaves the cursor alone: release returns the owned cursor, and reset does nothing when given the cursor
// it already holds.
Cursor &Cursor::operator=(Cursor &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_Cursor *Cursor::release() noexcept
{
    SDL_Cursor *cursor = cursor_;
    cursor_ = nullptr;
    return cursor;
}

void Cursor::reset(SDL_Cursor *cursor /* = nullptr */) noexcept
{
    if (cursor != cursor_)
    {
        SDL_Cursor *old = cursor_;
        cursor_ = cursor;
        SDL_DestroyCursor(old);
    }
}

void Cursor::swap(Cursor &other) noexcept
{
    std::swap(cursor_, other.cursor_);
}

// SDL_CreateAnimatedCursor takes a non-const array, but only reads it.
Cursor Cursor::createAnimated(SDL_CursorFrameInfo const *frames, int count, int hotX, int hotY)
{
    return Cursor(SDL_CreateAnimatedCursor(const_cast<SDL_CursorFrameInfo *>(frames), count, hotX, hotY));
}

// SDL_SetCursor(nullptr) doesn't clear the cursor; it redraws the current one. So a Cursor that owns nothing fails.
bool Cursor::set() const
{
    if (cursor_ == nullptr)
    {
        return SDL_InvalidParamError("cursor");
    }
    return SDL_SetCursor(cursor_);
}

} // namespace Sdlx
