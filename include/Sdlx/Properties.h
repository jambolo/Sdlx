// A property set, with ownership and an RAII lock.

#pragma once

#include <SDL3/SDL.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

//! A property set.
//!
//! An owning Properties (made by create() or the adopting constructor) destroys its set; a borrowed one (borrow(),
//! global(), any other class's getProperties()) never does. It works without SDL_Init. After a set is destroyed with
//! its object or by SDL_Quit, functions fail or return defaults while operator bool still reports the ID. IDs are never
//! reused. A set may be used from several threads at once. A pointer read with getPointer() may be freed by another
//! thread at any time.
//!
//! @see SDL_PropertiesID
class Properties
{
  private:
    struct LockState;

  public:
    //! A scoped, recursive lock on a property set.
    //!
    //! The locking thread may lock again and use the set; other threads' calls on the set wait. Destroying the owning
    //! Properties (or the one it moved into) ends the Lock first, since a set must be unlocked before it is destroyed.
    //! A Lock made through a borrowed handle ends only by its own destructor.
    //!
    //! @warning End a Lock on the thread that made it.
    //! @see SDL_LockProperties, SDL_UnlockProperties
    class Lock
    {
      public:
        //! Locks a property set.
        explicit Lock(Properties const &properties) noexcept;

        //! Not allowed: a Lock must not be made from a temporary.
        Lock(Properties &&) = delete;

        //! A Lock cannot be copied.
        Lock(Lock const &) = delete;

        //! A Lock cannot be copy-assigned.
        Lock &operator=(Lock const &) = delete;

        //! A Lock cannot be moved.
        Lock(Lock &&) = delete;

        //! A Lock cannot be move-assigned.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the set if the Lock is still in effect.
        ~Lock();

        //! Tells whether the Lock is in effect.
        explicit operator bool() const noexcept;

      private:
        std::shared_ptr<LockState> state_; // Shared with the Properties; nullptr if the lock failed.
    };

    //! Makes an empty Properties.
    //!
    //! It makes no SDL call.
    Properties() noexcept = default;

    //! Adopts a property set: this object destroys it.
    explicit Properties(SDL_PropertiesID props) noexcept;

    //! Creates a new, owned property set.
    static Properties create() noexcept;

    //! Returns a handle that borrows a property set without owning it.
    static Properties borrow(SDL_PropertiesID props) noexcept;

    //! Returns the global property set as a borrowed Properties.
    static Properties global() noexcept;

    //! A Properties cannot be copied.
    Properties(Properties const &) = delete;

    //! A Properties cannot be copy-assigned.
    Properties &operator=(Properties const &) = delete;

    //! Moves a Properties: the set, ownership and locks; the source is left empty.
    Properties(Properties &&other) noexcept;

    //! Resets this object, then takes over the other one; the source is left empty.
    Properties &operator=(Properties &&other) noexcept;

    //! Destroys the set if owned (see reset()).
    ~Properties();

    //! Gives the set's ID.
    SDL_PropertiesID get() const noexcept;

    //! Tells whether this handle destroys the set.
    bool owns() const noexcept;

    //! Gives up the ID without destroying the set; this object is empty afterwards.
    SDL_PropertiesID release() noexcept;

    //! Ends the locks made through this handle and destroys the set if owned, then adopts a new set.
    void reset(SDL_PropertiesID props = 0) noexcept;

    //! Exchanges two Properties.
    void swap(Properties &other) noexcept;

    //! Exchanges two Properties.
    //!
    //! @param	a	The first.
    //! @param	b	The second.
    friend void swap(Properties &a, Properties &b) noexcept
    {
        a.swap(b);
    }

    //! Tells whether the object holds an ID.
    explicit operator bool() const noexcept;

    //! Sets a pointer property.
    bool setPointer(char const *name, void *value) noexcept;

    //! Sets a pointer property with a cleanup.
    bool setPointer(char const *name, void *value, std::function<void(void *)> cleanup) noexcept;

    //! Sets a string property.
    bool setString(char const *name, char const *value) noexcept;

    //! Sets a number property.
    bool setNumber(char const *name, Sint64 value) noexcept;

    //! Sets a float property.
    bool setFloat(char const *name, float value) noexcept;

    //! Sets a boolean property.
    bool setBoolean(char const *name, bool value) noexcept;

    //! Tells whether a property exists.
    bool has(char const *name) const noexcept;

    //! Gives a property's type.
    SDL_PropertyType getType(char const *name) const noexcept;

    //! Reads a pointer property.
    void *getPointer(char const *name, void *defaultValue = nullptr) const noexcept;

    //! Reads a property as text.
    std::string getString(char const *name, char const *defaultValue = "") const noexcept;

    //! Reads a number property.
    Sint64 getNumber(char const *name, Sint64 defaultValue = 0) const noexcept;

    //! Reads a float property.
    float getFloat(char const *name, float defaultValue = 0.0f) const noexcept;

    //! Reads a boolean property.
    bool getBoolean(char const *name, bool defaultValue = false) const noexcept;

    //! Removes a property.
    bool clear(char const *name) noexcept;

    //! Copies the properties into another set.
    bool copyTo(Properties const &destination) const noexcept;

    //! Lists the names of all properties.
    std::vector<std::string> names() const noexcept;

    //! Locks the set; see Lock.
    //!
    //! @return The Lock.
    //! @see SDL_LockProperties
    [[nodiscard]] Lock lock() const & noexcept
    {
        return Lock(*this);
    }

    //! Not allowed on a temporary.
    Lock lock() const && = delete;

  private:
    // The state shared between a Properties and its Locks.
    struct LockState
    {
        SDL_PropertiesID props = 0; // The locked set; 0 once the owner ended the locks.
        int count = 0;              // Live Locks on the set made through this handle (changed only while locked).
    };

    SDL_PropertiesID props_ = 0;               // The set; 0 if empty.
    bool owns_ = false;                        // True if this handle destroys the set.
    mutable std::shared_ptr<LockState> locks_; // Created by the first Lock; shared with every Lock.
};

} // namespace Sdlx
