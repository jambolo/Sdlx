// A wrapper of an SDL property set, with ownership and an RAII lock.

#pragma once

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

//! An SDL property set.
//!
//! An owning Properties (made by create() or the adopting constructor) destroys its set; a borrowed one (borrow(),
//! global(), every wrapper's getProperties()) never does. It works without SDL_Init. A set destroyed by its SDL object
//! or by SDL_Quit is rejected by SDL, so functions then fail or return defaults while operator bool still reports the
//! ID. IDs are never reused. The class is as thread-safe as SDL: each call takes the set's mutex. A pointer read with
//! getPointer() may be freed by another thread at any time.
class Properties
{
  private:
    struct LockState;

  public:
    //! A scoped, recursive lock on a property set. The locking thread may lock again and use the set; other threads'
    //! calls on the set wait. Destroying the owning Properties (or the one it moved into) ends the Lock first, since
    //! SDL requires unlocking before a destroy. A Lock made through a borrowed handle ends only by its own destructor.
    //!
    //! @warning End a Lock on the thread that made it.
    class Lock
    {
      public:
        //! Locks the set. If the Properties is empty (SDL_InvalidParamError), allocation fails (SDL_OutOfMemory) or SDL
        //! refuses, the Lock is invalid.
        //!
        //! @param	properties	The set to lock; only an lvalue is accepted.
        explicit Lock(Properties const &properties) noexcept;

        //! Not allowed: a Lock must not be made from a temporary.
        Lock(Properties &&) = delete;

        Lock(Lock const &) = delete;
        Lock &operator=(Lock const &) = delete;
        Lock(Lock &&) = delete;
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the set if the Lock is still in effect.
        ~Lock();

        //! Tells whether the Lock is in effect.
        //!
        //! @return true if the set is locked and the Lock was not ended.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; //!< Shared with the Properties; nullptr if the lock failed.
    };

    //! Makes an empty Properties. It makes no SDL call.
    Properties() noexcept = default;

    //! Adopts a property set: this object destroys it.
    //!
    //! @warning Never adopt the global set or a set an SDL object owns (use borrow()). A raw ID is not tracked.
    //!
    //! @param	props	The set, or 0 for an empty Properties.
    explicit Properties(SDL_PropertiesID props) noexcept;

    //! Creates a new, owned property set (SDL_CreateProperties).
    //!
    //! @return The set; empty on failure (the reason stays in SDL_GetError).
    static Properties create() noexcept;

    //! Wraps a property set without owning it.
    //!
    //! @param	props	The set, or 0 for an empty Properties.
    //! @return A borrowed handle.
    static Properties borrow(SDL_PropertiesID props) noexcept;

    //! Wraps SDL's global property set without owning it.
    //!
    //! @return A borrowed handle; empty on failure.
    static Properties global() noexcept;

    Properties(Properties const &) = delete;
    Properties &operator=(Properties const &) = delete;

    //! Moves a Properties: the set, ownership and locks; the source is left empty.
    //!
    //! @param	other	The source.
    Properties(Properties &&other) noexcept;

    //! Resets this object, then takes over the other one; the source is left empty. A self-move changes nothing.
    //!
    //! @param	other	The source.
    //! @return This.
    Properties &operator=(Properties &&other) noexcept;

    //! Destroys the set if owned (see reset()).
    ~Properties();

    //! Gives the set's ID.
    //!
    //! @warning A raw ID from get() is not tracked; do not destroy it while this object owns it.
    //!
    //! @return The ID; 0 if empty.
    SDL_PropertiesID get() const noexcept;

    //! Tells whether this handle destroys the set.
    //!
    //! @return true only for an owning, non-empty handle.
    bool owns() const noexcept;

    //! Gives up the ID without destroying the set; this object is empty afterwards.
    //!
    //! @warning The raw ID is not tracked; the caller becomes responsible for it.
    //!
    //! @return The ID; 0 if empty.
    SDL_PropertiesID release() noexcept;

    //! Ends the locks made through this handle and destroys the set if owned, then adopts a new set.
    //!
    //! @warning Never adopt the global set or a set an SDL object owns (use borrow()). A raw ID is not tracked.
    //!
    //! @param	props	The set to adopt (owning), or 0 to become empty.
    void reset(SDL_PropertiesID props = 0) noexcept;

    //! Exchanges two Properties.
    //!
    //! @param	other	The Properties to exchange with.
    void swap(Properties &other) noexcept;

    //! Exchanges two Properties.
    //!
    //! @param	a	The first.
    //! @param	b	The second.
    friend void swap(Properties &a, Properties &b) noexcept
    {
        a.swap(b);
    }

    //! Tells whether the object holds an ID. A set SDL already destroyed still counts.
    //!
    //! @return true if get() != 0.
    explicit operator bool() const noexcept;

    //! Sets a pointer property (SDL_SetPointerProperty). A NULL value clears the property.
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The pointer.
    //! @return true on success.
    bool setPointer(char const *name, void *value) noexcept;

