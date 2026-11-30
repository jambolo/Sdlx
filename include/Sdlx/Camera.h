// A camera opened by ID, with a guard that returns each acquired frame, and enumeration and queries by ID.

#pragma once

#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string>
#include <vector>

namespace Sdlx
{

namespace detail
{
template <typename T> struct SharedBlock;
struct SubsystemHoldState;
} // namespace detail

//! A copyable share of an open SDL_Camera.
//
//! Copies share the open camera, and the last copy closes it with SDL_CloseCamera. A Camera holds the camera
//! subsystem: the hold is taken before the camera is opened and let go after it is closed.
//!
//! After SDL_Quit every copy reads as empty and makes no close call (SDL closed the camera). SDL allows one open per
//! device: opening a device that is already open fails with "Camera already opened"; copy the Camera to share it.
//!
//! Frames come from SDL's camera thread. acquireFrame returns an empty Frame with an empty SDL_GetError() when no
//! frame is ready, and with "Camera permission has not been granted" until the permission is approved. Watch for
//! SDL_EVENT_CAMERA_DEVICE_APPROVED and SDL_EVENT_CAMERA_DEVICE_DENIED, which the event pump delivers.
//!
//! A camera cannot be observed, so a Camera has no borrow.
//!
//! The static functions take no hold; they need the camera subsystem to be initialized, and fail with SDL's error
//! otherwise.
//!
//! @warning    A raw SDL_CloseCamera on get() is not detected.
//! @warning    Never adopt a camera that another Camera owns.
//! @warning    release disowns every copy, and letting go of the last hold quits the camera subsystem, which closes and
//!             frees the released camera.
//! @warning    The ID in getProperties() is dead after the device was closed and reopened; SDL never resets it.
//! @warning    A raw SDL_QuitSubSystem(SDL_INIT_CAMERA) not balanced by an init frees cameras under their owners.
class Camera
{
  public:
    class Frame;

    //! Makes an empty Camera.
    Camera() noexcept = default;

    //! Takes ownership of an open camera, and holds the camera subsystem. If the subsystem cannot be held, the camera
    //! is closed and the Camera is empty, keeping the error.
    //!
    //! @param	camera	The camera to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseCamera.
    explicit Camera(SDL_Camera *camera) noexcept;

    //! Opens a camera. Initializes the camera subsystem if needed and holds it while any copy exists. On failure the
    //! Camera is empty; call SDL_GetError for the reason.
    //!
    //! @param	id		The ID of the device, from getAll
    //! @param	spec	The format to request, or nullptr to let SDL choose
    //! @return The open camera, or an empty Camera on failure.
    [[nodiscard]] static Camera open(SDL_CameraID id, SDL_CameraSpec const *spec = nullptr) noexcept;

    //! Destructor. The last copy closes the camera, and then the subsystem hold is let go.
    ~Camera() = default;

    //! Copy constructor. The copy shares the open camera.
    //!
    //! @param	other	The Camera to copy
    Camera(Camera const &other) noexcept = default;

    //! Copy-assignment operator.
    //!
    //! @param	other	The Camera to copy
    //! @return *this.
    Camera &operator=(Camera const &other) noexcept;

    //! Move constructor.
    //!
    //! @param	other	The Camera to move from; it is left empty
    Camera(Camera &&other) noexcept;

    //! Move-assignment operator.
    //!
    //! @param	other	The Camera to move from; it is left empty
    //! @return *this.
    Camera &operator=(Camera &&other) noexcept;

    //! Returns the camera, or nullptr if there is none or SDL_Quit ran.
    //!
    //! @return The camera.
    //! @note   The returned pointer is borrowed. Do not call SDL_CloseCamera on it.
    SDL_Camera *get() const noexcept;

    //! Returns true if a camera is available (see get).
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Gives up the camera and returns it, or nullptr if there is none.
    //!
    //! @return The camera.
    //! @warning   Ownership passes to the caller for EVERY copy: none closes it.
    //! @warning   Letting go of the last hold quits the camera subsystem, which closes and frees the camera.
    SDL_Camera *release() noexcept;

    //! Gains ownership of a new camera, letting go of the old one.
    //!
    //! @param	camera	The camera to own. It may be nullptr.
    //! @warning   Ownership is transferred. Do not call SDL_CloseCamera.
    void reset(SDL_Camera *camera = nullptr) noexcept;

    //! Exchanges two Cameras.
    //!
    //! @param	other	The Camera to exchange with
    void swap(Camera &other) noexcept;

    //! Exchanges two Cameras. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Cameras to exchange
    friend void swap(Camera &a, Camera &b) noexcept
    {
        a.swap(b);
    }

    //! Returns the ID of the camera's device, or 0 on failure (for example, when empty); call SDL_GetError for the
    //! reason.
    //!
    //! @return The device ID.
    SDL_CameraID getID() const noexcept;

    //! Gets the format the camera produces. Fails until the permission is approved.
    //!
    //! @param	spec	Receives the format; zeroed on failure
    //! @return true on success, false on failure; call SDL_GetError for the reason.
    bool getFormat(SDL_CameraSpec &spec) const noexcept;

