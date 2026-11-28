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

//! A move-only owner of one SDL open reference to a joystick, or a borrowed handle to a joystick someone else keeps
//! open. The owner holds the joystick subsystem for as long as it owns the reference. A Joystick reads as empty once
//! SDL really closes the joystick (the last reference closed, joystick quit or SDL_Quit); a dead owner makes no close
//! call.
//!
//! Sdlx makes the checks SDL makes only with CHECK_PARAM itself, with SDL messages. Failures return 0, false, an
//! empty string or the other SDL failure value, with the reason in SDL_GetError.
//!
//! @warning A raw pointer from get() or release() is not tracked.
class Joystick
{
  public:
    //! A scoped, recursive lock on the joystick list. Virtual-joystick callbacks and other threads' joystick calls
    //! wait while a Lock is held. A Lock nests on one thread and works with the subsystem down.
    //!
    //! @warning End a Lock on the thread that made it.
    class Lock
    {
      public:
        //! Locks the joysticks.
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

    //! Adopts one open reference to a joystick: this object closes it. It takes the joystick subsystem hold and
    //! observes the joystick; if either fails the reference is closed and the Joystick is empty.
    //!
    //! @param	joystick	The joystick, or nullptr for an empty Joystick.
    explicit Joystick(SDL_Joystick *joystick) noexcept;

    //! Opens a joystick. If the ID is already open SDL returns the same joystick and counts another reference. If
    //! the subsystem cannot be initialized, the device is not connected or SDL fails, the result is empty and the
    //! reason is in SDL_GetError.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The joystick, or an empty Joystick on failure.
    [[nodiscard]] static Joystick open(SDL_JoystickID id) noexcept;

    //! Wraps a joystick without owning it. The handle observes the joystick and reads as empty once SDL closes it.
    //!
    //! @param	joystick	The joystick, or nullptr for an empty handle.
    //! @return A borrowed handle; empty if the observation cannot be set up.
    [[nodiscard]] static Joystick borrow(SDL_Joystick *joystick) noexcept;

    //! Gets a borrowed handle to an open joystick by instance ID.
    //!
    //! @param	id	The joystick instance ID.
    //! @return A borrowed handle; empty if the joystick is not open.
    [[nodiscard]] static Joystick fromID(SDL_JoystickID id) noexcept;

    //! Gets a borrowed handle to an open joystick by player index.
    //!
    //! @param	playerIndex	The player index.
    //! @return A borrowed handle; empty if no open joystick has that index.
    [[nodiscard]] static Joystick fromPlayerIndex(int playerIndex) noexcept;

    //! Closes the joystick reference if this object owns it and SDL has not closed it.
    ~Joystick();

    //! Not allowed: the reference has one owner.
    Joystick(Joystick const &) = delete;

    //! Not allowed: the reference has one owner.
    Joystick &operator=(Joystick const &) = delete;

    //! Takes the joystick of another Joystick, which is left empty.
    //!
    //! @param	other	The Joystick to take from.
    Joystick(Joystick &&other) noexcept;

    //! Closes the owned reference, then takes the joystick of another Joystick, which is left empty.
    //!
    //! @param	other	The Joystick to take from.
    //! @return This object.
    Joystick &operator=(Joystick &&other) noexcept;

    //! Gets the joystick.
    //!
    //! @return The joystick, or nullptr if empty or if SDL closed it.
    SDL_Joystick *get() const noexcept;

    //! Tells whether this object owns an open reference.
    //!
    //! @return true for an owner of a live joystick.
    bool owns() const noexcept { return owns_ && get() != nullptr; }

    //! Gives up the joystick without closing it, and drops the observation and the subsystem hold.
    //!
    //! @warning Releasing the last joystick hold quits the subsystem, which force-closes the released joystick.
    //!
    //! @return The joystick, or nullptr if empty.
    SDL_Joystick *release() noexcept;

    //! Closes the owned reference and adopts another, like the constructor.
    //!
    //! @param	joystick	The new joystick, or nullptr to become empty.
    void reset(SDL_Joystick *joystick = nullptr) noexcept;

    //! Exchanges the joysticks and ownership with another Joystick.
    //!
    //! @param	other	The Joystick to exchange with.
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

    //! Tells whether any joystick is attached. Needs the subsystem initialized.
    //!
    //! @return true if a joystick is attached.
    static bool hasAny() noexcept;

