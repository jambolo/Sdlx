#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

namespace Sdlx
{

//! An owning wrapper for an OpenGL context (SDL_GLContext, which points to an SDL_GLContextState).
//
//! A GLContext owns at most one OpenGL context, and destroys it with SDL_GL_DestroyContext when the GLContext is
//! destroyed or given a different context. If the context is current, SDL first makes no context current. A
//! default-constructed or moved-from GLContext owns nothing.
//!
//! An OpenGL context has no reference count, so a GLContext can be moved but not copied.
//!
//! The wrapper never converts implicitly to SDL_GLContext. Call get to pass the context to an SDL function, or release
//! to give up ownership of it.
//!
//! The static member functions wrap SDL's functions for OpenGL as a whole: the attributes of the contexts to create,
//! the swap interval, swapping a window's buffers, and the OpenGL library and its extensions.
//!
//! @warning    Destroy or release every GLContext before the video subsystem quits. SDL can't destroy a context
//!             afterward.
//! @warning    Use a GLContext only on the thread that created its window.

class GLContext
{
  public:
    //! Creates an OpenGL context for a window, and makes it current. Its version, profile and so on are set by the
    //! attributes (see setAttribute). On failure, the GLContext owns nothing; call SDL_GetError for the reason.
    //!
    //! @param	window	The window, created with SDL_WINDOW_OPENGL
    explicit GLContext(Window const &window) : context_(SDL_GL_CreateContext(window.get())) {}

    //! Takes ownership of an OpenGL context.
    //!
    //! @param	context		The context to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_GL_DestroyContext.
    explicit GLContext(SDL_GLContext context = nullptr) noexcept : context_(context) {}

    // Destructor.
    ~GLContext() { destroy(context_); }

    GLContext(GLContext const &) = delete;
    GLContext &operator=(GLContext const &) = delete;

    //! Move constructor.
    GLContext(GLContext &&other) noexcept : context_(other.release()) {}

    //! Move-assignment operator.
    GLContext &operator=(GLContext &&other) noexcept;

    //! Returns the owned context, or nullptr if there is none.
    //!
    //! @note   The returned context is borrowed. Do not call SDL_GL_DestroyContext on it.
    SDL_GLContext get() const noexcept { return context_; }

    //! Releases ownership of the owned context and returns it, or nullptr if there is none.
    //!
    //! @note   Ownership is transferred. The caller must call SDL_GL_DestroyContext on the returned context.
    SDL_GLContext release() noexcept;

    //! Gains ownership of a new context, destroying the old one if there is one.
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

    //! Returns true if a context is owned.
    explicit operator bool() const noexcept { return context_ != nullptr; }

    //! Makes this the current context on this thread, drawing to a window.
    //!
    //! @param	window	The window, created with SDL_WINDOW_OPENGL and compatible with the context
    //! @return false on failure (for example, when no context is owned); call SDL_GetError for the reason.
    bool makeCurrent(Window const &window);

    //! Returns true if this is the current context on this thread.
    bool isCurrent() const { return context_ != nullptr && SDL_GL_GetCurrentContext() == context_; }

    //! @name The current context
    //! These wrap the SDL functions for the current context and window on this thread.
    //! @{

    //! Makes no context current on this thread.
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    static bool clearCurrent() { return SDL_GL_MakeCurrent(nullptr, nullptr); }

    //! Returns the current context on this thread, or nullptr if there is none.
    //!
    //! @note   The returned context is borrowed. Do not call SDL_GL_DestroyContext on it.
    static SDL_GLContext getCurrent() { return SDL_GL_GetCurrentContext(); }

    //! Returns the window the current context draws to on this thread, or nullptr if there is none.
    //!
    //! @note   The returned pointer is borrowed. Do not call SDL_DestroyWindow on it.
    static SDL_Window *getCurrentWindow() { return SDL_GL_GetCurrentWindow(); }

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
    // Destroys a context, if there is one. SDL_GL_DestroyContext(nullptr) would set SDL's error message.
    static void destroy(SDL_GLContext context) noexcept;

    SDL_GLContext context_ = nullptr; // The owned context
};

} // namespace Sdlx
