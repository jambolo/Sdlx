// A joystick opened for reading axes, balls, hats and buttons, with rumble, LED and device queries.

#pragma once

#include "Properties.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

namespace detail
{
class ObjectState;
class SubsystemHold;
struct SubsystemHoldState;
} // namespace detail

//! A move-only owner of one SDL open reference to a joystick (SDL_Joystick), or a borrowed handle to a joystick
//! someone else keeps open.
//!
//! The owner holds the joystick subsystem for as long as it owns the reference. A Joystick reads as empty once SDL
//! really closes the joystick (the last reference closed, joystick quit or SDL_Quit); a dead owner makes no close
//! call. Failures return 0, false, an empty string or the other SDL failure value, with the reason in SDL_GetError.
//!
//! @warning A raw pointer from get() or release() is not tracked.
class Joystick
{
  public:
    //! A scoped, recursive lock on the joystick list.
    //!
    //! Virtual-joystick callbacks and other threads' joystick calls wait while a Lock is held. A Lock nests on one
    //! thread and works with the subsystem down.
    //!
    //! @warning End a Lock on the thread that made it.
    class Lock
    {
      public:
        //! Locks the joysticks (wraps SDL_LockJoysticks).
        Lock() noexcept;

        //! Not allowed: a Lock is not copied.
        Lock(Lock const &) = delete;

        //! Not allowed: a Lock is not copied.
        Lock &operator=(Lock const &) = delete;

        //! Not allowed: a Lock is not moved.
        Lock(Lock &&) = delete;

        //! Not allowed: a Lock is not moved.
        Lock &operator=(Lock &&) = delete;

        //! Unlocks the joysticks.
        ~Lock();
    };

    //! Makes an empty Joystick.
    Joystick() noexcept = default;

    //! Adopts one open reference to a joystick (from SDL_OpenJoystick): this object closes it.
    explicit Joystick(SDL_Joystick *joystick) noexcept;

    //! Opens a joystick (wraps SDL_OpenJoystick).
    [[nodiscard]] static Joystick open(SDL_JoystickID id) noexcept;

    //! Returns a handle that borrows a joystick without owning it.
    [[nodiscard]] static Joystick borrow(SDL_Joystick *joystick) noexcept;

    //! Gets a borrowed handle to an open joystick by instance ID (wraps SDL_GetJoystickFromID).
    [[nodiscard]] static Joystick fromID(SDL_JoystickID id) noexcept;

    //! Gets a borrowed handle to an open joystick by player index (wraps SDL_GetJoystickFromPlayerIndex).
    [[nodiscard]] static Joystick fromPlayerIndex(int playerIndex) noexcept;

    //! Closes the joystick reference if this object owns it and SDL has not closed it.
    ~Joystick();

    //! Not allowed: the reference has one owner.
    Joystick(Joystick const &) = delete;

    //! Not allowed: the reference has one owner.
    Joystick &operator=(Joystick const &) = delete;

    //! Takes the joystick of another Joystick, which is left empty.
    Joystick(Joystick &&other) noexcept;

    //! Closes the owned reference, then takes the joystick of another Joystick, which is left empty.
    Joystick &operator=(Joystick &&other) noexcept;

    //! Gets the joystick.
    SDL_Joystick *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live joystick.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the joystick without closing it, and drops the observation and the subsystem hold.
    SDL_Joystick *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor (wraps SDL_CloseJoystick).
    void reset(SDL_Joystick *joystick = nullptr) noexcept;

    //! Exchanges the joysticks and ownership with another Joystick.
    void swap(Joystick &other) noexcept;

    //! Exchanges two Joysticks.
    //!
    //! @param	a	The first Joystick.
    //! @param	b	The second Joystick.
    friend void swap(Joystick &a, Joystick &b) noexcept { a.swap(b); }

    //! Tells whether there is a joystick.
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Tells whether any joystick is attached (wraps SDL_HasJoystick).
    static bool hasAny() noexcept;

    //! Gets the IDs of the attached joysticks (wraps SDL_GetJoysticks).
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Gets the name of a joystick by ID (wraps SDL_GetJoystickNameForID).
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Gets the path of a joystick by ID (wraps SDL_GetJoystickPathForID).
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Gets the player index of a joystick by ID (wraps SDL_GetJoystickPlayerIndexForID).
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Gets the GUID of a joystick by ID (wraps SDL_GetJoystickGUIDForID).
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Gets the USB vendor ID of a joystick by ID (wraps SDL_GetJoystickVendorForID).
    static Uint16 getVendorForID(SDL_JoystickID id) noexcept;

    //! Gets the USB product ID of a joystick by ID (wraps SDL_GetJoystickProductForID).
    static Uint16 getProductForID(SDL_JoystickID id) noexcept;

    //! Gets the product version of a joystick by ID (wraps SDL_GetJoystickProductVersionForID).
    static Uint16 getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Gets the type of a joystick by ID (wraps SDL_GetJoystickTypeForID).
    static SDL_JoystickType getTypeForID(SDL_JoystickID id) noexcept;

