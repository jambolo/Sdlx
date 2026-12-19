// A property set, with ownership and an RAII lock.

#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

//! A set of named values.
//!
//! A property set holds values of five types (pointer, string, number, float and boolean) under string names. Windows,
//! renderers, displays and other objects each have one, with information about the object and settings that change
//! it, under the SDL_PROP_* names; their getProperties functions return it. Some constructors, such as those of Window
//! and Renderer, take a set of options: make one with create and fill it with the set functions. A program can also
//! keep its own data in a set.
//!
//! A Properties is move-only. One made by create, or by the constructor from an ID, owns its set and destroys it when
//! it is destroyed. One made by borrow or global, or returned by another class's getProperties, uses a set that
//! something else owns, and never destroys it. Property sets need no subsystem to be initialized.
//!
//! A default-constructed or moved-from Properties is empty: get returns 0. A set can be destroyed while a Properties
//! still refers to it, with the object it belongs to or by SDL_Quit. The Properties then still tests true and get
//! still returns the ID, but its functions fail or return their defaults. IDs are never reused.
//!
//! A set may be used from several threads at once, and a Lock makes a series of calls on it act as one. A pointer read
//! with getPointer may be freed by another thread at any time; hold a Lock while using it if another thread may
//! replace or clear the property.
//!
//! Functions that return bool report failure with false; call SDL_GetError for the reason. The functions that read a
//! property return the default value when the property is missing.
//!
//! @warning Do not call SDL_DestroyProperties on the ID that get returns while a Properties owns the set.
//! @see SDL_PropertiesID
class Properties {
  public:
    //! The type of a property value.
    //!
    //! @see SDL_PropertyType
    enum class Type : std::underlying_type_t<SDL_PropertyType> {
        //! No property.
        INVALID = SDL_PROPERTY_TYPE_INVALID,
        //! A pointer.
        POINTER = SDL_PROPERTY_TYPE_POINTER,
        //! A string.
        STRING = SDL_PROPERTY_TYPE_STRING,
        //! A 64-bit integer.
        NUMBER = SDL_PROPERTY_TYPE_NUMBER,
        //! A floating-point number.
        FLOAT = SDL_PROPERTY_TYPE_FLOAT,
        //! A boolean.
        BOOLEAN = SDL_PROPERTY_TYPE_BOOLEAN,
    };

  private:
    struct LockState;

  public:
    //! A scoped lock on a property set.
    //!
    //! While a Lock exists, other threads' calls on the set wait. Use it to make a series of calls act as one, or to
    //! keep a pointer read with getPointer from being freed while it is used:
    //!
    //! @code{.cpp}
    //! {
    //!     Properties::Lock lock(props);
    //!     auto *player = static_cast<Player *>(props.getPointer("game.player"));
    //!     if (player != nullptr)
    //!     {
    //!         player->score += 10; // no other thread can replace or clear the property now
    //!     }
    //! } // unlocked here
    //! @endcode
    //!
    //! The lock is recursive: the thread that holds a Lock may make more Locks on the set and call the set's functions.
    //! If locking fails, the Lock tests false and locks nothing; call SDL_GetError for the reason.
    //! A Lock can't be copied or moved.
    //!
    //! A set must be unlocked before it is destroyed. When the Properties that owns the set is destroyed or reset, the
    //! Locks made through it end before the set is destroyed, and test false from then on. The Locks follow the set
    //! when the Properties is moved. A Lock made through a Properties that does not own the set ends only when the
    //! Lock itself is destroyed, so end it before the set's owner destroys the set.
    //!
    //! @warning End a Lock on the thread that made it, and destroy or reset the Properties that owns the set on the
    //!          thread that holds its Locks.
    //! @note Keep the Lock in a named variable. A temporary Lock ends at the end of its statement.
    //! @see SDL_LockProperties, SDL_UnlockProperties
    class Lock {
      public:
        //! Locks a property set.
        //!
        //! @see SDL_LockProperties
        explicit Lock(Properties const &properties) noexcept;

        Lock(Properties &&) = delete;

        Lock(Lock const &) = delete;

        //! Not allowed: a Lock is not copied.
        Lock &operator=(Lock const &) = delete;

        Lock(Lock &&) = delete;

        //! Not allowed: a Lock is not moved.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the set.
        //!
        //! @see SDL_UnlockProperties
        ~Lock();

        //! Tests whether the Lock is in effect.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; // Shared with the Properties; nullptr if the lock failed.
    };

    Properties() noexcept = default;

    //! Takes ownership of a property set.
    explicit Properties(SDL_PropertiesID props) noexcept;

    //! Creates a new property set.
    //!
    //! @see SDL_CreateProperties
    static Properties create() noexcept;

    //! Makes a Properties that uses a property set without owning it.
    static Properties borrow(SDL_PropertiesID props) noexcept;