    //! Gets the IDs of the attached joysticks. Needs the subsystem initialized.
    //!
    //! @return The IDs; empty on failure.
    static std::vector<SDL_JoystickID> getAll() noexcept;

    //! Gets the name of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The name; empty on failure.
    static std::string getNameForID(SDL_JoystickID id) noexcept;

    //! Gets the path of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The path; empty on failure.
    static std::string getPathForID(SDL_JoystickID id) noexcept;

    //! Gets the player index of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The player index, or -1 if unset.
    static int getPlayerIndexForID(SDL_JoystickID id) noexcept;

    //! Gets the GUID of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The GUID; zeroed on failure.
    static SDL_GUID getGUIDForID(SDL_JoystickID id) noexcept;

    //! Gets the USB vendor ID of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The vendor ID, or 0 if unavailable.
    static Uint16 getVendorForID(SDL_JoystickID id) noexcept;

    //! Gets the USB product ID of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The product ID, or 0 if unavailable.
    static Uint16 getProductForID(SDL_JoystickID id) noexcept;

    //! Gets the product version of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The product version, or 0 if unavailable.
    static Uint16 getProductVersionForID(SDL_JoystickID id) noexcept;

    //! Gets the type of a joystick by ID. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return The type; SDL_JOYSTICK_TYPE_UNKNOWN on failure.
    static SDL_JoystickType getTypeForID(SDL_JoystickID id) noexcept;

    //! Tells whether a joystick is virtual. Needs the subsystem initialized.
    //!
    //! @param	id	The joystick instance ID.
    //! @return true if virtual.
    static bool isVirtual(SDL_JoystickID id) noexcept;

    //! Decodes a GUID into its vendor, product, version and CRC16 fields.
    //!
    //! @param	guid	The GUID.
    //! @param	vendor	Receives the vendor ID, or nullptr.
    //! @param	product	Receives the product ID, or nullptr.
    //! @param	version	Receives the version, or nullptr.
    //! @param	crc16	Receives the CRC16, or nullptr.
    static void getGUIDInfo(SDL_GUID guid, Uint16 *vendor, Uint16 *product, Uint16 *version, Uint16 *crc16) noexcept;

    //! Enables or disables joystick events.
    //!
    //! @param	enabled	true to enable.
    static void setEventsEnabled(bool enabled) noexcept;

    //! Tells whether joystick events are enabled.
    //!
    //! @return true if enabled.
    static bool eventsEnabled() noexcept;

    //! Updates the joystick state when events are disabled.
    static void update() noexcept;

    //! Gets the property set of the joystick. SDL owns it.
    //!
    //! @return A borrowed Properties; empty if this Joystick is empty.
    Properties getProperties() const noexcept;

    //! Gets the name.
    //!
    //! @return The name; empty on failure.
    std::string getName() const noexcept;

    //! Gets the path.
    //!
    //! @return The path; empty on failure.
    std::string getPath() const noexcept;

    //! Gets the serial number.
    //!
    //! @return The serial; empty if none or on failure.
    std::string getSerial() const noexcept;

    //! Gets the player index.
    //!
    //! @return The player index, or -1 if unset or on failure.
    int getPlayerIndex() const noexcept;

    //! Sets the player index.
    //!
    //! @param	playerIndex	The player index, or -1 to clear.
    //! @return true on success.
    bool setPlayerIndex(int playerIndex) noexcept;

    //! Gets the GUID.
    //!
    //! @return The GUID; zeroed on failure.
    SDL_GUID getGUID() const noexcept;

    //! Gets the USB vendor ID.
    //!
    //! @return The vendor ID, or 0 if unavailable.
    Uint16 getVendor() const noexcept;

    //! Gets the USB product ID.
    //!
    //! @return The product ID, or 0 if unavailable.
    Uint16 getProduct() const noexcept;

    //! Gets the product version.
    //!
    //! @return The product version, or 0 if unavailable.
    Uint16 getProductVersion() const noexcept;

    //! Gets the firmware version.
    //!
    //! @return The firmware version, or 0 if unavailable.
    Uint16 getFirmwareVersion() const noexcept;

    //! Gets the type.
    //!
    //! @return The type; SDL_JOYSTICK_TYPE_UNKNOWN on failure.
    SDL_JoystickType getType() const noexcept;

    //! Tells whether the joystick is still connected.
    //!
    //! @return true if connected.
    bool isConnected() const noexcept;

