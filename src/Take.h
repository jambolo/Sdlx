// Helpers that take memory SDL returned: they copy it into standard containers and free the original.
//
// This header is private: it is not installed, and no public header includes it.

#pragma once

#include <Sdlx/Memory.h>

#include <SDL3/SDL.h>

#include <cstddef>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <vector>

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

} // namespace Sdlx::detail
