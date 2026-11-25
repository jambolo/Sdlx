// Memory helpers: owning pointers for memory SDL hands out, and helpers that copy such memory and free it.

#pragma once

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Sdlx
{

//! Frees memory with SDL_free. Use it as the deleter of a std::unique_ptr that owns SDL-allocated memory.
struct SdlDeleter
{
    //! Frees memory.
    //!
    //! @param	pointer		The memory to free, or nullptr. It is not const: SDL memory the caller must free is
    //!                     returned as a non-const pointer, and SDL memory the caller must not free as a const pointer.
    void operator()(void *pointer) const noexcept
    {
        SDL_free(pointer);
    }
};

//! An owning pointer to memory that SDL_free frees.
//!
//! @tparam	T	The pointed-to type (T, T[] or void).
template <typename T> using SdlPtr = std::unique_ptr<T, SdlDeleter>;

} // namespace Sdlx

namespace Sdlx::detail
{

//! Copies a string SDL returned and frees the original with one SDL_free.
//!
//! @param	text	The string, or nullptr. A non-null pointer is always freed.
//! @return The copy; empty if text is nullptr (no SDL call) or on failure (SDL_OutOfMemory was called).
std::string takeString(char *text) noexcept;

//! Copies an array SDL returned and frees the original with one SDL_free.
//!
//! The count is taken by reference on purpose. In takeArray(SDL_GetDisplays(&count), count) the order in which the
//! arguments are evaluated is unspecified (MSVC evaluates right to left), so a count passed by value could be read
//! before SDL writes it. A reference is read inside the body, after SDL wrote it.
//!
//! @tparam	T		The element type. A const pointer does not match.
//! @tparam	Count	An integral type.
//! @param	items	The array, or nullptr. A non-null pointer is always freed.
//! @param	count	The number of elements.
//! @return The copied elements; empty if items is nullptr, count is not positive, or on failure (SDL_OutOfMemory
//!         was called).
template <typename T, typename Count, typename = std::enable_if_t<!std::is_const_v<T> && std::is_integral_v<Count>>>
std::vector<T> takeArray(T *items, Count const &count) noexcept
{
    std::unique_ptr<void, SdlDeleter> owner(items);
    std::vector<T> result;
    if (items == nullptr || !(count > Count(0)))
    {
        return result;
    }
    try
    {
        auto const size = static_cast<std::size_t>(count);
        result.reserve(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            result.push_back(items[i]);
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        result.clear();
    }
    return result;
}

//! Converts the elements of an array SDL returned into a vector and frees the original with one SDL_free.
//!
//! The count is taken by reference for the reason given at the other takeArray overload. A plain copy is shallow: a
//! struct whose pointers point into the freed allocation (SDL_Locale) needs a converter that copies what they point
//! to. For an array of pointers into one allocation use a converter such as
//! [](SDL_DisplayMode *mode) { return *mode; }.
//!
//! @tparam	T			The element type. A const pointer does not match.
//! @tparam	Count		An integral type.
//! @tparam	Convert		A callable taking T & and returning the value to store. It must not throw anything but
//!                     std::bad_alloc.
//! @param	items		The array, or nullptr. A non-null pointer is always freed.
//! @param	count		The number of elements.
//! @param	convert		The converter; element i of the result is convert(items[i]).
//! @return The converted elements; empty if items is nullptr, count is not positive, or on failure (SDL_OutOfMemory
//!         was called).
template <typename T, typename Count, typename Convert,
          typename = std::enable_if_t<!std::is_const_v<T> && std::is_integral_v<Count>>>
auto takeArray(T *items, Count const &count, Convert convert) noexcept
    -> std::vector<std::decay_t<std::invoke_result_t<Convert &, T &>>>
{
    std::unique_ptr<void, SdlDeleter> owner(items);
    std::vector<std::decay_t<std::invoke_result_t<Convert &, T &>>> result;
    if (items == nullptr || !(count > Count(0)))
    {
        return result;
    }
    try
    {
        auto const size = static_cast<std::size_t>(count);
        result.reserve(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            result.push_back(convert(items[i]));
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        result.clear();
    }
    return result;
}

//! Copies an array of strings SDL returned and frees the array with one SDL_free. The strings must be part of the same
//! allocation. The count is taken by reference for the reason given at takeArray.
//!
//! @tparam	Count	An integral type.
//! @param	items	The array, or nullptr. A non-null pointer is always freed.
//! @param	count	The number of strings.
//! @return The copies, a null entry becoming ""; empty if items is nullptr, count is not positive, or on failure
//!         (SDL_OutOfMemory was called).
template <typename Count, typename = std::enable_if_t<std::is_integral_v<Count>>>
std::vector<std::string> takeStrings(char **items, Count const &count) noexcept
{
    std::unique_ptr<void, SdlDeleter> owner(items);
    std::vector<std::string> result;
    if (items == nullptr || !(count > Count(0)))
    {
        return result;
    }
    try
    {
        auto const size = static_cast<std::size_t>(count);
        result.reserve(size);
        for (std::size_t i = 0; i < size; ++i)
        {
            result.emplace_back(items[i] != nullptr ? items[i] : "");
        }
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        result.clear();
    }
    return result;
}

//! Copies a NULL-terminated array of strings SDL returned and frees the array with one SDL_free.
//!
//! @param	items	The array, or nullptr (no SDL call). A non-null pointer is always freed.
//! @return The copies of the entries before the first null; empty if items is nullptr or on failure (SDL_OutOfMemory
//!         was called).
std::vector<std::string> takeStrings(char **items) noexcept;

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

//! The registration of a callable that SDL calls back, identified by a registry key given to SDL as userdata. The
//! primary template is not defined; use the R(Args...) specialization.
//!
//! @tparam	Signature	The signature of the callable without the userdata parameter.
template <typename Signature> class CallbackRegistration;

//! A move-only registration of a std::function in the callback registry. The callable runs on whatever thread SDL calls
//! from. A callable that throws terminates the program. A call may start after unregister() returned; it then finds no
//! callable and does nothing.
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
        key_ = registerCallback(std::move(stored));
    }

    CallbackRegistration(CallbackRegistration const &) = delete;
    CallbackRegistration &operator=(CallbackRegistration const &) = delete;

    //! Moves a registration; the source is left empty.
    //!
    //! @param	other	The source.
    CallbackRegistration(CallbackRegistration &&other) noexcept : key_(std::exchange(other.key_, nullptr))
    {
    }

    //! Unregisters this registration's own callable, then takes over the other one; the source is left empty.
    //!
    //! @param	other	The source.
    //! @return This.
    CallbackRegistration &operator=(CallbackRegistration &&other) noexcept
    {
        if (this != &other)
        {
            unregister();
            key_ = std::exchange(other.key_, nullptr);
        }
        return *this;
    }

    //! Unregisters the callable.
    ~CallbackRegistration()
    {
        unregister();
    }

    //! The key to pass to SDL as userdata.
    //!
    //! @return The key; nullptr if empty or unregistered.
    void *userdata() const noexcept
    {
        return key_;
    }

    //! Whether the registration holds a callable.
    //!
    //! @return userdata() != nullptr.
    explicit operator bool() const noexcept
    {
        return key_ != nullptr;
    }

    //! Unregisters the callable and becomes empty. Never waits. Safe to call from inside the callable.
    void unregister() noexcept
    {
        void *key = std::exchange(key_, nullptr);
        if (key != nullptr)
        {
            unregisterCallback(key);
        }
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
    void *key_ = nullptr; //!< The registry key; nullptr if empty.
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
