#include "GLContext.h"

#include "Lifetime.h"

#include <utility>

namespace Sdlx
{

//! @details The GLContext holds the video subsystem while it owns the context. Its version, profile and so on are set
//! by the attributes (see setAttribute). On failure, the GLContext is empty; call SDL_GetError for the reason.
//!
//! @param	window	The window, created with SDL_WINDOW_OPENGL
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

//! @details The GLContext holds the video subsystem while it owns the context. If the video subsystem can't be held,
//! the context is destroyed (which fails if video is down) and the GLContext is empty.
//!
//! @param	context		The context to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_GL_DestroyContext.
//! @warning   The context must be live and created in the current session.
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

//! @details It never initializes or holds video, and never destroys the context. It reads as empty after SDL_Quit. If
//! the context is nullptr, or SDL isn't initialized, the handle is empty.
//!
//! @param	context		The context to borrow. It may be nullptr.
//! @return The borrowing handle.
//! @warning   The handle is not told when its owner destroys the context. SDL does not validate contexts, so never
//!            use a borrowed GLContext after the context is destroyed.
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

//! @param	other	The GLContext to take the context from; it is left empty
GLContext::GLContext(GLContext &&other) noexcept
    : context_(std::exchange(other.context_, nullptr)), session_(std::exchange(other.session_, 0)),
      hold_(std::move(other.hold_))
{
}

//! @param	other	The GLContext to take the context from; it is left empty
//! @return This GLContext.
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

//! @note   The returned context is borrowed. Do not call SDL_GL_DestroyContext on it.
//! @return The context, or nullptr.
SDL_GLContext GLContext::get() const noexcept
{
    return context_ != nullptr && detail::isCurrentSession(session_) ? context_ : nullptr;
}

//! @return true if the context is owned
bool GLContext::owns() const noexcept
{
    return get() != nullptr && detail::heldFlags(hold_) != 0;
}

//! @details The GLContext is left empty.
//!
//! @return The context, or nullptr if there is none.
//! @note   Ownership is transferred. The caller must call SDL_GL_DestroyContext on the returned context.
//! @warning   If this GLContext held the last video hold, video quits and the context can no longer be destroyed.
//!            Keep a Subsystem or Session, or the context's Window.
//! @warning   The context from a borrowed handle carries no ownership; don't destroy it.
SDL_GLContext GLContext::release() noexcept
{
    SDL_GLContext result = get();
    context_ = nullptr;
    session_ = 0;
    hold_.reset(); // Last: it may quit video
    return result;
}

//! @param	context		The context to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_GL_DestroyContext.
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

//! @param	other	The GLContext to exchange with
void GLContext::swap(GLContext &other) noexcept
{
    std::swap(context_, other.context_);
    std::swap(session_, other.session_);
    hold_.swap(other.hold_);
}

//! @param	window	The window, created with SDL_WINDOW_OPENGL and compatible with the context
//! @return false on failure (for example, when no context is owned); call SDL_GetError for the reason.
bool GLContext::makeCurrent(Window const &window)
{
    // SDL_GL_MakeCurrent with a null context makes no context current, which isn't what makeCurrent means.
    SDL_GLContext context = get();
    if (context == nullptr)
    {
        return SDL_InvalidParamError("context");
    }
    return SDL_GL_MakeCurrent(window.get(), context);
}

//! @return true if this is the current context; false if it isn't, or there is no context
bool GLContext::isCurrent() const
{
    SDL_GLContext context = get();
    return context != nullptr && SDL_GL_GetCurrentContext() == context;
}

} // namespace Sdlx