    //! Gets the instance ID.
    //!
    //! @return The ID, or 0 on failure.
    SDL_JoystickID getID() const noexcept;

    //! Gets the number of axes.
    //!
    //! @return The count, or 0 on failure.
    int getNumAxes() const noexcept;

    //! Gets the number of trackballs.
    //!
    //! @return The count, or 0 on failure.
    int getNumBalls() const noexcept;

    //! Gets the number of hats.
    //!
    //! @return The count, or 0 on failure.
    int getNumHats() const noexcept;

    //! Gets the number of buttons.
    //!
    //! @return The count, or 0 on failure.
    int getNumButtons() const noexcept;

    //! Gets the current position of an axis.
    //!
    //! @param	axis	The axis index.
    //! @return The position, or 0 on failure.
    Sint16 getAxis(int axis) const noexcept;

    //! Gets the initial position of an axis.
    //!
    //! @param	axis	The axis index.
    //! @param	state	Receives the initial position, or nullptr.
    //! @return true if the axis has an initial position.
    bool getAxisInitialState(int axis, Sint16 *state) const noexcept;

    //! Gets the change of a trackball since the last call (SDL resets the deltas).
    //!
    //! @param	ball	The ball index.
    //! @param	dx	Receives the x change, or nullptr.
    //! @param	dy	Receives the y change, or nullptr.
    //! @return true on success.
    bool getBall(int ball, int *dx, int *dy) noexcept;

    //! Gets the state of a hat.
    //!
    //! @param	hat	The hat index.
    //! @return The SDL_HAT_* bits, or 0 on failure.
    Uint8 getHat(int hat) const noexcept;

    //! Gets the state of a button.
    //!
    //! @param	button	The button index.
    //! @return true if pressed.
    bool getButton(int button) const noexcept;

    //! Rumbles the joystick.
    //!
    //! @param	lowFrequency	The intensity of the low frequency motor.
    //! @param	highFrequency	The intensity of the high frequency motor.
    //! @param	durationMs	The duration in milliseconds.
    //! @return true on success.
    bool rumble(Uint16 lowFrequency, Uint16 highFrequency, Uint32 durationMs) noexcept;

    //! Rumbles the triggers.
    //!
    //! @param	left	The intensity of the left trigger motor.
    //! @param	right	The intensity of the right trigger motor.
    //! @param	durationMs	The duration in milliseconds.
    //! @return true on success.
    bool rumbleTriggers(Uint16 left, Uint16 right, Uint32 durationMs) noexcept;

    //! Sets the LED color.
    //!
    //! @param	red	The red value.
    //! @param	green	The green value.
    //! @param	blue	The blue value.
    //! @return true on success.
    bool setLED(Uint8 red, Uint8 green, Uint8 blue) noexcept;

    //! Sends a device-specific effect packet.
    //!
    //! @param	data	The data; may be nullptr only when size is 0.
    //! @param	size	The size in bytes.
    //! @return true on success.
    bool sendEffect(void const *data, int size) noexcept;

    //! Gets the connection state.
    //!
    //! @return The state; SDL_JOYSTICK_CONNECTION_INVALID on failure.
    SDL_JoystickConnectionState getConnectionState() const noexcept;

    //! Gets the battery state.
    //!
    //! @param	percent	Receives the percentage (-1 if unknown or on failure), or nullptr.
    //! @return The power state; SDL_POWERSTATE_ERROR on failure.
    SDL_PowerState getPowerInfo(int *percent = nullptr) const noexcept;

  private:
    //! Closes the reference if owned and alive, then drops the observation and the hold.
    void destroy() noexcept;

    //! Takes a joystick and observes it; becomes empty if the observation fails (an owner then closes the reference).
    //!
    //! @param	joystick	The joystick, or nullptr.
    //! @param	owns	Whether this object closes the reference.
    //! @param	hold	The subsystem hold of an owner, or an empty hold.
    void take(SDL_Joystick *joystick, bool owns, detail::SubsystemHold hold) noexcept;

    SDL_Joystick *joystick_ = nullptr;           //!< The joystick, or nullptr.
    bool owns_ = false;                          //!< Whether this object closes the reference.
    std::shared_ptr<detail::ObjectState> state_; //!< Observes the joystick.
    std::shared_ptr<detail::SubsystemHoldState> hold_; //!< Keeps the joystick subsystem up for an owner.
};

} // namespace Sdlx
