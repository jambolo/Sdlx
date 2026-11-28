#include "GLContext.h"

#include "Lifetime.h"

#include <utility>

namespace Sdlx
{

GLContext::GLContext(Window const &window)
{
    if (window.get() == nullptr)
    {
        SDL_InvalidParamError("window");
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        return;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window.get());
    if (context == nullptr)
    {
        // Releasing the hold may quit video and clear the error, so keep SDL's message.
        char buffer[512];
        SDL_strlcpy(buffer, SDL_GetError(), sizeof(buffer));
        hold.reset();
        SDL_SetError("%s", buffer);
        return;
    }
    adopt(context, std::move(hold));
}

GLContext::GLContext(SDL_GLContext context) noexcept
{
    if (context == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_VIDEO);
    if (!hold)
    {
        SDL_GL_DestroyContext(context); // Ownership was transferred
        return;
    }
    adopt(context, std::move(hold));
}

GLContext::GLContext(SDL_GLContext context, std::uint64_t session, detail::SubsystemHold hold) noexcept
    : context_(context), session_(session), hold_(std::move(hold))
{
}

// Becomes the owner of a context, or destroys it (before the hold goes) if there is no session.
void GLContext::adopt(SDL_GLContext context, detail::SubsystemHold hold) noexcept
{
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        SDL_GL_DestroyContext(context);
        return;
    }
    context_ = context;
    session_ = session;
    hold_ = std::move(hold);
}

GLContext GLContext::borrow(SDL_GLContext context) noexcept
{
    if (context == nullptr)
    {
        return GLContext();
    }
    std::uint64_t session = detail::currentSession();
    if (session == 0)
    {
        return GLContext();
    }
    return GLContext(context, session, detail::SubsystemHold());
}

GLContext::~GLContext()
{
    if (owns())
    {
        SDL_GL_DestroyContext(get());
    }
}

GLContext::GLContext(GLContext &&other) noexcept
    : context_(std::exchange(other.context_, nullptr)), session_(std::exchange(other.session_, 0)),
      hold_(std::move(other.hold_))
{
}

// Self-move changes nothing.
GLContext &GLContext::operator=(GLContext &&other) noexcept
{
    if (this != &other)
    {
        GLContext moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_GLContext GLContext::get() const noexcept
{
    return context_ != nullptr && detail::isCurrentSession(session_) ? context_ : nullptr;
}

bool GLContext::owns() const noexcept
{
    return get() != nullptr && detail::heldFlags(hold_) != 0;
}

SDL_GLContext GLContext::release() noexcept
{
    SDL_GLContext result = get();
    context_ = nullptr;
    session_ = 0;
    hold_.reset(); // Last: it may quit video
    return result;
}

void GLContext::reset(SDL_GLContext context /* = nullptr */) noexcept
{
    if (owns() && context == context_)
    {
        return;
    }
    // The new context is adopted before the old one is destroyed
    GLContext adopted(context);
    swap(adopted);
}

void GLContext::swap(GLContext &other) noexcept
{
    std::swap(context_, other.context_);
    std::swap(session_, other.session_);
    hold_.swap(other.hold_);
}

// SDL_GL_MakeCurrent with a null context makes no context current, which isn't what makeCurrent means.
bool GLContext::makeCurrent(Window const &window)
{
    SDL_GLContext context = get();
    if (context == nullptr)
    {
        return SDL_InvalidParamError("context");
    }
    return SDL_GL_MakeCurrent(window.get(), context);
}

bool GLContext::isCurrent() const
{
    SDL_GLContext context = get();
    return context != nullptr && SDL_GL_GetCurrentContext() == context;
}

} // namespace Sdlx