    //! Returns the camera's properties as a borrowed Properties, or an empty Properties on failure.
    //!
    //! @return The properties.
    //! @warning   The ID is dead after the device was closed and reopened.
    Properties getProperties() const noexcept;

    //! Returns the permission state of the camera, or SDL_CAMERA_PERMISSION_STATE_DENIED on failure (for example,
    //! when empty).
    //!
    //! @return The permission state.
    SDL_CameraPermissionState getPermissionState() const noexcept;

    //! Acquires the oldest ready frame. The Frame returns it to SDL when it ends. Several frames may be held. The Frame
    //! is empty when no frame is ready (SDL_GetError is then empty) or on failure (SDL_GetError tells why).
    //!
    //! @return The frame.
    [[nodiscard]] Frame acquireFrame() const &;

    //! A temporary Camera cannot acquire a frame.
    Frame acquireFrame() const && = delete;

    //! Returns the number of camera drivers built into SDL. Needs no hold.
    //!
    //! @return The number of drivers.
    static int getNumDrivers() noexcept;

    //! Returns the name of a camera driver, or nullptr if the index is out of range.
    //!
    //! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
    //! @return The name of the driver.
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the current camera driver, or nullptr if the camera subsystem is not initialized.
    //!
    //! @return The name of the driver.
    static char const *getCurrentDriver() noexcept;

    //! Returns the IDs of the connected cameras; empty on failure. Needs the camera subsystem to be initialized.
    //!
    //! @return The IDs.
    static std::vector<SDL_CameraID> getAll() noexcept;

    //! Returns the formats a camera supports; empty on failure. Needs the camera subsystem to be initialized.
    //!
    //! @param	id	The ID of the device
    //! @return The formats.
    static std::vector<SDL_CameraSpec> getSupportedFormatsForID(SDL_CameraID id) noexcept;

    //! Returns the name of a camera, or an empty string on failure.
    //!
    //! @param	id	The ID of the device
    //! @return The name.
    static std::string getNameForID(SDL_CameraID id) noexcept;

    //! Returns the position of a camera, or SDL_CAMERA_POSITION_UNKNOWN on failure.
    //!
    //! @param	id	The ID of the device
    //! @return The position.
    static SDL_CameraPosition getPositionForID(SDL_CameraID id) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_;        //!< The subsystem hold; outlives shared_.
    std::shared_ptr<detail::SharedBlock<SDL_Camera>> shared_; //!< The share of the open camera.
};

//! A camera frame on loan from SDL, returned to the camera when the Frame ends.
//
//! A Frame is move-only. It keeps a copy of its Camera, because closing a camera destroys its frame surfaces. When it
//! ends (destructor, reset or move assignment over it) it ends the observation of the frame surface and calls
//! SDL_ReleaseCameraFrame once. An empty Frame has no surface.
//!
//! @warning    The borrowed frame Surface must not be shared (Surface::share), destroyed or used after the Frame ends.
//! @warning    Every Surface::Lock on the frame Surface must end before the Frame does.
class Camera::Frame
{
  public:
    //! Makes an empty Frame.
    Frame() noexcept = default;

    //! Destructor. Returns the frame to the camera.
    ~Frame();

    Frame(Frame const &) = delete;
    Frame &operator=(Frame const &) = delete;

    //! Move constructor.
    //!
    //! @param	other	The Frame to move from; it is left empty
    Frame(Frame &&other) noexcept;

    //! Move-assignment operator. Ends this frame first.
    //!
    //! @param	other	The Frame to move from; it is left empty
    //! @return *this.
    Frame &operator=(Frame &&other) noexcept;

    //! Returns true if the Frame holds a frame of an open camera.
    explicit operator bool() const noexcept;

    //! Returns the frame's surface as a borrowed Surface, empty if the Frame is empty.
    //!
    //! @return The surface.
    Surface surface() const noexcept;

    //! Returns the time the frame was captured, in nanoseconds, or 0 when empty.
    //!
    //! @return The timestamp.
    Uint64 getTimestamp() const noexcept;

    //! Copies the frame into a Surface that outlives it. An empty Frame fails with an invalid-parameter error.
    //!
    //! @return The copy, or an empty Surface on failure.
    [[nodiscard]] Surface copy() const;

    //! Returns the frame to the camera and leaves the Frame empty.
    void reset() noexcept;

  private:
    friend class Camera;

    //! Makes a Frame.
    //!
    //! @param	camera		The camera the frame belongs to
    //! @param	surface		The borrowed frame surface
    //! @param	timestamp	The capture time in nanoseconds
    Frame(Camera camera, Surface surface, Uint64 timestamp) noexcept;

    Camera camera_;        //!< A share that keeps the camera open.
    Surface surface_;      //!< The borrowed frame surface.
    Uint64 timestamp_ = 0; //!< The capture time in nanoseconds.
};

} // namespace Sdlx
