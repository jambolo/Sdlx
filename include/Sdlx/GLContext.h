#pragma once

#include "Lifetime.h"
#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>

namespace Sdlx
{

//! A wrapper for an OpenGL context (SDL_GLContext, which points to an SDL_GLContextState), either owning it or
//! borrowing it.
//
//! A GLContext is one of three kinds. An empty GLContext (default-constructed, moved-from or reset) has no context. An
//! owner owns its context and destroys it with SDL_GL_DestroyContext when the GLContext is destroyed or given a
//! different context. If the context is current, SDL first makes no context current. A borrowed handle (from borrow or
//! getCurrent) refers to a context someone else owns; it never destroys the context and holds no video subsystem.
//!
//! An owner holds the SDL video subsystem. The window constructor needs a live window, which already has video up;
//! keep a Subsystem or Library at application scope so that video quits only when you mean it to.
//!
//! Every GLContext records the SDL session it was taken in. After SDL_Quit every GLContext reads as empty: get() is
//! nullptr and the destructor does nothing. SDL doesn't destroy contexts when video quits, and can't destroy one
//! afterward, so the context is left undestroyed and no destroy call is made.
//!
//! An OpenGL context has no reference count, so a GLContext can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GLContext. Call get to pass the context to an SDL function, or release
//! to give up ownership of it.
//!
//! The static member functions wrap SDL's functions for OpenGL as a whole: the attributes of the contexts to create,
//! the swap interval, swapping a window's buffers, and the OpenGL library and its extensions.
//!
//! @warning    Destruction that bypasses Sdlx (a raw SDL_GL_DestroyContext on get(), a raw SDL_QuitSubSystem) is not
//!             detected.
//! @warning    A borrowed handle is not told when its context is destroyed.
//! @warning    Use a GLContext only on the thread that created its window.

class GLContext
{
  public:
    //! Creates an OpenGL context for a window, and makes it current on this thread. Its version, profile and so on are
    //! set by the attributes (see setAttribute). The GLContext holds the video subsystem while it owns the context. On
    //! failure, the GLContext is empty; call SDL_GetError for the reason.
    //!
    //! @param	window	The window, created with SDL_WINDOW_OPENGL
    explicit GLContext(Window const &window);

    //! Takes ownership of an OpenGL context, and holds the video subsystem while owning it. If the video subsystem
    //! can't be held, the context is destroyed (which fails if video is down) and the GLContext is empty.
    //!
    //! @param	context		The context to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_GL_DestroyContext.
    //! @warning   The context must be live and created in the current session.
    explicit GLContext(SDL_GLContext context = nullptr) noexcept;

    //! Returns a handle that borrows a context. It never initializes or holds video, and never destroys the context.
    //! It reads as empty after SDL_Quit. If the context is nullptr, or SDL isn't initialized, the handle is empty.
    //!
    //! @param	context		The context to borrow. It may be nullptr.
    //! @warning   The handle is not told when its owner destroys the context. SDL does not validate contexts, so never
    //!            use a borrowed GLContext after the context is destroyed.
    [[nodiscard]] static GLContext borrow(SDL_GLContext context) noexcept;

    //! Destructor. Destroys the context if this GLContext owns it.
    ~GLContext();

    GLContext(GLContext const &) = delete;
    GLContext &operator=(GLContext const &) = delete;

    //! Move constructor. The other GLContext is left empty.
    GLContext(GLContext &&other) noexcept;

    //! Move-assignment operator.
    GLContext &operator=(GLContext &&other) noexcept;

    //! Returns the context, or nullptr if there is none or SDL has quit since it was taken.
    //!
    //! @note   The returned context is borrowed. Do not call SDL_GL_DestroyContext on it.
    SDL_GLContext get() const noexcept
    {
        return context_ != nullptr && detail::isCurrentSession(session_) ? context_ : nullptr;
    }

    //! Returns true if this GLContext owns its context, and so destroys it; false if it is empty or borrowed.
    bool owns() const noexcept { return get() != nullptr && static_cast<bool>(hold_); }

    //! Releases the context and returns it, or nullptr if there is none. The GLContext is left empty.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_GL_DestroyContext on the returned context.
    //! @warning   If this GLContext held the last video hold, video quits and the context can no longer be destroyed.
    //!            Keep a Subsystem or Library, or the context's Window.
    //! @warning   The context from a borrowed handle carries no ownership; don't destroy it.
    SDL_GLContext release() noexcept;

    //! Gains ownership of a new context, destroying the old one if this GLContext owned it.
    //!
    //! @param	context		The context to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_GL_DestroyContext.
    void reset(SDL_GLContext context = nullptr) noexcept;

    //! Exchanges the contexts of two GLContexts.
    //!
    //! @param	other	The GLContext to exchange with
    void swap(GLContext &other) noexcept;

    //! Exchanges the contexts of two GLContexts. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GLContexts to exchange
    friend void swap(GLContext &a, GLContext &b) noexcept { a.swap(b); }

