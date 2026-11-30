#pragma once

#include "Window.h"

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>

namespace Sdlx
{

namespace detail
{
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A wrapper for an OpenGL context (SDL_GLContext, which points to an SDL_GLContextState), either owning it or
//! borrowing it.
//!
//! A GLContext is one of three kinds. An empty GLContext (default-constructed, moved-from or reset) has no context. An
//! owner owns its context and destroys it with SDL_GL_DestroyContext when the GLContext is destroyed or given a
//! different context. If the context is current, SDL first makes no context current. A borrowed handle (from borrow or
//! getCurrent) refers to a context someone else owns; it never destroys the context and holds no video subsystem.
//!
//! An owner holds the SDL video subsystem. Keep a Subsystem or Session at application scope so that video quits only
//! when you mean it to.
//!
//! After SDL_Quit every GLContext reads as empty: get() is nullptr and the destructor does nothing. SDL doesn't
//! destroy contexts when video quits, and can't destroy one afterward, so the context is left undestroyed.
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
    //! Creates an OpenGL context for a window and makes it current on this thread (wraps SDL_GL_CreateContext).
    explicit GLContext(Window const &window);

    //! Takes ownership of an OpenGL context (an SDL_GLContext).
    explicit GLContext(SDL_GLContext context = nullptr) noexcept;

    //! Returns a handle that borrows a context.
    [[nodiscard]] static GLContext borrow(SDL_GLContext context) noexcept;

    //! Destroys the context if this GLContext owns it (wraps SDL_GL_DestroyContext).
    ~GLContext();

    //! Not allowed: a GLContext can be moved but not copied.
    GLContext(GLContext const &) = delete;

    //! Not allowed: a GLContext can be moved but not copied.
    GLContext &operator=(GLContext const &) = delete;

    //! Move constructor.
    GLContext(GLContext &&other) noexcept;

    //! Move-assignment operator.
    GLContext &operator=(GLContext &&other) noexcept;

    //! Returns the context, or nullptr if there is none or SDL has quit since it was taken.
    SDL_GLContext get() const noexcept;

    //! Returns true if this GLContext owns its context, and so destroys it; false if it is empty or borrowed.
    bool owns() const noexcept;

    //! Releases the context and returns it, or nullptr if there is none.
    SDL_GLContext release() noexcept;

    //! Gains ownership of a new context, destroying the old one if this GLContext owned it.
    void reset(SDL_GLContext context = nullptr) noexcept;

    //! Exchanges the contexts of two GLContexts.
    void swap(GLContext &other) noexcept;

    //! Exchanges the contexts of two GLContexts.
    //!
    //! Found by argument-dependent lookup, so call it unqualified: `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The GLContexts to exchange
    friend void swap(GLContext &a, GLContext &b) noexcept { a.swap(b); }

    //! Returns true if there is a context, owned or borrowed.
    //!
    //! @return	true if there is a context
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Makes this the current context on this thread, drawing to a window (wraps SDL_GL_MakeCurrent).
    bool makeCurrent(Window const &window);

    //! Returns true if this is the current context on this thread (wraps SDL_GL_GetCurrentContext).
    bool isCurrent() const;

    //! @name The current context
    //! These wrap the SDL functions for the current context and window on this thread.
    //! @{

    //! Makes no context current on this thread (wraps SDL_GL_MakeCurrent).
    //!
    //! @return false on failure; call SDL_GetError for the reason.
    static bool clearCurrent() { return SDL_GL_MakeCurrent(nullptr, nullptr); }

    //! Returns a borrowed handle to the current context on this thread (wraps SDL_GL_GetCurrentContext).
    //!
    //! It is empty when there is none (always with video down). It never destroys the context.
    //!
    //! @return The borrowed handle, or an empty GLContext.
    //! @warning   See borrow: the handle is not told when its context is destroyed.
    static GLContext getCurrent() { return borrow(SDL_GL_GetCurrentContext()); }

    //! Returns a borrowed Window for the window the current context draws to on this thread (wraps
    //! SDL_GL_GetCurrentWindow).
    //!
    //! It is empty when there is none (always with video down). It never destroys the window, and reads as empty once
    //! SDL destroys it.
    //!
    //! @return The borrowed Window, or an empty Window.
    static Window getCurrentWindow() { return Window::borrow(SDL_GL_GetCurrentWindow()); }

    //! Sets the swap interval of the current context: how many vertical refreshes swapWindow waits for (wraps
    //! SDL_GL_SetSwapInterval).
    //!
    //! @param	interval	0 for immediate updates, 1 to sync with every refresh, or -1 for adaptive sync (sync
    //!						unless the frame is late)
    //! @return false on failure (for example, when adaptive sync isn't supported); call SDL_GetError for the reason.
    static bool setSwapInterval(int interval) { return SDL_GL_SetSwapInterval(interval); }

    //! Gets the swap interval of the current context (wraps SDL_GL_GetSwapInterval).
    //!
    //! @param	interval	Receives the swap interval (see setSwapInterval)
    //! @return false on failure; call SDL_GetError for the reason.
    static bool getSwapInterval(int &interval) { return SDL_GL_GetSwapInterval(&interval); }

    //! Shows what was drawn to a window with the current context, by swapping its buffers (wraps SDL_GL_SwapWindow).
    //!
    //! @param	window	The window, which the current context draws to
    //! @return false on failure; call SDL_GetError for the reason.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(SDL_INIT_VIDEO);
    //! Window window("SDL3/OpenGL Demo", 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    //! GLContext context(window);
    //!
    //! // Synchronize the buffer swap with the monitor's vertical refresh.
    //! GLContext::setSwapInterval(1);
    //!
    //! // ... OpenGL drawing calls ...
    //!
    //! // Show the current contents of the back buffer.
    //! GLContext::swapWindow(window);
    //! @endcode
    static bool swapWindow(Window const &window) { return SDL_GL_SwapWindow(window.get()); }

