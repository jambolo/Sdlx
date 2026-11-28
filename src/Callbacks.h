// Callback helpers: the process-wide callback registry, registrations of callables that SDL calls back, and one-shot
// callback records.
//
// This header is private: it is not installed, and no public header includes it. A wrapper stores a registration as
// the bare std::shared_ptr<void> token (see CallbackRegistration), so its public header needs no declaration from here.

#pragma once

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace Sdlx::detail
{

//! Stores a callable in the process-wide callback registry under a new key. SDL is given the key as userdata instead of
//! a pointer to the callable, so a callback that SDL runs after the callable was unregistered finds nothing.
//!
//! @param	callable	The callable to store.
//! @return The key: non-null, unique and never reused in the process. nullptr if callable is nullptr
//!         (SDL_InvalidParamError) or on allocation failure (SDL_OutOfMemory).
void *registerCallback(std::shared_ptr<void> callable) noexcept;

//! Looks a callable up in the registry. Calls no SDL function and sets no error.
//!
//! @param	key		The key registerCallback returned.
//! @return A copy of the stored pointer; nullptr if the key is not registered (including nullptr).
std::shared_ptr<void> findCallback(void *key) noexcept;

//! Removes a key from the registry. Never waits: a call in progress keeps the callable alive through its own copy.
//!
//! @param	key		The key registerCallback returned.
//! @return true if the key was registered, false otherwise.
bool unregisterCallback(void *key) noexcept;

//! Registers a callable (as registerCallback does) and returns a token for the key: the token's get() is the key, and
//! when the last copy of the token goes, the key is unregistered (as unregisterCallback does).
//!
//! @param	callable	The callable to store.
//! @return The token; empty if callable is nullptr (SDL_InvalidParamError) or on allocation failure (SDL_OutOfMemory;
//!         nothing stays registered).
std::shared_ptr<void> registerCallbackToken(std::shared_ptr<void> callable) noexcept;

//! The registration of a callable that SDL calls back, identified by a registry key given to SDL as userdata. The
//! primary template is not defined; use the R(Args...) specialization.
//!
//! @tparam	Signature	The signature of the callable without the userdata parameter.
template <typename Signature> class CallbackRegistration;

//! A move-only registration of a std::function in the callback registry. The callable runs on whatever thread SDL calls
//! from. A callable that throws terminates the program. A call may start after unregister() returned; it then finds no
//! callable and does nothing.
//!
//! A wrapper stores its registration as the bare token (std::shared_ptr<void>, see registerCallbackToken), which its
//! public header can name without a declaration from here: an rvalue registration converts to it, and the explicit
//! constructor turns it back. On the token, get() is userdata(), reset() is unregister(), and operator bool is the
//! registration's.
//!
//! @tparam	R		The return type.
//! @tparam	Args	The parameter types after the userdata parameter.
template <typename R, typename... Args> class CallbackRegistration<R(Args...)>
{
  public:
    //! The callable type.
    using Function = std::function<R(Args...)>;

    //! Creates an empty registration. Calls no SDL function.
    CallbackRegistration() noexcept = default;

    //! Registers a callable.
    //!
    //! @param	function	The callable. If empty, the registration is empty and SDL_InvalidParamError is called.
    explicit CallbackRegistration(Function function) noexcept
    {
        if (!function)
        {
            SDL_InvalidParamError("function");
            return;
        }
        std::shared_ptr<Function> stored;
        try
        {
            stored = std::make_shared<Function>(std::move(function));
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            return;
        }
        token_ = registerCallbackToken(std::move(stored));
    }

    //! Takes over the token of a registration, as a wrapper stores it.
    //!
    //! @param	token	The token, or nullptr for an empty registration. It must come from a registration of the same
    //!                 signature.
    explicit CallbackRegistration(std::shared_ptr<void> token) noexcept : token_(std::move(token))
    {
    }

    CallbackRegistration(CallbackRegistration const &) = delete;
    CallbackRegistration &operator=(CallbackRegistration const &) = delete;

    //! Moves a registration; the source is left empty.
    //!
    //! @param	other	The source.
    CallbackRegistration(CallbackRegistration &&other) noexcept = default;

    //! Unregisters this registration's own callable, then takes over the other one; the source is left empty.
    //!
    //! @param	other	The source.
    //! @return This.
    CallbackRegistration &operator=(CallbackRegistration &&other) noexcept
    {
        if (this != &other)
        {
            unregister();
            token_ = std::move(other.token_);
        }
        return *this;
    }

    //! Unregisters the callable.
    ~CallbackRegistration() = default;

    //! Hands the token over, for a wrapper to store; the registration is left empty and the callable stays registered
    //! until the token goes.
    //!
    //! @return The token, or nullptr if the registration was empty.
    operator std::shared_ptr<void>() && noexcept
    {
        return std::move(token_);
    }

    //! The key to pass to SDL as userdata.
    //!
    //! @return The key; nullptr if empty or unregistered.
    void *userdata() const noexcept
    {
        return token_.get();
    }

    //! Whether the registration holds a callable.
    //!
    //! @return userdata() != nullptr.
    explicit operator bool() const noexcept
    {
        return token_ != nullptr;
    }

    //! Unregisters the callable and becomes empty. Never waits. Safe to call from inside the callable.
    void unregister() noexcept
    {
        token_.reset();
    }

    //! The function to give SDL as the callback.
    //!
    //! @param	userdata	The key.
    //! @param	args		The arguments SDL passes.
    //! @return The result of the callable, or R{} if the key is not registered.
    static R SDLCALL trampoline(void *userdata, Args... args) noexcept
    {
        return invoke(userdata, args...);
    }

    //! Looks the callable up and calls it. The registry lock is not held during the call.
    //!
    //! @param	userdata	The key.
    //! @param	args		The arguments to pass.
    //! @return The result of the callable, or R{} (nothing for void) if the key is not registered.
    static R invoke(void *userdata, Args... args) noexcept
    {
        std::shared_ptr<void> callable = findCallback(userdata);
        if (!callable)
        {
            if constexpr (std::is_void_v<R>)
            {
                return;
            }
            else
            {
                return R{};
            }
        }
        return (*static_cast<Function *>(callable.get()))(args...);
    }

  private:
    std::shared_ptr<void> token_; //!< The token of the registry key; nullptr if empty.
};

//! A one-shot callback record: a heap-allocated callable that SDL calls at most once, given to SDL as userdata. The
//! primary template is not defined; use the R(Args...) specialization.
//!
//! @tparam	Signature	The signature of the callable without the userdata parameter.
template <typename Signature> class OneShotCallback;

//! A move-only record owning a std::function that SDL calls once. The record's address is the userdata; the trampoline
//! takes ownership of the record, calls the callable once and deletes the record, on the thread SDL calls from. A
//! callable that throws terminates the program. A callable is never deleted while SDL may still call it.
//!
//! Usage protocol:
//! @code
//! OneShotCallback<void()> callback(std::move(function));
//! if (!SDL_RunOnMainThread(OneShotCallback<void()>::trampoline, callback.userdata(), false))
//! {
//!     return false; // SDL refused and will not call: callback's destructor deletes the record
//! }
//! callback.release(); // SDL called it already, or will call it once; the trampoline deletes the record
//! @endcode
//! For an SDL function that always calls back exactly once (even on failure), release() the record before or right
//! after the call. A record SDL accepted but never calls (a queued SDL_RunOnMainThread callback discarded when events
//! quit) leaks, deliberately.
//!
//! @tparam	R		The return type.
//! @tparam	Args	The parameter types after the userdata parameter.
template <typename R, typename... Args> class OneShotCallback<R(Args...)>
{
  public:
    //! The callable type.
    using Function = std::function<R(Args...)>;

    //! Creates an empty record. Calls no SDL function.
    OneShotCallback() noexcept = default;

    //! Creates a record holding a callable.
    //!
    //! @param	function	The callable. If empty, the record is empty and SDL_InvalidParamError is called.
    explicit OneShotCallback(Function function) noexcept
    {
        if (!function)
        {
            SDL_InvalidParamError("function");
            return;
        }
        try
        {
            record_ = new Function(std::move(function));
        }
        catch (std::bad_alloc &)
        {
            SDL_OutOfMemory();
        }
    }

    OneShotCallback(OneShotCallback const &) = delete;
    OneShotCallback &operator=(OneShotCallback const &) = delete;

    //! Moves a record; the source is left empty.
    //!
    //! @param	other	The source.
    OneShotCallback(OneShotCallback &&other) noexcept : record_(std::exchange(other.record_, nullptr))
    {
    }

    //! Deletes this object's unreleased record, then takes over the other one; the source is left empty.
    //!
    //! @param	other	The source.
    //! @return This.
    OneShotCallback &operator=(OneShotCallback &&other) noexcept
    {
        if (this != &other)
        {
            delete std::exchange(record_, std::exchange(other.record_, nullptr));
        }
        return *this;
    }

    //! Deletes the record if it was not released; the callable is destroyed uncalled.
    ~OneShotCallback()
    {
        delete record_;
    }

    //! The address to pass to SDL as userdata.
    //!
    //! @return The record's address; nullptr if empty or released.
    void *userdata() const noexcept
    {
        return record_;
    }

    //! Whether the object holds a record.
    //!
    //! @return userdata() != nullptr.
    explicit operator bool() const noexcept
    {
        return userdata() != nullptr;
    }

    //! Gives up the record without touching it (SDL may already have called, and deleted, it) and becomes empty.
    //!
    //! @return The record's address as userdata() returned it before; nullptr if empty.
    void *release() noexcept
    {
        return std::exchange(record_, nullptr);
    }

    //! The function to give SDL as the callback.
    //!
    //! @param	userdata	The record's address.
    //! @param	args		The arguments SDL passes.
    //! @return The result of the callable, or R{} if userdata is nullptr.
    static R SDLCALL trampoline(void *userdata, Args... args) noexcept
    {
        return invoke(userdata, args...);
    }

    //! Takes ownership of the record, calls the callable once and deletes the record on the calling thread. Called at
    //! most once per record.
    //!
    //! @param	userdata	The record's address.
    //! @param	args		The arguments to pass.
    //! @return The result of the callable, or R{} (nothing for void) if userdata is nullptr.
    static R invoke(void *userdata, Args... args) noexcept
    {
        if (userdata == nullptr)
        {
            if constexpr (std::is_void_v<R>)
            {
                return;
            }
            else
            {
                return R{};
            }
        }
        std::unique_ptr<Function> owner(static_cast<Function *>(userdata));
        if constexpr (std::is_void_v<R>)
        {
            (*owner)(args...);
        }
        else
        {
            R result = (*owner)(args...);
            owner.reset();
            return result;
        }
    }

  private:
    Function *record_ = nullptr; //!< The record; nullptr if empty or released.
};

} // namespace Sdlx::detail
