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

//! A copyable share of an open camera.
//!
//! Copies share the open camera, and the last copy closes it. A Camera holds the camera subsystem: the hold is taken
//! before the camera is opened and let go after it is closed.
//!
//! After SDL_Quit every copy reads as empty and makes no close call (SDL_Quit closed the camera). A device can be open
//! only once: opening a device that is already open fails with "Camera already opened"; copy the Camera to share it.
//!
//! Frames come from a camera thread. acquireFrame returns an empty Frame with an empty SDL_GetError() when no frame is
//! ready, and with "Camera permission has not been granted" until the permission is approved. Watch for
//! SDL_EVENT_CAMERA_DEVICE_APPROVED and SDL_EVENT_CAMERA_DEVICE_DENIED, which the event pump delivers.
//!
//! A Camera always owns its camera: there is no borrow.
//!
//! The static functions take no hold; they need the camera subsystem to be initialized, and fail otherwise, with the
//! reason in SDL_GetError.
//!
//! @warning    A raw SDL_CloseCamera on get() is not detected.
//! @warning    Never adopt a camera that another Camera owns.
//! @warning    release disowns every copy, and letting go of the last hold quits the camera subsystem, which closes and
//!             frees the released camera.
//! @warning    The ID in getProperties() is dead after the device was closed and reopened; it is never reset.
//! @warning    A raw SDL_QuitSubSystem(SDL_INIT_CAMERA) not balanced by an init frees cameras under their owners.
//! @see SDL_Camera, SDL_CloseCamera
class Camera
{
  public:
    class Frame;

    //! Makes an empty Camera.
    Camera() noexcept = default;

    //! Takes ownership of an open camera, and holds the camera subsystem.
    explicit Camera(SDL_Camera *camera) noexcept;

    //! Opens a camera.
    //!
    //! @see SDL_OpenCamera
    [[nodiscard]] static Camera open(SDL_CameraID id, SDL_CameraSpec const *spec = nullptr) noexcept;

    //! Lets go of this copy.
    //!
    //! The last copy closes the camera, and then the subsystem hold is let go.
    //!
    //! @see SDL_CloseCamera
    ~Camera() = default;

    //! Copy constructor. The copy shares the open camera.
    //!
    //! @param	other	The Camera to copy
    Camera(Camera const &other) noexcept = default;

    //! Copy-assignment operator.
    Camera &operator=(Camera const &other) noexcept;

    //! Move constructor.
    Camera(Camera &&other) noexcept;

    //! Move-assignment operator.
    Camera &operator=(Camera &&other) noexcept;

    //! Returns the camera, or nullptr if there is none or SDL_Quit ran.
    SDL_Camera *get() const noexcept;

    //! Returns true if a camera is available (see get).
    //!
    //! @return true if get() is not nullptr.
    explicit operator bool() const noexcept
    {
        return get() != nullptr;
    }

    //! Gives up the camera and returns it, or nullptr if there is none.
    SDL_Camera *release() noexcept;

    //! Gains ownership of a new camera, letting go of the old one.
    void reset(SDL_Camera *camera = nullptr) noexcept;

    //! Exchanges two Cameras.
    void swap(Camera &other) noexcept;

    //! Exchanges two Cameras. Found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param	a,b		The Cameras to exchange
    friend void swap(Camera &a, Camera &b) noexcept
    {
        a.swap(b);
    }

    //! Returns the ID of the camera's device.
    //!
    //! @see SDL_GetCameraID
    SDL_CameraID getID() const noexcept;

    //! Gets the format the camera produces.
    //!
    //! @see SDL_GetCameraFormat
    bool getFormat(SDL_CameraSpec &spec) const noexcept;

    //! Returns the camera's properties as a borrowed Properties.
    //!
    //! @see SDL_GetCameraProperties
    Properties getProperties() const noexcept;

