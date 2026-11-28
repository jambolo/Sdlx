// The lifetime kernel: internal building blocks the wrappers use to learn whether the SDL object they wrap still
// exists.
//
// This header is private: it is not installed, and no public header includes it. A public header names the kernel
// types it stores only through forward declarations (std::shared_ptr<detail::ObjectState>,
// std::shared_ptr<detail::SubsystemHoldState>, std::shared_ptr<detail::SharedBlock<T>>), so any function that uses
// them is defined in a source file.

#pragma once

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <utility>
#include <vector>

namespace Sdlx::detail
{

//! The name of the global property that holds the session marker.
inline constexpr char SESSION_PROPERTY[] = "Sdlx.lifetime.session";

//! The name of the property, on an SDL object's properties, that holds the object's state block.
inline constexpr char STATE_PROPERTY[] = "Sdlx.lifetime.state";

//! Returns the number of the current SDL session, installing the session marker in the global properties if needed.
//! The number changes exactly when SDL_Quit destroys the global properties. It also releases deferred references (see
//! runDeferredReleases).
//!
//! @return The session number, or 0 on failure (call SDL_GetError for the reason).
std::uint64_t currentSession() noexcept;

//! Tells whether a session number is the current one. It makes no SDL call.
//!
//! @param	session		The session number to test.
//! @return true if session is nonzero and equals the current session number.
bool isCurrentSession(std::uint64_t session) noexcept;

//! Releases every reference that properties cleanups handed over since the last call. It runs outside any lock, and
//! may be called again from a destructor it triggers.
void runDeferredReleases() noexcept;

//! The state block of one SDL object: whether the object still exists, values attached to it, and steps to run
//! before it is destroyed.
//
//! A block is created by getObjectState and shared through std::shared_ptr by the object's properties and by callers.
//! It is not copyable and not movable. All members are safe to call from several threads.
//!
//! @warning    "Check alive, then use" is not atomic: the object may be destroyed on another thread between the check
//!             and the use.
class ObjectState : public std::enable_shared_from_this<ObjectState>
{
  public:
    //! Not copyable.
    ObjectState(ObjectState const &) = delete;
    //! Not copy-assignable.
    ObjectState &operator=(ObjectState const &) = delete;
    //! Not movable.
    ObjectState(ObjectState &&) = delete;
    //! Not move-assignable.
    ObjectState &operator=(ObjectState &&) = delete;

    //! Tells whether the object still exists: its properties are not destroyed and the session is current.
    //!
    //! @return true if the object is alive.
    bool alive() const noexcept;

    //! Tells whether the object's properties were destroyed while the block's session was still current.
    //!
    //! @return true once SDL (or the object's owner) destroyed the object; false while the properties exist and when
    //!         they were destroyed only by the final properties sweep of SDL_Quit.
    bool wasDestroyed() const noexcept;

    //! Returns the session the block was created in.
    //!
    //! @return The session number.
    std::uint64_t session() const noexcept;

    //! Attaches a value to the block.
    //!
    //! @param	key		The address that identifies the value.
    //! @param	value	The value to store.
    //! @return The value that was replaced, or nullptr if there was none or on failure (nothing is stored).
    std::shared_ptr<void> attach(void const *key, std::shared_ptr<void> value) noexcept;

    //! Returns an attached value.
    //!
    //! @param	key		The address that identifies the value.
    //! @return The value, or nullptr if none is attached.
    std::shared_ptr<void> attached(void const *key) const noexcept;

    //! Removes an attached value.
    //!
    //! @param	key		The address that identifies the value.
    //! @return The removed value, or nullptr if none was attached.
    std::shared_ptr<void> detach(void const *key) noexcept;

    //! Adds a step to run, when runPreDestroySteps is called, before the object is destroyed.
    //!
    //! @param	step	The step. It must not be empty.
    //! @return A nonzero ID, unique within the block, or 0 if step is empty or on failure.
    std::uint64_t addPreDestroyStep(std::function<void()> step) noexcept;

    //! Removes a step without running it.
    //!
    //! @param	id	The ID addPreDestroyStep returned.
    //! @return true if the step existed.
    bool removePreDestroyStep(std::uint64_t id) noexcept;

    //! Removes every step. If the object is alive, runs each once, the most recently added first, outside the lock.
    //! If it is not alive, the steps are discarded unrun.
    void runPreDestroySteps() noexcept;

  private:
    //! Creates a block for a session.
    //!
    //! @param	session		The session number.
    explicit ObjectState(std::uint64_t session) noexcept : session_(session)
    {
    }

    //! Properties cleanup for the holder installed under STATE_PROPERTY.
    //!
    //! @param	userdata	Unused.
    //! @param	value		The holder.
    static void SDLCALL releaseHolder(void *userdata, void *value);

    friend std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept;

