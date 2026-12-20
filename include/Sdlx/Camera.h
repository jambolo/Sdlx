// A camera opened by ID, with a guard that returns each acquired frame, and enumeration and queries by ID.

#pragma once

#include "Properties.h"
#include "Surface.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace Sdlx {

namespace detail {
template <typename T> struct SharedBlock;
struct SubsystemHoldState;
} // namespace detail

//! An open camera that captures video frames.
//!
//! Open a camera with open, using an ID from getAll, then get its frames with acquireFrame as they arrive. Each frame
//! comes as a Camera::Frame, which lends the image until the Frame ends. On some systems the user must approve access
//! to the camera first, and the camera gives no frames until then: watch for Event::Type::CAMERA_DEVICE_APPROVED and
//! Event::Type::CAMERA_DEVICE_DENIED, which the event pump delivers, or check getPermissionState. The static functions
//! list the cameras and drivers, and describe a camera by its ID before it is opened.
//!
//! Copies of a Camera share one open camera, which is closed with the last copy. A device can be open only once, so
//! opening a device that is already open fails; copy the Camera to use it in several places. A Camera keeps the camera
//! subsystem initialized (initializing it if needed) while it exists. A Camera always owns its camera: there is no
//! borrow.
//!
//! After SDL_Quit, which closes every camera, every Camera is empty: get returns nullptr and its functions fail. A
//! default-constructed or moved-from Camera, or one whose camera failed to open, is empty too.
//!
//! Functions report failure with false, 0, an empty result or a failure value named in their description; call
//! SDL_GetError for the reason. The static functions need the camera subsystem to be initialized, except
//! getNumDrivers and getDriverName, and none of them initializes it.
//!
//! get returns the SDL_Camera, for SDL functions that Camera doesn't provide.
//!
//! @warning    Do not call SDL_CloseCamera on the pointer that get returns, and do not give it to a second Camera; copy
//!             the Camera instead.
//! @warning    Do not call SDL_QuitSubSystem(SDL_INIT_CAMERA) without a matching SDL_InitSubSystem: it would close the
//!             cameras while their Cameras still hold them.
//! @see SDL_Camera, SDL_CloseCamera
class Camera {
  public:
    //! Whether the user has allowed access to a camera.
    //!
    //! @see SDL_CameraPermissionState
    enum class PermissionState : std::underlying_type_t<SDL_CameraPermissionState> {
        //! The user denied access.
        DENIED = SDL_CAMERA_PERMISSION_STATE_DENIED,
        //! The user has not answered yet.
        PENDING = SDL_CAMERA_PERMISSION_STATE_PENDING,
        //! The user allowed access.
        APPROVED = SDL_CAMERA_PERMISSION_STATE_APPROVED,
    };

    //! Where a camera faces on its device.
    //!
    //! @see SDL_CameraPosition
    enum class Position : std::underlying_type_t<SDL_CameraPosition> {
        //! The position is not known.
        UNKNOWN = SDL_CAMERA_POSITION_UNKNOWN,
        //! The camera faces the user.
        FRONT_FACING = SDL_CAMERA_POSITION_FRONT_FACING,
        //! The camera faces away from the user.
        BACK_FACING = SDL_CAMERA_POSITION_BACK_FACING,
    };

    class Frame;

    Camera() noexcept = default;

    //! Takes ownership of an open camera.
    //!
    //! @see SDL_CloseCamera
    explicit Camera(SDL_Camera *camera) noexcept;

    //! Opens a camera.
    //!
    //! @see SDL_OpenCamera
    [[nodiscard]] static Camera open(SDL_CameraID id, SDL_CameraSpec const *spec = nullptr) noexcept;

    //! Destroys the Camera.
    //!
    //! The camera is closed only if no other Camera shares it. Then the Camera stops keeping the camera subsystem
    //! initialized.
    //!
    //! @see SDL_CloseCamera
    ~Camera() = default;

    //! Copies a Camera; the copies share one camera.
    Camera(Camera const &other) noexcept = default;

    //! Replaces the camera with the one another Camera holds.
    //!
    //! @see SDL_CloseCamera
    Camera &operator=(Camera const &other) noexcept;

    //! Moves a camera from another Camera.
    Camera(Camera &&other) noexcept;

    //! Replaces the camera with one moved from another Camera.
    //!
    //! @see SDL_CloseCamera
    Camera &operator=(Camera &&other) noexcept;

    //! Returns the camera.
    SDL_Camera *get() const noexcept;

    //! Tests whether the Camera holds a camera.
    //!
    //! A Camera is empty if it was default-constructed, moved from, released or reset to nullptr, if its camera failed
    //! to open, or after SDL_Quit.
    //!
    //! @return true if the Camera holds a camera.
    explicit operator bool() const noexcept { return get() != nullptr; }

    //! Gives up the camera without closing it.
    SDL_Camera *release() noexcept;

    //! Replaces the camera with another.
    //!
    //! @see SDL_CloseCamera
    void reset(SDL_Camera *camera = nullptr) noexcept;