    //! @}

    //! @name Attributes
    //! These wrap the SDL functions for the attributes of the windows and contexts created next. Set them before
    //! creating the window, since some of them affect its pixel format.
    //! @{

    //! Sets an attribute (wraps SDL_GL_SetAttribute).
    //!
    //! @param	attribute	The attribute, such as SDL_GL_CONTEXT_MAJOR_VERSION
    //! @param	value		Its value
    //! @return false on failure; call SDL_GetError for the reason.
    //!
    //! @par Example
    //! @code{.cpp}
    //! Subsystem video(SDL_INIT_VIDEO);
    //! GLContext::setAttribute(SDL_GL_RED_SIZE, 5);
    //! GLContext::setAttribute(SDL_GL_GREEN_SIZE, 5);
    //! GLContext::setAttribute(SDL_GL_BLUE_SIZE, 5);
    //! GLContext::setAttribute(SDL_GL_DEPTH_SIZE, 16);
    //! GLContext::setAttribute(SDL_GL_DOUBLEBUFFER, 1);
    //!
    //! Window window("OpenGL Window", 640, 480, SDL_WINDOW_OPENGL);
    //! GLContext context(window);
    //! if (!context)
    //! {
    //!     SDL_Log("Couldn't create context: %s", SDL_GetError());
    //!     return;
    //! }
    //!
    //! int r = 0, g = 0, b = 0;
    //! GLContext::getAttribute(SDL_GL_RED_SIZE, r);
    //! GLContext::getAttribute(SDL_GL_GREEN_SIZE, g);
    //! GLContext::getAttribute(SDL_GL_BLUE_SIZE, b);
    //! SDL_Log("Red size: %d, Green size: %d, Blue size: %d", r, g, b);
    //! @endcode
    static bool setAttribute(SDL_GLAttr attribute, int value) { return SDL_GL_SetAttribute(attribute, value); }

    //! Gets the value of an attribute for the current context (wraps SDL_GL_GetAttribute).
    //!
    //! @param	attribute	The attribute
    //! @param	value		Receives its value
    //! @return false on failure (for example, when there is no current context); call SDL_GetError for the reason.
    static bool getAttribute(SDL_GLAttr attribute, int &value) { return SDL_GL_GetAttribute(attribute, &value); }

    //! Resets every attribute to its default value (wraps SDL_GL_ResetAttributes).
    static void resetAttributes() { SDL_GL_ResetAttributes(); }

    //! @}

    //! @name The OpenGL library
    //! These wrap the SDL functions for the OpenGL library. SDL loads it when the first OpenGL window is created.
    //! @{

    //! Loads an OpenGL library, before any OpenGL window is created (wraps SDL_GL_LoadLibrary).
    //!
    //! @param	path	The path of the library, or nullptr for the default
    //! @return false on failure; call SDL_GetError for the reason.
    static bool loadLibrary(char const *path = nullptr) { return SDL_GL_LoadLibrary(path); }

    //! Unloads the library loaded by loadLibrary (wraps SDL_GL_UnloadLibrary).
    static void unloadLibrary() { SDL_GL_UnloadLibrary(); }

    //! Returns the address of an OpenGL function, or nullptr if it isn't found (wraps SDL_GL_GetProcAddress).
    //!
    //! @param	name	The name of the function, such as "glClear"
    //! @return The address of the function, or nullptr.
    //! @note   Some platforms return a function only for the current context, and a non-null address doesn't mean
    //!         the context supports the function. Check its version or extensions first.
    //!
    //! @par Example
    //! @code{.cpp}
    //! using ActiveTextureFunc = void (*)(unsigned int);
    //! auto glActiveTextureARB = reinterpret_cast<ActiveTextureFunc>(GLContext::getProcAddress("glActiveTextureARB"));
    //! if (glActiveTextureARB != nullptr)
    //! {
    //!     glActiveTextureARB(GL_TEXTURE0_ARB);
    //! }
    //! @endcode
    static SDL_FunctionPointer getProcAddress(char const *name) { return SDL_GL_GetProcAddress(name); }

    //! Returns true if the current context supports an OpenGL extension (wraps SDL_GL_ExtensionSupported).
    //!
    //! @param	extension	The name of the extension, such as "GL_ARB_debug_output"
    //! @return true if the extension is supported
    //!
    //! @par Example
    //! @code{.cpp}
    //! if (GLContext::extensionSupported("GL_EXT_framebuffer_blit"))
    //! {
    //!     drawWithFramebufferBlit(); // faster!
    //! }
    //! else
    //! {
    //!     drawWithTexturedQuad(); // slower!
    //! }
    //! @endcode
    static bool extensionSupported(char const *extension) { return SDL_GL_ExtensionSupported(extension); }

    //! @}

  private:
    // Takes every member.
    GLContext(SDL_GLContext context, std::uint64_t session, detail::SubsystemHold hold) noexcept;

    // Becomes an owner of a non-null context given a non-empty hold. If SDL has no session, destroys the context.
    void adopt(SDL_GLContext context, detail::SubsystemHold hold) noexcept;

    SDL_GLContext context_ = nullptr; // The context; nullptr if empty.
    std::uint64_t session_ = 0;       // The session the context was taken in; 0 if empty.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Owner only: the video hold; empty for a borrowed handle.
};

} // namespace Sdlx