    std::atomic<bool> alive_{true};                                      //!< False once the properties are destroyed.
    std::atomic<bool> destroyed_{false};                                 //!< True if destroyed in a current session.
    std::uint64_t session_;                                              //!< The session the block was created in.
    mutable std::mutex mutex_;                                           //!< Guards attached_, steps_, nextStepId_.
    std::map<void const *, std::shared_ptr<void>> attached_;             //!< Attached values by key.
    std::vector<std::pair<std::uint64_t, std::function<void()>>> steps_; //!< Pre-destroy steps, oldest first.
    std::uint64_t nextStepId_ = 1;                                       //!< The ID of the next step.
    bool registered_ = false; //!< True while the block is in the pending registry (guarded by mutex_).
};

//! Returns the state block of an SDL object, creating and installing it on first use.
//!
//! @param	props	The object's properties.
//! @return The block, or nullptr on failure (call SDL_GetError for the reason).
std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept;

//! Runs the pre-destroy steps of every block that has pending steps.
//
//! A block registers when addPreDestroyStep adds a step while the block has no pending steps; registration ends when
//! its steps are taken by runPreDestroySteps or by this function. Each registered block gets exactly one
//! runPreDestroySteps call, newest-registered block first: a live block of the current session runs its steps newest
//! first, a dead or stale block discards them unrun. It is a single pass: steps added during the call (by a step or
//! another thread) may stay pending. The registry holds no strong reference to any block. The function makes no SDL
//! call of its own and works with no subsystem initialized.
void runPendingPreDestroySteps() noexcept;

//! The shared state of a SubsystemHold; defined in Lifetime.cpp.
struct SubsystemHoldState;

//! Returns the subsystem flags a hold's shared state keeps up.
//!
//! @param	state	The shared state, or nullptr.
//! @return The flags, or 0 if state is nullptr or stale.
SDL_InitFlags heldFlags(std::shared_ptr<SubsystemHoldState> const &state) noexcept;

//! A share of Sdlx's single hold on a set of SDL subsystems.
//
//! Sdlx makes one SDL_InitSubSystem call per subsystem flag per session, and every SubsystemHold that names the flag
//! shares it. A subsystem therefore stays up until the last hold on it goes, or until SDL_Quit. A hold made before
//! SDL_Quit is stale: it reads as empty and quits nothing when it goes. Copies share the same holds.
//!
//! A wrapper stores its hold as the bare std::shared_ptr<SubsystemHoldState>, which its public header can name with a
//! forward declaration: an rvalue SubsystemHold converts to it, and the explicit constructor turns it back. Its
//! operator bool tells only whether the pointer is set, so test a stored hold with heldFlags, which sees staleness.
class SubsystemHold
{
  public:
    //! Makes an empty hold. It makes no SDL call.
    SubsystemHold() noexcept = default;

    //! Takes over the shared state of a hold, as a wrapper stores it.
    //!
    //! @param	state	The shared state, or nullptr for an empty hold.
    explicit SubsystemHold(std::shared_ptr<SubsystemHoldState> state) noexcept : state_(std::move(state))
    {
    }

    //! Hands the shared state over, for a wrapper to store; the hold is left empty.
    //!
    //! @return The shared state, or nullptr if the hold was empty.
    operator std::shared_ptr<SubsystemHoldState>() && noexcept
    {
        return std::move(state_);
    }

    //! Takes a share of each subsystem in flags, initializing those no hold of the current session has initialized.
    //! If any subsystem fails to initialize the hold is empty, what this call initialized is quit again, and the
    //! reason stays in SDL_GetError.
    //!
    //! @param	flags	The subsystem flags (AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA). 0 gives
    //! an
    //!                 empty hold; any other bit gives an empty hold and an invalid-parameter error.
    explicit SubsystemHold(SDL_InitFlags flags) noexcept;

    //! Copies a hold; both share the same subsystems.
    //!
    //! @param	other	The hold to copy.
    SubsystemHold(SubsystemHold const &other) noexcept = default;

    //! Moves a hold; the source is left empty.
    //!
    //! @param	other	The hold to move from.
    SubsystemHold(SubsystemHold &&other) noexcept = default;

    //! Copy-assigns a hold.
    //!
    //! @param	other	The hold to copy.
    //! @return *this.
    SubsystemHold &operator=(SubsystemHold const &other) noexcept = default;

    //! Move-assigns a hold; the source is left empty.
    //!
    //! @param	other	The hold to move from.
    //! @return *this.
    SubsystemHold &operator=(SubsystemHold &&other) noexcept = default;

    //! Lets go of the shares the hold took.
    ~SubsystemHold() = default;

    //! Returns the subsystem flags the hold keeps up.
    //!
    //! @return The flags, or 0 if the hold is empty or stale.
    SDL_InitFlags flags() const noexcept;

    //! Tells whether the hold keeps any subsystem up.
    //!
    //! @return true if flags() is not 0.
    explicit operator bool() const noexcept;

    //! Lets go of the shares and leaves the hold empty.
    void reset() noexcept;

    //! Exchanges two holds.
    //!
    //! @param	other	The hold to exchange with.
    void swap(SubsystemHold &other) noexcept;

