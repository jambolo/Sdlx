// A scope over SDL's initialization, with app metadata and main-thread helpers.

#pragma once

#include <SDL3/SDL.h>

#include <cstdint>
#include <functional>
#include <string>

namespace Sdlx
{

//! A scope over SDL's initialization.
//
//! Construct it on the main thread, early in main, and keep it for the whole application. The destructor runs every
//! pending pre-destroy step and then SDL_Quit, after which every wrapper of that session reads as empty (Subsystems
//! quit nothing). Ending any Library quits SDL for everything, including other Library objects, which then read as
//! empty. Holding a Library at application scope keeps the subsystems it initialized up, which matters because wrappers
//! that need a subsystem hold it, and a subsystem otherwise quits with its last hold (video with the last window).
//!
//! @warning A raw SDL_Quit skips pending pre-destroy steps. Using a Library from several threads needs outside
//! synchronization.
class Library
{
  public:
    //! Initializes SDL with the given subsystems. If it fails the Library is empty and the reason stays in
    //! SDL_GetError.
    //!
    //! @param	flags	The subsystem flags (AUDIO, VIDEO, JOYSTICK, HAPTIC, GAMEPAD, EVENTS, SENSOR, CAMERA); 0
    //!                 initializes no subsystem.
    explicit Library(SDL_InitFlags flags = 0) noexcept;

    //! A Library cannot be copied.
    Library(Library const &) = delete;

    //! A Library cannot be copy-assigned.
    //!
    //! @return *this.
    Library &operator=(Library const &) = delete;

    //! A Library cannot be moved.
    Library(Library &&) = delete;

    //! A Library cannot be move-assigned.
    //!
    //! @return *this.
    Library &operator=(Library &&) = delete;

    //! Runs every pending pre-destroy step and then quits SDL, if this Library's session is still current.
    ~Library();

    //! Tells whether SDL was initialized by this Library and has not been quit since.
    //!
    //! @return true if this Library is not empty and its session is current.
    explicit operator bool() const noexcept;

    //! Sets the app name, version and identifier metadata. The metadata is stored in SDL's global properties, erased
    //! by SDL_Quit, and best set before the Library is constructed.
    //!
    //! @param	name		The application name, or nullptr to clear it.
    //! @param	version		The application version, or nullptr to clear it.
    //! @param	identifier	The application identifier, or nullptr to clear it.
    //! @return true on success, false on failure (see SDL_GetError).
    static bool setAppMetadata(char const *name, char const *version, char const *identifier) noexcept;

    //! Sets one app metadata property. The metadata is stored in SDL's global properties, erased by SDL_Quit, and best
    //! set before the Library is constructed. Names are the SDL_PROP_APP_METADATA_*_STRING constants.
    //!
    //! @param	name	The property name; nullptr gives an invalid-parameter error.
    //! @param	value	The new value, or nullptr to clear it.
    //! @return true on success, false on failure (see SDL_GetError).
    static bool setAppMetadataProperty(char const *name, char const *value) noexcept;

    //! Reads one app metadata property. Names are the SDL_PROP_APP_METADATA_*_STRING constants.
    //!
    //! @param	name	The property name; nullptr gives an invalid-parameter error.
    //! @return The value, or an empty string if it is not set, the name is unknown, or on failure.
    static std::string getAppMetadataProperty(char const *name) noexcept;

    //! Tells whether the calling thread is the main thread.
    //!
    //! @return true on the thread that initialized video or events (or the recorded main thread).
    static bool isMainThread() noexcept;

    //! Runs a callable on the main thread (the thread that initialized video or events). It runs immediately on the
    //! calling thread when called from the main thread or when events are not initialized. With waitComplete it
    //! returns after the call, or false if events quit first (the callable is destroyed uncalled). Without, a callable
    //! still queued when events quit is discarded uncalled and leaks. With waitComplete from another thread it blocks
    //! until the main thread pumps events.
    //!
    //! @warning A callable that throws terminates the program.
    //!
    //! @param	callback		The callable to run; an empty function gives an invalid-parameter error.
    //! @param	waitComplete	true to wait until the callable has run.
    //! @return true on success, false on failure (see SDL_GetError).
    static bool runOnMainThread(std::function<void()> callback, bool waitComplete) noexcept;

  private:
    std::uint64_t session_ = 0; //!< The session SDL_Init was called in; 0 if the Library is empty.
};

} // namespace Sdlx