    //! Returns true if there is a context, owned or borrowed.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Makes this the current context on this thread, drawing to a window.
    //!
    //! @param	window	The window, created with SDL_WINDOW_OPENGL and compatible with the context
    //! @return false on failure (for example, when no context is owned); call SDL_GetError for the reason.
    bool makeCurrent(Window const &window);

    //! Returns true if this is the current context on this thread.
    bool isCurrent() const;

    //! @name The current context
    //! These wrap the SDL functions for the current context and window on this thread.
    //! @{

    //! Makes no context current on this thread.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    static bool clearCurrent() { return SDL_GL_MakeCurrent(nullptr, nullptr); }

    //! Returns a borrowed handle to the current context on this thread. It is empty when there is none (always with
    //! video down). It never destroys the context.
    //!
    //! @warning   See borrow: the handle is not told when its context is destroyed.
    static GLContext getCurrent() { return borrow(SDL_GL_GetCurrentContext()); }

    //! Returns a borrowed Window for the window the current context draws to on this thread. It is empty when there is
    //! none (always with video down). It never destroys the window, and reads as empty once SDL destroys it.
    static Window getCurrentWindow() { return Window::borrow(SDL_GL_GetCurrentWindow()); }

    //! Sets the swap interval of the current context: how many vertical refreshes swapWindow waits for.
    //!
    //! @param	interval	0 for immediate updates, 1 to sync with every refresh, or -1 for adaptive sync (sync
    //!						unless the frame is late)
    //! @return false on failure (for example, when adaptive sync isn't supported); call SDL_GetError for the reason.
    static bool setSwapInterval(int interval) { return SDL_GL_SetSwapInterval(interval); }

    //! Gets the swap interval of the current context.
    //!
    //! @param	interval	Receives the swap interval (see setSwapInterval)
    //! @return false on failure; call SDL_GetError for the reason.
    static bool getSwapInterval(int &interval) { return SDL_GL_GetSwapInterval(&interval); }

    //! Shows what was drawn to a window with the current context, by swapping its buffers.
    //!
    //! @param	window	The window, which the current context draws to
    //! @return false on failure; call SDL_GetError for the reason.
    static bool swapWindow(Window const &window) { return SDL_GL_SwapWindow(window.get()); }

    //! @}

    //! @name Attributes
    //! These wrap the SDL functions for the attributes of the windows and contexts created next. Set them before
    //! creating the window, since some of them affect its pixel format.
    //! @{

    //! Sets an attribute.
    //!
    //! @param	attribute	The attribute, such as SDL_GL_CONTEXT_MAJOR_VERSION
    //! @param	value		Its value
    //! @return false on failure; call SDL_GetError for the reason.
    static bool setAttribute(SDL_GLAttr attribute, int value) { return SDL_GL_SetAttribute(attribute, value); }

    //! Gets the value of an attribute for the current context.
    //!
    //! @param	attribute	The attribute
    //! @param	value		Receives its value
    //! @return false on failure (for example, when there is no current context); call SDL_GetError for the reason.
    static bool getAttribute(SDL_GLAttr attribute, int &value) { return SDL_GL_GetAttribute(attribute, &value); }

    //! Resets every attribute to its default value.
    static void resetAttributes() { SDL_GL_ResetAttributes(); }

    //! @}

    //! @name The OpenGL library
    //! These wrap the SDL functions for the OpenGL library. SDL loads it when the first OpenGL window is created.
    //! @{

    //! Loads an OpenGL library, before any OpenGL window is created.
    //!
    //! @param	path	The path of the library, or nullptr for the default
    //! @return false on failure; call SDL_GetError for the reason.
    static bool loadLibrary(char const *path = nullptr) { return SDL_GL_LoadLibrary(path); }

    //! Unloads the library loaded by loadLibrary.
    static void unloadLibrary() { SDL_GL_UnloadLibrary(); }

    //! Returns the address of an OpenGL function, or nullptr if it isn't found.
    //!
    //! @param	name	The name of the function, such as "glClear"
    //! @note   Some platforms return a function only for the current context, and a non-null address doesn't mean
    //!         the context supports the function. Check its version or extensions first.
    static SDL_FunctionPointer getProcAddress(char const *name) { return SDL_GL_GetProcAddress(name); }

    //! Returns true if the current context supports an OpenGL extension.
    //!
    //! @param	extension	The name of the extension, such as "GL_ARB_debug_output"
    static bool extensionSupported(char const *extension) { return SDL_GL_ExtensionSupported(extension); }

    //! @}

  private:
    //! Takes every member.
    GLContext(SDL_GLContext context, std::uint64_t session, detail::SubsystemHold hold) noexcept;

    //! Becomes an owner of a non-null context given a non-empty hold. If SDL has no session, destroys the context.
    void adopt(SDL_GLContext context, detail::SubsystemHold hold) noexcept;

    SDL_GLContext context_ = nullptr; //!< The context; nullptr if empty.
    std::uint64_t session_ = 0;       //!< The session the context was taken in; 0 if empty.
    detail::SubsystemHold hold_;      //!< Owner only: the video hold; empty for a borrowed handle.
};

} // namespace Sdlx
