#include "GLContext.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the context alone: release returns the owned context, and reset does nothing when given the context
// it already holds.
GLContext &GLContext::operator=(GLContext &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_GLContext GLContext::release() noexcept
{
    SDL_GLContext context = context_;
    context_ = nullptr;
    return context;
}

void GLContext::reset(SDL_GLContext context /* = nullptr */) noexcept
{
    if (context != context_)
    {
        SDL_GLContext old = context_;
        context_ = context;
        destroy(old);
    }
}

void GLContext::swap(GLContext &other) noexcept
{
    std::swap(context_, other.context_);
}

// SDL_GL_MakeCurrent with a null context makes no context current, which isn't what makeCurrent means.
bool GLContext::makeCurrent(Window const &window)
{
    if (context_ == nullptr)
    {
        return SDL_InvalidParamError("context");
    }
    return SDL_GL_MakeCurrent(window.get(), context_);
}

void GLContext::destroy(SDL_GLContext context) noexcept
{
    if (context != nullptr)
    {
        SDL_GL_DestroyContext(context);
    }
}

} // namespace Sdlx