    //! Returns the global property set.
    //!
    //! @see SDL_GetGlobalProperties
    static Properties global() noexcept;

    Properties(Properties const &) = delete;

    //! Not allowed: a Properties cannot be copied.
    Properties &operator=(Properties const &) = delete;

    //! Moves the set from another Properties.
    Properties(Properties &&other) noexcept;

    //! Resets this Properties and takes the set of another.
    Properties &operator=(Properties &&other) noexcept;

    //! Destroys the Properties.
    //!
    //! @see SDL_DestroyProperties
    ~Properties();

    //! Returns the ID of the set.
    SDL_PropertiesID get() const noexcept;

    //! Tests whether this Properties destroys its set.
    bool owns() const noexcept;

    //! Gives up the set without destroying it.
    SDL_PropertiesID release() noexcept;

    //! Destroys the set if owned, and takes ownership of another.
    //!
    //! @see SDL_DestroyProperties
    void reset(SDL_PropertiesID props = 0) noexcept;

    //! Exchanges two Properties.
    void swap(Properties &other) noexcept;

    //! Exchanges two Properties.
    //!
    //! Their sets, ownership and Locks are exchanged, as with a.swap(b).
    //!
    //! @param a The first
    //! @param b The second
    friend void swap(Properties &a, Properties &b) noexcept { a.swap(b); }

    //! Tests whether the Properties refers to a set.
    explicit operator bool() const noexcept;

    //! Sets a pointer property.
    //!
    //! @see SDL_SetPointerProperty
    bool setPointer(char const *name, void *value) noexcept;

    //! Sets a pointer property with a cleanup.
    //!
    //! @see SDL_SetPointerPropertyWithCleanup
    bool setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept;

    //! Sets a string property.
    //!
    //! @see SDL_SetStringProperty
    bool setString(char const *name, char const *value) noexcept;

    //! Sets a number property.
    //!
    //! @see SDL_SetNumberProperty
    bool setNumber(char const *name, std::int64_t value) noexcept;

    //! Sets a float property.
    //!
    //! @see SDL_SetFloatProperty
    bool setFloat(char const *name, float value) noexcept;

    //! Sets a boolean property.
    //!
    //! @see SDL_SetBooleanProperty
    bool setBoolean(char const *name, bool value) noexcept;

    //! Tests whether a property exists.
    //!
    //! @see SDL_HasProperty
    bool has(char const *name) const noexcept;

    //! Returns the type of a property.
    //!
    //! @see SDL_GetPropertyType
    Type getType(char const *name) const noexcept;

    //! Returns the value of a pointer property.
    //!
    //! @see SDL_GetPointerProperty
    void *getPointer(char const *name, void *defaultValue = nullptr) const noexcept;

    //! Returns the value of a property as text.
    //!
    //! @see SDL_GetStringProperty
    std::string getString(char const *name, char const *defaultValue = "") const noexcept;

    //! Returns the value of a number property.
    //!
    //! @see SDL_GetNumberProperty
    std::int64_t getNumber(char const *name, std::int64_t defaultValue = 0) const noexcept;

    //! Returns the value of a float property.
    //!
    //! @see SDL_GetFloatProperty
    float getFloat(char const *name, float defaultValue = 0.0f) const noexcept;

    //! Returns the value of a boolean property.
    //!
    //! @see SDL_GetBooleanProperty
    bool getBoolean(char const *name, bool defaultValue = false) const noexcept;

    //! Removes a property.
    //!
    //! @see SDL_ClearProperty
    bool clear(char const *name) noexcept;

    //! Copies the properties into another set.
    //!
    //! @see SDL_CopyProperties
    bool copyTo(Properties const &destination) const noexcept;

    //! Returns the names of all the properties in the set.
    //!
    //! @see SDL_EnumerateProperties
    std::vector<std::string> names() const noexcept;

    //! Locks the set.
    //!
    //! It is the same as making a Lock on this Properties (see Lock), and the result must be kept in a named variable
    //! for the set to stay locked.
    //!
    //! @return The Lock, which tests false if locking failed.
    //! @see SDL_LockProperties
    [[nodiscard]] Lock lock() const & noexcept { return Lock(*this); }

    //! Not allowed: a Lock must not be made from a temporary.
    Lock lock() const && = delete;

  private:
    // The state shared between a Properties and its Locks.
    struct LockState {
        SDL_PropertiesID props = 0; // The locked set; 0 once the owner ended the locks.
        int count = 0;              // Live Locks on the set made through this handle (changed only while locked).
    };

    SDL_PropertiesID props_ = 0;               // The set; 0 if empty.
    bool owns_ = false;                        // True if this handle destroys the set.
    mutable std::shared_ptr<LockState> locks_; // Created by the first Lock; shared with every Lock.
};

} // namespace Sdlx