    //! Exchanges cameras with another Camera.
    void swap(Camera &other) noexcept;

    //! Exchanges two Cameras.
    //!
    //! It does what a.swap(b) does. It is found by argument-dependent lookup, so call it unqualified:
    //! `using std::swap; swap(a, b);`
    //!
    //! @param a,b The Cameras to exchange
    friend void swap(Camera &a, Camera &b) noexcept { a.swap(b); }

    //! Returns the ID of the camera's device.
    //!
    //! @see SDL_GetCameraID
    SDL_CameraID getID() const noexcept;

    //! Gets the format of the camera's frames.
    //!
    //! @see SDL_GetCameraFormat
    bool getFormat(SDL_CameraSpec &spec) const noexcept;

    //! Returns the camera's properties.
    //!
    //! @see SDL_GetCameraProperties
    Properties getProperties() const noexcept;

    //! Returns whether the user has approved access to the camera.
    //!
    //! @see SDL_GetCameraPermissionState
    PermissionState getPermissionState() const noexcept;

    //! Acquires the oldest frame that is ready.
    //!
    //! @see SDL_AcquireCameraFrame
    [[nodiscard]] Frame acquireFrame() const &;

    //! Not allowed: a temporary Camera cannot acquire a frame.
    Frame acquireFrame() const && = delete;

    //! Returns the number of built-in camera drivers.
    //!
    //! @see SDL_GetNumCameraDrivers
    static int getNumDrivers() noexcept;

    //! Returns the name of a built-in camera driver.
    //!
    //! @see SDL_GetCameraDriver
    static char const *getDriverName(int index) noexcept;

    //! Returns the name of the camera driver in use.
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
    static Position getPositionForID(SDL_CameraID id) noexcept;

  private:
    std::shared_ptr<detail::SubsystemHoldState> hold_;        // The subsystem hold; outlives shared_.
    std::shared_ptr<detail::SharedBlock<SDL_Camera>> shared_; // The share of the open camera.
};

//! A video frame lent by a Camera until the Frame ends.
//!
//! Camera::acquireFrame gives a Frame. Its image is surface(), a Surface that can be read, drawn or turned into a
//! Texture while the Frame exists. When the Frame ends, the frame goes back to the camera for reuse, and the Surface
//! from surface() becomes empty, with every copy of it; copy gives a Surface with pixels of its own to keep. A camera
//! may stop delivering frames while too many are out, so end each Frame as soon as it is used:
//!
//! @code{.cpp}
//! Surface image;
//! Surface snapshot;
//! {
//!     Camera::Frame frame = camera.acquireFrame();
//!     if (frame)
//!     {
//!         image = frame.surface(); // refers to the frame's pixels
//!         snapshot = frame.copy(); // has pixels of its own
//!     }
//! } // the frame goes back to the camera here: image is now empty, snapshot is not
//! @endcode
//!
//! acquireFrame gives an empty Frame until the user has approved access to the camera (see
//! Camera::getPermissionState).
//!
//! A Frame is move-only. It keeps its camera open while it exists, even if every Camera that shared the camera is
//! destroyed. A Frame ends when it is destroyed, reset or assigned over. A default-constructed or moved-from Frame is
//! empty, and so is every Frame after SDL_Quit.
//!
//! @warning    Do not pass the pointer from surface().get() to Surface::share or SDL_DestroySurface, and do not use it
//!             after the Frame ends.
//! @warning    End every Surface::Lock on the frame's Surface before the Frame ends.
//! @see SDL_ReleaseCameraFrame
class Camera::Frame {
  public:
    Frame() noexcept = default;

    //! Destroys the Frame.
    //!
    //! @see SDL_ReleaseCameraFrame
    ~Frame();

    Frame(Frame const &) = delete;

    //! Not allowed: a Frame can be moved but not copied.
    Frame &operator=(Frame const &) = delete;

    //! Moves a frame from another Frame.
    Frame(Frame &&other) noexcept;

    //! Replaces the frame with one moved from another Frame.
    //!
    //! @see SDL_ReleaseCameraFrame
    Frame &operator=(Frame &&other) noexcept;

    //! Tests whether the Frame holds a frame.
    explicit operator bool() const noexcept;

    //! Returns the frame's image.
    Surface surface() const noexcept;

    //! Returns the time the frame was captured.
    std::chrono::nanoseconds getTimestamp() const noexcept;

    //! Copies the frame's image into a Surface of its own.
    [[nodiscard]] Surface copy() const;

    //! Gives the frame back to the camera.
    //!
    //! @see SDL_ReleaseCameraFrame
    void reset() noexcept;

  private:
    friend class Camera;

    // Makes a Frame from its camera, its borrowed frame surface and its capture time.
    Frame(Camera camera, Surface surface, std::chrono::nanoseconds timestamp) noexcept;

    Camera camera_;                         // A share that keeps the camera open.
    Surface surface_;                       // The borrowed frame surface.
    std::chrono::nanoseconds timestamp_{0}; // The capture time.
};

} // namespace Sdlx