    //! Sets a pointer property with a cleanup. The cleanup runs once with the value, on the thread that replaces or
    //! clears the property or destroys the set (reset, an SDL object's destroy, SDL_Quit's final sweep), or during this
    //! call if it fails or value is NULL. It is not run if the record for it cannot be allocated: then the callable is
    //! destroyed uncalled. copyTo() skips properties with a cleanup.
    //!
    //! @warning The cleanup must make no SDL call (it may run inside SDL_Quit) and must not destroy the last share of
    //!          an Sdlx object. A throwing callable terminates the program.
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The pointer.
    //! @param	cleanup	The cleanup; if empty this behaves as the overload without cleanup.
    //! @return true on success.
    bool setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept;

    //! Sets a string property; the string is copied (SDL_SetStringProperty). A NULL value clears the property.
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The string.
    //! @return true on success.
    bool setString(char const *name, char const *value) noexcept;

    //! Sets a number property (SDL_SetNumberProperty).
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The number.
    //! @return true on success.
    bool setNumber(char const *name, Sint64 value) noexcept;

    //! Sets a float property (SDL_SetFloatProperty).
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The number.
    //! @return true on success.
    bool setFloat(char const *name, float value) noexcept;

    //! Sets a boolean property (SDL_SetBooleanProperty).
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @param	value	The value.
    //! @return true on success.
    bool setBoolean(char const *name, bool value) noexcept;

    //! Tells whether a property exists (SDL_HasProperty). It sets no error.
    //!
    //! @param	name	The name.
    //! @return true if it exists; false if not, or if this is empty or name is NULL.
    bool has(char const *name) const noexcept;

    //! Gives a property's type (SDL_GetPropertyType). It sets no error.
    //!
    //! @param	name	The name.
    //! @return The type; SDL_PROPERTY_TYPE_INVALID if missing, if this is empty or name is NULL.
    SDL_PropertyType getType(char const *name) const noexcept;

    //! Reads a pointer property (SDL_GetPointerProperty).
    //!
    //! @param	name			The name.
    //! @param	defaultValue	The value to return if the property is missing or not a pointer.
    //! @return The pointer, or defaultValue.
    void *getPointer(char const *name, void *defaultValue = nullptr) const noexcept;

    //! Reads a property as text. A string or boolean property is copied from SDL. A number is written in decimal and a
    //! float with "%f" (for example "1.500000"); SDL_GetStringProperty is never called for those because SDL caches
    //! their text in a way that breaks SDL_CopyProperties.
    //!
    //! @param	name			The name.
    //! @param	defaultValue	The text to return if the property is missing or of another type; NULL means "".
    //! @return The text, or defaultValue; empty on allocation failure (SDL_OutOfMemory was called).
    std::string getString(char const *name, char const *defaultValue = "") const noexcept;

    //! Reads a number property (SDL_GetNumberProperty).
    //!
    //! @param	name			The name.
    //! @param	defaultValue	The value to return if the property is missing.
    //! @return The number, or defaultValue.
    Sint64 getNumber(char const *name, Sint64 defaultValue = 0) const noexcept;

    //! Reads a float property (SDL_GetFloatProperty).
    //!
    //! @param	name			The name.
    //! @param	defaultValue	The value to return if the property is missing.
    //! @return The number, or defaultValue.
    float getFloat(char const *name, float defaultValue = 0.0f) const noexcept;

    //! Reads a boolean property (SDL_GetBooleanProperty).
    //!
    //! @param	name			The name.
    //! @param	defaultValue	The value to return if the property is missing.
    //! @return The value, or defaultValue.
    bool getBoolean(char const *name, bool defaultValue = false) const noexcept;

    //! Removes a property (SDL_ClearProperty). Removing a missing property succeeds.
    //!
    //! @param	name	The name; NULL or empty fails.
    //! @return true on success.
    bool clear(char const *name) noexcept;

    //! Copies the properties into another set (SDL_CopyProperties). Properties with a cleanup are skipped. Copying a
    //! set onto itself does nothing and succeeds.
    //!
    //! @param	destination	The destination set.
    //! @return true on success.
    bool copyTo(Properties const &destination) const noexcept;

    //! Lists the names of all properties, including those SDL and Sdlx set (`Sdlx.lifetime.*`), which must not be
    //! changed. The order is unspecified.
    //!
    //! @return The names; empty if this is empty or on failure.
    std::vector<std::string> names() const noexcept;

    //! Locks the set; see Lock.
    //!
    //! @return The Lock.
    [[nodiscard]] Lock lock() const & noexcept
    {
        return Lock(*this);
    }

    //! Not allowed on a temporary.
    Lock lock() const && = delete;

  private:
    //! The state shared between a Properties and its Locks.
    struct LockState
    {
        SDL_PropertiesID props = 0; //!< The locked set; 0 once the owner ended the locks.
        int count = 0;              //!< Live Locks on the set made through this handle (changed only while locked).
    };

    SDL_PropertiesID props_ = 0;               //!< The set; 0 if empty.
    bool owns_ = false;                        //!< True if this handle destroys the set.
    mutable std::shared_ptr<LockState> locks_; //!< Created by the first Lock; shared with every Lock.
};

} // namespace Sdlx
