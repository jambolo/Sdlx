#include "Lifetime.h"

#include <array>
#include <cstddef>
#include <new>
#include <string>

namespace Sdlx::detail
{

namespace
{
// A heap node that is the value of STATE_PROPERTY; cleanups hand it over through the deferred stack.
struct StateHolder
{
    std::shared_ptr<ObjectState> state;
    StateHolder *next = nullptr;
};

// The session number. Constant-initialized and trivially destructible, so it is never destroyed.
std::atomic<std::uint64_t> g_session{1};

// Holders whose properties were destroyed, waiting to be deleted outside SDL's cleanup.
std::atomic<StateHolder *> g_deferred{nullptr};

// Session cleanup: SDL_Quit destroyed the global properties. Makes no SDL call.
void SDLCALL releaseSession(void *, void *)
{
    g_session.fetch_add(1);
}
} // namespace

std::uint64_t currentSession() noexcept
{
    runDeferredReleases();
    SDL_PropertiesID global = SDL_GetGlobalProperties();
    if (global == 0)
    {
        return 0;
    }
    if (!SDL_LockProperties(global))
    {
        return 0;
    }
    if (SDL_GetPointerProperty(global, SESSION_PROPERTY, nullptr) == nullptr)
    {
        if (!SDL_SetPointerPropertyWithCleanup(global, SESSION_PROPERTY, &g_session, releaseSession, nullptr))
        {
            SDL_UnlockProperties(global);
            return 0;
        }
    }
    std::uint64_t session = g_session.load();
    SDL_UnlockProperties(global);
    return session;
}

bool isCurrentSession(std::uint64_t session) noexcept
{
    return session != 0 && session == g_session.load();
}

void runDeferredReleases() noexcept
{
    for (StateHolder *head = g_deferred.exchange(nullptr); head != nullptr; head = g_deferred.exchange(nullptr))
    {
        while (head != nullptr)
        {
            StateHolder *next = head->next;
            delete head;
            head = next;
        }
    }
}

bool ObjectState::alive() const noexcept
{
    return alive_.load() && isCurrentSession(session_);
}

std::uint64_t ObjectState::session() const noexcept
{
    return session_;
}

std::shared_ptr<void> ObjectState::attach(void const *key, std::shared_ptr<void> value) noexcept
{
    std::shared_ptr<void> old;
    try
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = attached_.find(key);
        if (it != attached_.end())
        {
            old = std::move(it->second);
            it->second = std::move(value);
        }
        else
        {
            attached_.emplace(key, std::move(value));
        }
    }
    catch (...)
    {
        SDL_OutOfMemory();
        return nullptr;
    }
    return old;
}

std::shared_ptr<void> ObjectState::attached(void const *key) const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = attached_.find(key);
    return it != attached_.end() ? it->second : nullptr;
}

std::shared_ptr<void> ObjectState::detach(void const *key) noexcept
{
    std::shared_ptr<void> old;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = attached_.find(key);
        if (it != attached_.end())
        {
            old = std::move(it->second);
            attached_.erase(it);
        }
    }
    return old;
}

std::uint64_t ObjectState::addPreDestroyStep(std::function<void()> step) noexcept
{
    if (!step)
    {
        return 0;
    }
    try
    {
        std::lock_guard<std::mutex> lock(mutex_);
        std::uint64_t id = nextStepId_;
        steps_.emplace_back(id, std::move(step));
        ++nextStepId_;
        return id;
    }
    catch (...)
    {
        SDL_OutOfMemory();
        return 0;
    }
}

bool ObjectState::removePreDestroyStep(std::uint64_t id) noexcept
{
    std::function<void()> removed;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto it = steps_.begin(); it != steps_.end(); ++it)
        {
            if (it->first == id)
            {
                removed = std::move(it->second);
                steps_.erase(it);
                found = true;
                break;
            }
        }
    }
    return found;
}

void ObjectState::runPreDestroySteps() noexcept
{
    std::vector<std::pair<std::uint64_t, std::function<void()>>> steps;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        steps = std::move(steps_);
        steps_.clear();
    }
    if (!alive())
    {
        return;
    }
    for (auto it = steps.rbegin(); it != steps.rend(); ++it)
    {
        try
        {
            it->second();
        }
        catch (...)
        {
        }
    }
}

// Runs inside SDL's properties destruction: only atomic writes and plain C++, no SDL call, no delete.
void SDLCALL ObjectState::releaseHolder(void *, void *value)
{
    auto *holder = static_cast<StateHolder *>(value);
    if (holder == nullptr)
    {
        return;
    }
    holder->state->alive_.store(false);
    holder->next = g_deferred.load();
    while (!g_deferred.compare_exchange_weak(holder->next, holder))
    {
    }
}