  private:
    std::shared_ptr<SubsystemHoldState> state_; //!< The shared state, null if empty.
};

//! The state that every copy of a Shared shares: the object, how to destroy it, and its session. The last
//! std::shared_ptr to the block destroys it, and with it the object, unless the object was released or the session
//! changed (SDL already freed it).
//!
//! @tparam	T	The SDL object type.
template <typename T> struct SharedBlock
{
    //! The function that destroys an object.
    using Destroy = void(SDLCALL *)(T *);

    //! Makes a block for an object.
    //!
    //! @param	object		The object; not nullptr.
    //! @param	destroy		The function that destroys the object.
    //! @param	session		The session the object was adopted in.
    SharedBlock(T *object, Destroy destroy, std::uint64_t session) noexcept
        : object(object), destroy(destroy), session(session)
    {
    }

    //! Not copyable.
    SharedBlock(SharedBlock const &) = delete;
    //! Not copy-assignable.
    SharedBlock &operator=(SharedBlock const &) = delete;

    //! Destroys the object unless it was released or the session changed.
    ~SharedBlock()
    {
        if (!released.load(std::memory_order_acquire) && isCurrentSession(session))
        {
            destroy(object);
        }
    }

    T *const object;                   //!< The object.
    Destroy const destroy;             //!< Destroys the object.
    std::uint64_t const session;       //!< The session the object was adopted in.
    std::atomic<bool> released{false}; //!< True once release disowned the object.
};

//! Returns the object of a share, as a wrapper stores it.
//!
//! @param	block	The shared block, or nullptr.
//! @return The object, or nullptr if block is nullptr or the session changed.
template <typename T> T *sharedGet(std::shared_ptr<SharedBlock<T>> const &block) noexcept
{
    return block != nullptr && isCurrentSession(block->session) ? block->object : nullptr;
}

//! Disowns the object of a share for every copy: no copy will destroy it. The pointer is reset.
//!
//! @param	block	The shared block, or nullptr.
//! @return The object, or nullptr if block was nullptr or the session changed.
template <typename T> T *sharedRelease(std::shared_ptr<SharedBlock<T>> &block) noexcept
{
    T *object = nullptr;
    if (block != nullptr && isCurrentSession(block->session))
    {
        block->released.store(true, std::memory_order_release);
        object = block->object;
    }
    block.reset();
    return object;
}

//! Shares ownership of an SDL object that has no SDL reference count.
//
//! The object is destroyed when the last copy goes, but not after SDL_Quit (SDL already freed it). Copies may be made
//! and dropped on several threads. A copy made before SDL_Quit reads as empty afterwards.
//!
//! A wrapper stores its share as the bare std::shared_ptr<SharedBlock<T>>, which its public header can name with a
//! forward declaration: an rvalue Shared converts to it, the explicit constructor turns it back, and sharedGet and
//! sharedRelease work on it directly.
//!
//! @tparam	T	The SDL object type.
template <typename T> class Shared
{
  public:
    //! The function that destroys an object.
    using Destroy = typename SharedBlock<T>::Destroy;

    //! Makes an empty share.
    Shared() noexcept = default;

    //! Takes ownership of an object. If object is nullptr the share is empty and destroy is not called. If the session
    //! cannot be determined or memory runs out, destroy is called on the object and the share is empty.
    //!
    //! @param	object		The object, or nullptr.
    //! @param	destroy		The function that destroys the object.
    Shared(T *object, Destroy destroy) noexcept
    {
        if (object == nullptr)
        {
            return;
        }
        std::uint64_t const session = currentSession();
        if (session == 0)
        {
            destroy(object);
            return;
        }
        try
        {
            block_ = std::make_shared<SharedBlock<T>>(object, destroy, session);
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            destroy(object);
        }
    }

    //! Takes over the shared block of a share, as a wrapper stores it.
    //!
    //! @param	block	The shared block, or nullptr for an empty share.
    explicit Shared(std::shared_ptr<SharedBlock<T>> block) noexcept : block_(std::move(block))
    {
    }

    //! Hands the shared block over, for a wrapper to store; the share is left empty.
    //!
    //! @return The shared block, or nullptr if the share was empty.
    operator std::shared_ptr<SharedBlock<T>>() && noexcept
    {
        return std::move(block_);
    }

    //! Returns the object.
    //!
    //! @return The object, or nullptr if the share is empty or the session changed.
    T *get() const noexcept
    {
        return sharedGet(block_);
    }

    //! Tells whether the share holds a live object.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Disowns the object for every copy: no copy will destroy it. This share becomes empty.
    //!
    //! @return The object, or nullptr if the share was empty or the session changed.
    T *release() noexcept
    {
        return sharedRelease(block_);
    }

    //! Lets go of this copy; the share is empty afterwards.
    void reset() noexcept
    {
        block_.reset();
    }

    //! Exchanges two shares.
    //!
    //! @param	other	The share to exchange with.
    void swap(Shared &other) noexcept
    {
        block_.swap(other.block_);
    }

    //! Returns the number of copies sharing the object.
    //!
    //! @return The count, 0 if empty.
    long useCount() const noexcept
    {
        return block_.use_count();
    }

  private:
    std::shared_ptr<SharedBlock<T>> block_; //!< The shared block, null if empty.
};

} // namespace Sdlx::detail