    //! Tells whether a joystick is virtual (wraps SDL_IsJoystickVirtual).
    static bool isVirtual(SDL_JoystickID id) noexcept;

    //! Decodes a GUID into its vendor, product, version and CRC16 fields (wraps SDL_GetJoystickGUIDInfo).
    static void getGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16) noexcept;

    //! Enables or disables joystick events (wraps SDL_SetJoystickEventsEnabled).
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tells whether joystick events are enabled (wraps SDL_JoystickEventsEnabled).
    static bool eventsEnabled() noexcept;

    //! Updates the joystick state when events are disabled (wraps SDL_UpdateJoysticks).
    static void update() noexcept;

    //! Gets the property set of the joystick (wraps SDL_GetJoystickProperties).
    Properties getProperties() const noexcept;

    //! Gets the name (wraps SDL_GetJoystickName).
    std::string getName() const noexcept;

    //! Gets the path (wraps SDL_GetJoystickPath).
    std::string getPath() const noexcept;

    //! Gets the serial number (wraps SDL_GetJoystickSerial).
    std::string getSerial() const noexcept;

    //! Gets the player index (wraps SDL_GetJoystickPlayerIndex).
    int getPlayerIndex() const noexcept;

    //! Sets the player index (wraps SDL_SetJoystickPlayerIndex).
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Gets the GUID (wraps SDL_GetJoystickGUID).
    SDL_GUID getGUID() const noexcept;

    //! Gets the USB vendor ID (wraps SDL_GetJoystickVendor).
    Uint16 getVendor() const noexcept;

    //! Gets the USB product ID (wraps SDL_GetJoystickProduct).
    Uint16 getProduct() const noexcept;

    //! Gets the product version (wraps SDL_GetJoystickProductVersion).
    Uint16 getProductVersion() const noexcept;

    //! Gets the firmware version (wraps SDL_GetJoystickFirmwareVersion).
    Uint16 getFirmwareVersion() const noexcept;

    //! Gets the type (wraps SDL_GetJoystickType).
    SDL_JoystickType getType() const noexcept;

    //! Tells whether the joystick is still connected (wraps SDL_JoystickConnected).
    bool isConnected() const noexcept;

    //! Gets the instance ID (wraps SDL_GetJoystickID).
    SDL_JoystickID getID() const noexcept;

    //! Gets the number of axes (wraps SDL_GetNumJoystickAxes).
    int getNumAxes() const noexcept;

    //! Gets the number of trackballs (wraps SDL_GetNumJoystickBalls).
    int getNumBalls() const noexcept;

    //! Gets the number of hats (wraps SDL_GetNumJoystickHats).
    int getNumHats() const noexcept;

    //! Gets the number of buttons (wraps SDL_GetNumJoystickButtons).
    int getNumButtons() const noexcept;

    //! Gets the current position of an axis (wraps SDL_GetJoystickAxis).
    Sint16 getAxis(int axis) const noexcept;

    //! Gets the initial position of an axis (wraps SDL_GetJoystickAxisInitialState).
    bool getAxisInitialState(int axis, Sint16 *state) const noexcept;

    //! Gets the change of a trackball since the last call (wraps SDL_GetJoystickBall).
    bool getBall(int ball, int *dx, int *dy) noexcept;

    //! Gets the state of a hat (wraps SDL_GetJoystickHat).
    Uint8 getHat(int hat) const noexcept;

    //! Gets the state of a button (wraps SDL_GetJoystickButton).
    bool getButton(int button) const noexcept;

    //! Rumbles the joystick (wraps SDL_RumbleJoystick).
    bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept;

    //! Rumbles the triggers (wraps SDL_RumbleJoystickTriggers).
    bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept;

    //! Sets the LED color (wraps SDL_SetJoystickLED).
    bool setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept;

    //! Sends a device-specific effect packet (wraps SDL_SendJoystickEffect).
    bool sendEffect(void const *data, int size) noexcept;

    //! Gets the connection state (wraps SDL_GetJoystickConnectionState).
    SDL_JoystickConnectionState getConnectionState() const noexcept;

    //! Gets the battery state (wraps SDL_GetJoystickPowerInfo).
    SDL_PowerState getPowerInfo(int *percent = nullptr) const noexcept;

  private:
    // Closes the reference if owned and alive, then drops the observation and the hold.
    void destroy() noexcept;

    // Takes a joystick and observes it; becomes empty if the observation fails (an owner then closes the reference).
    void take(SDL_Joystick *joystick, bool owns, detail::SubsystemHold hold) noexcept;

    SDL_Joystick *joystick_ = nullptr;           // The joystick, or nullptr.
    bool owns_ = false;                          // Whether this object closes the reference.
    std::shared_ptr<detail::ObjectState> state_; // Observes the joystick.
    std::shared_ptr<detail::SubsystemHoldState> hold_; // Keeps the joystick subsystem up for an owner.
};

} // namespace Sdlx
