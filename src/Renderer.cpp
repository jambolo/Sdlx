#include "Renderer.h"

#include <utility>

namespace Sdlx
{

// Self-move leaves the renderer alone: release returns the owned renderer, and reset does nothing when given the
// renderer it already holds.
Renderer &Renderer::operator=(Renderer &&other) noexcept
{
    reset(other.release());
    return *this;
}

SDL_Renderer *Renderer::release() noexcept
{
    SDL_Renderer *renderer = renderer_;
    renderer_ = nullptr;
    return renderer;
}

void Renderer::reset(SDL_Renderer *renderer /* = nullptr */) noexcept
{
    if (renderer != renderer_)
    {
        SDL_Renderer *old = renderer_;
        renderer_ = renderer;
        destroy(old);
    }
}

void Renderer::swap(Renderer &other) noexcept
{
    std::swap(renderer_, other.renderer_);
}

// The old objects are destroyed first, the renderer before the window it may draw to. SDL allows either order, but
// this one leaves no renderer whose window is gone. On failure, SDL destroys whatever it created.
bool Renderer::createWithWindow(char const *title, int width, int height, SDL_WindowFlags flags, Window &window,
                                Renderer &renderer)
{
    renderer.reset();
    window.reset();
    SDL_Window *newWindow = nullptr;
    SDL_Renderer *newRenderer = nullptr;
    if (!SDL_CreateWindowAndRenderer(title, width, height, flags, &newWindow, &newRenderer))
    {
        return false;
    }
    window.reset(newWindow);
    renderer.reset(newRenderer);
    return true;
}

// SDL_FlushRenderer doesn't check the renderer, so it crashes on nullptr.
bool Renderer::flush()
{
    if (renderer_ == nullptr)
    {
        return SDL_InvalidParamError("renderer");
    }
    return SDL_FlushRenderer(renderer_);
}

void Renderer::destroy(SDL_Renderer *renderer) noexcept
{
    if (renderer != nullptr)
    {
        SDL_DestroyRenderer(renderer);
    }
}

} // namespace Sdlx