    //! Returns the permission state of the camera.
    //!
    //! @see SDL_GetCameraPermissionState
    SDL_CameraPermissionState getPermissionState() const noexcept;

    //! Acquires the oldest ready frame.
    //!
    //! @see SDL_AcquireCameraFrame
    [[nodiscard]] Frame acquireFrame() const &;

    //! Not allowed: a temporary Camera cannot acquire a frame.
    Frame acquireFrame() const && = delete;

    //! Returns the number of camera drivers built into SDL.
    //!
    //! @see SDL_GetNumCameraDrivers
    static int getNumDrivers() noexcept;

    //! Returns the name of a camera driver built into SDL.
    //!
    //! @see SDL_GetCameraDriver
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the current camera driver.
    //!
    //! @see SDL_GetCurrentCameraDriver
    static char const *getCurrentDriver() noexcept;

    //! Returns the IDs of the connected cameras.
    //!
    //! @see SDL_GetCameras
    static std::vector<SDL_CameraID> getAll() noexcept;

    //! Returns the formats a camera supports.
    //!
    //! @see SDL_GetCameraSupportedFormats
    static std::vector<SDL_CameraSpec> getSupportedFormatsForID(SDL_CameraID id) noexcept;

    //! Returns the name of a camera.
    //!
    //! @see SDL_GetCameraName
    static std::string getNameForID(SDL_CameraID id) noexcept;

    //! Returns the position of a camera.
    //!
    //! @see SDL_GetCameraPosition
    static SDL_CameraPosition getPositionForID(SDL_CameraID id) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_;        // The subsystem hold; outlives shared_.
    std::shared_ptr<detail::SharedBlock<SDL_Camera>> shared_; // The share of the open camera.
};

//! A camera frame on loan, returned to the camera when the Frame ends.
//!
//! A Frame is move-only. It keeps a copy of its Camera, because closing a camera destroys its frame surfaces. When it
//! ends (destructor, reset or move assignment over it), every copy of its surface() reads as empty and the frame is
//! returned once. After SDL_Quit it makes no SDL call. An empty Frame has no surface.
//!
//! @warning    The borrowed frame Surface must not be shared (Surface::share), destroyed or used after the Frame ends.
//! @warning    Every Surface::Lock on the frame Surface must end before the Frame does.
//! @see SDL_ReleaseCameraFrame
class Camera::Frame
{
  public:
    //! Makes an empty Frame.
    Frame() noexcept = default;

    //! Returns the frame to the camera.
    //!
    //! @see SDL_ReleaseCameraFrame
    ~Frame();

    //! Not allowed: a Frame can be moved but not copied.
    Frame(Frame const &) = delete;

    //! Not allowed: a Frame can be moved but not copied.
    Frame &operator=(Frame const &) = delete;

    //! Move constructor.
    Frame(Frame &&other) noexcept;

    //! Move-assignment operator; returns this frame to the camera first.
    Frame &operator=(Frame &&other) noexcept;

    //! Returns true if the Frame holds a frame of an open camera.
    explicit operator bool() const noexcept;

    //! Returns the frame's surface as a borrowed Surface.
    Surface surface() const noexcept;

    //! Returns the time the frame was captured, in nanoseconds.
    Uint64 getTimestamp() const noexcept;

    //! Copies the frame into a Surface that outlives it.
    [[nodiscard]] Surface copy() const;

    //! Returns the frame to the camera and leaves the Frame empty.
    //!
    //! @see SDL_ReleaseCameraFrame
    void reset() noexcept;

  private:
    friend class Camera;

    // Makes a Frame from its camera, its borrowed frame surface and its capture time in nanoseconds.
    Frame(Camera camera, Surface surface, Uint64 timestamp) noexcept;

    Camera camera_;        // A share that keeps the camera open.
    Surface surface_;      // The borrowed frame surface.
    Uint64 timestamp_ = 0; // The capture time in nanoseconds.
};

} // namespace Sdlx