std::shared_ptr<ObjectState> getObjectState(SDL_PropertiesID props) noexcept
{
    runDeferredReleases();
    std::uint64_t session = currentSession();
    if (session == 0)
    {
        return nullptr;
    }
    if (!SDL_LockProperties(props))
    {
        return nullptr;
    }
    std::shared_ptr<ObjectState> result;
    auto *existing = static_cast<StateHolder *>(SDL_GetPointerProperty(props, STATE_PROPERTY, nullptr));
    if (existing != nullptr)
    {
        result = existing->state;
    }
    else
    {
        auto *holder = new (std::nothrow) StateHolder;
        if (holder == nullptr)
        {
            SDL_OutOfMemory();
        }
        else
        {
            try
            {
                holder->state = std::shared_ptr<ObjectState>(new ObjectState(session));
            }
            catch (std::bad_alloc const &)
            {
                delete holder;
                holder = nullptr;
                SDL_OutOfMemory();
            }
            if (holder != nullptr)
            {
                result = holder->state;
                if (!SDL_SetPointerPropertyWithCleanup(props, STATE_PROPERTY, holder, ObjectState::releaseHolder,
                                                       nullptr))
                {
                    // SDL already ran the cleanup on the holder; do not touch it.
                    result = nullptr;
                }
            }
        }
    }
    SDL_UnlockProperties(props);
    return result;
}

namespace
{
// The eight subsystem flags, in table order.
constexpr std::array<SDL_InitFlags, 8> SUBSYSTEM_FLAGS = {SDL_INIT_AUDIO,  SDL_INIT_VIDEO,   SDL_INIT_JOYSTICK,
                                                           SDL_INIT_HAPTIC, SDL_INIT_GAMEPAD, SDL_INIT_EVENTS,
                                                           SDL_INIT_SENSOR, SDL_INIT_CAMERA};

// Every SDL_InitSubSystem/SDL_QuitSubSystem the kernel makes holds this mutex. Never destroyed.
std::recursive_mutex &subsystemMutex()
{
    static auto &s_mutex = *new std::recursive_mutex;
    return s_mutex;
}

// Sdlx's single hold on one subsystem flag in one session.
struct FlagBlock
{
    FlagBlock(SDL_InitFlags f, std::uint64_t s) noexcept : flag(f), session(s)
    {
    }
    FlagBlock(FlagBlock const &) = delete;
    FlagBlock &operator=(FlagBlock const &) = delete;

    ~FlagBlock()
    {
        std::lock_guard<std::recursive_mutex> lock(subsystemMutex());
        if (isCurrentSession(session))
        {
            SDL_QuitSubSystem(flag);
        }
    }

    SDL_InitFlags flag;    // The subsystem flag.
    std::uint64_t session; // The session the block was created in.
};

// The live blocks, non-owning, by flag. Never destroyed.
std::array<std::weak_ptr<FlagBlock>, 8> &blockTable()
{
    static auto &s_table = *new std::array<std::weak_ptr<FlagBlock>, 8>;
    return s_table;
}
} // namespace

struct SubsystemHoldState
{
    std::uint64_t session = 0;                        // The session the hold was made in.
    SDL_InitFlags flags = 0;                          // The flags held.
    std::array<std::shared_ptr<FlagBlock>, 8> blocks; // The shares, by table index.
};

SubsystemHold::SubsystemHold(SDL_InitFlags flags) noexcept
{
    if (flags == 0)
    {
        return;
    }
    SDL_InitFlags all = 0;
    for (SDL_InitFlags flag : SUBSYSTEM_FLAGS)
    {
        all |= flag;
    }
    if ((flags & ~all) != 0)
    {
        SDL_InvalidParamError("flags");
        return;
    }
    std::uint64_t session = currentSession();
    if (session == 0)
    {
        return;
    }
    std::shared_ptr<SubsystemHoldState> state;
    bool ok = true;
    std::string error;
    try
    {
        state = std::make_shared<SubsystemHoldState>();
        state->session = session;
        std::lock_guard<std::recursive_mutex> lock(subsystemMutex());
        auto &table = blockTable();
        for (std::size_t i = 0; i < SUBSYSTEM_FLAGS.size(); ++i)
        {
            SDL_InitFlags flag = SUBSYSTEM_FLAGS[i];
            if ((flags & flag) == 0)
            {
                continue;
            }
            std::shared_ptr<FlagBlock> block = table[i].lock();
            if (block == nullptr || block->session != session)
            {
                if (!SDL_InitSubSystem(flag))
                {
                    error = SDL_GetError();
                    ok = false;
                    break;
                }
                try
                {
                    block = std::make_shared<FlagBlock>(flag, session);
                }
                catch (...)
                {
                    SDL_QuitSubSystem(flag);
                    throw;
                }
                table[i] = block;
            }
            state->blocks[i] = std::move(block);
            state->flags |= flag;
        }
    }
    catch (...)
    {
        state.reset();
        SDL_OutOfMemory();
        return;
    }
    if (!ok)
    {
        state.reset(); // lets go of the shares this call took
        SDL_SetError("%s", error.c_str());
        return;
    }
    state_ = std::move(state);
}

SDL_InitFlags SubsystemHold::flags() const noexcept
{
    if (state_ == nullptr || !isCurrentSession(state_->session))
    {
        return 0;
    }
    return state_->flags;
}

SubsystemHold::operator bool() const noexcept
{
    return flags() != 0;
}

void SubsystemHold::reset() noexcept
{
    state_.reset();
}

void SubsystemHold::swap(SubsystemHold &other) noexcept
{
    state_.swap(other.state_);
}

} // namespace Sdlx::detail
