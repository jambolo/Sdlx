#include "Camera.h"

#include "ErrorSaver.h"
#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx
{

//! @details If the subsystem cannot be held, the camera is closed and the Camera is empty, keeping the error.
//!
//! @param	camera	The camera to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseCamera.
//! @see SDL_CloseCamera
// A camera cannot be observed (SDL never resets a closed camera's properties ID), so a Camera has no borrow.
Camera::Camera(SDL_Camera *camera) noexcept
{
    if (camera == nullptr)
    {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_CAMERA);
    if (!hold)
    {
        ErrorSaver saver;
        SDL_CloseCamera(camera);
        return;
    }
    detail::Shared<SDL_Camera> shared(camera, SDL_CloseCamera);
    if (!shared)
    {
        ErrorSaver saver;
        hold.reset();
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

//! @details Initializes the camera subsystem if needed and holds it while any copy exists. On failure the Camera is
//! empty; call SDL_GetError for the reason.
//!
//! @param	id		The ID of the device, from getAll
//! @param	spec	The format to request, or nullptr to have a format chosen
//! @return The open camera, or an empty Camera on failure.
Camera Camera::open(SDL_CameraID id, SDL_CameraSpec const *spec /* = nullptr */) noexcept
{
    Camera result;
    detail::SubsystemHold hold(SDL_INIT_CAMERA);
    if (!hold)
    {
        return result;
    }
    SDL_Camera *camera = SDL_OpenCamera(id, spec);
    if (camera == nullptr)
    {
        ErrorSaver saver;
        hold.reset();
        return result;
    }
    detail::Shared<SDL_Camera> shared(camera, SDL_CloseCamera);
    if (!shared)
    {
        ErrorSaver saver;
        hold.reset();
        return result;
    }
    result.hold_ = std::move(hold);
    result.shared_ = std::move(shared);
    return result;
}

//! @details The camera this Camera shared is let go of, as the destructor does.
//!
//! @param	other	The Camera to copy
//! @return This Camera.
Camera &Camera::operator=(Camera const &other) noexcept
{
    Camera copy(other);
    swap(copy);
    return *this;
}

//! @param	other	The Camera to move from; it is left empty
Camera::Camera(Camera &&other) noexcept : hold_(std::move(other.hold_)), shared_(std::move(other.shared_))
{
}

//! @details The camera this Camera shared is let go of, as the destructor does.
//!
//! @param	other	The Camera to move from; it is left empty
//! @return This Camera.
Camera &Camera::operator=(Camera &&other) noexcept
{
    if (this != &other)
    {
        Camera moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @return The camera.
//! @note   The returned pointer is borrowed. Do not call SDL_CloseCamera on it.
SDL_Camera *Camera::get() const noexcept
{
    return detail::sharedGet(shared_);
}

//! @return The camera.
//! @warning   Ownership passes to the caller for EVERY copy: none closes it.
//! @warning   Letting go of the last hold quits the camera subsystem, which closes and frees the camera.
SDL_Camera *Camera::release() noexcept
{
    SDL_Camera *result = get();
    detail::sharedRelease(shared_);
    hold_.reset();
    return result;
}

//! @details The last copy of the old camera closes it. Resetting to the camera this Camera already holds does nothing.
//!
//! @param	camera	The camera to own. It may be nullptr.
//! @warning   Ownership is transferred. Do not call SDL_CloseCamera.
//! @see SDL_CloseCamera
void Camera::reset(SDL_Camera *camera /* = nullptr */) noexcept
{
    if (camera != nullptr && camera == get())
    {
        return;
    }
    Camera adopted(camera);
    swap(adopted);
}

//! @param	other	The Camera to exchange with
void Camera::swap(Camera &other) noexcept
{
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
}

//! @return The device ID, or 0 on failure (for example, when empty: "Parameter 'camera' is invalid"); call
//!         SDL_GetError for the reason.
SDL_CameraID Camera::getID() const noexcept
{
    SDL_Camera *camera = get();
    if (camera == nullptr)
    {
        SDL_InvalidParamError("camera");
        return 0;
    }
    return SDL_GetCameraID(camera);
}

//! @details It fails until the permission is approved. An empty Camera fails with "Parameter 'camera' is invalid".
//!
//! @param	spec	Receives the format; zeroed on failure
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Camera::getFormat(SDL_CameraSpec &spec) const noexcept
{
    SDL_Camera *camera = get();
    if (camera == nullptr)
    {
        SDL_zero(spec);
        return SDL_InvalidParamError("camera");
    }
    return SDL_GetCameraFormat(camera, &spec);
}

//! @return The properties, or an empty Properties on failure (for example, when empty: "Parameter 'camera' is
//!         invalid").
//! @warning   The ID is dead after the device was closed and reopened.
Properties Camera::getProperties() const noexcept
{
    SDL_Camera *camera = get();
    if (camera == nullptr)
    {
        SDL_InvalidParamError("camera");
        return Properties::borrow(0);
    }
    return Properties::borrow(SDL_GetCameraProperties(camera));
}

//! @return The permission state, or SDL_CAMERA_PERMISSION_STATE_DENIED on failure (for example, when empty:
//!         "Parameter 'camera' is invalid").
SDL_CameraPermissionState Camera::getPermissionState() const noexcept
{
    SDL_Camera *camera = get();
    if (camera == nullptr)
    {
        SDL_InvalidParamError("camera");
        return SDL_CAMERA_PERMISSION_STATE_DENIED;
    }
    return SDL_GetCameraPermissionState(camera);
}

//! @details The Frame returns the frame to the camera when it ends. Several frames may be held. The Frame is empty when
//! no frame is ready (SDL_GetError is then empty), with "Camera permission has not been granted" until the permission
//! is approved, or on another failure (SDL_GetError tells why). An empty Camera fails with "Parameter 'camera' is
//! invalid".
//!
//! @return The frame.
Camera::Frame Camera::acquireFrame() const &
{
    SDL_Camera *camera = get();
    if (!camera)
    {
        SDL_InvalidParamError("camera");
        return Frame();
    }
    SDL_ClearError();
    Uint64 timestamp = 0;
    SDL_Surface *frame = SDL_AcquireCameraFrame(camera, &timestamp);
    if (!frame)
    {
        return Frame();
    }
    Surface borrowed = Surface::borrow(frame);
    if (!borrowed)
    {
        {
            ErrorSaver saver;
            SDL_ReleaseCameraFrame(camera, frame);
        }
        return Frame();
    }
    return Frame(*this, std::move(borrowed), timestamp);
}

//! @details It needs no hold.
//!
//! @return The number of drivers.
int Camera::getNumDrivers() noexcept
{
    return SDL_GetNumCameraDrivers();
}

//! @param	index	The index of the driver, from 0 to getNumDrivers() - 1
//! @return The name of the driver, or nullptr if the index is out of range ("Parameter 'index' is invalid").
char const *Camera::getDriverName(int index) noexcept
{
    if (index < 0 || index >= SDL_GetNumCameraDrivers())
    {
        SDL_InvalidParamError("index");
        return nullptr;
    }
    return SDL_GetCameraDriver(index);
}

//! @return The name of the driver, or nullptr if the camera subsystem is not initialized.
char const *Camera::getCurrentDriver() noexcept
{
    return SDL_GetCurrentCameraDriver();
}

//! @details It needs the camera subsystem to be initialized.
//!
//! @return The IDs; empty on failure.
std::vector<SDL_CameraID> Camera::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetCameras(&count), count);
}

//! @details It needs the camera subsystem to be initialized.
//!
//! @param	id	The ID of the device
//! @return The formats; empty on failure.
std::vector<SDL_CameraSpec> Camera::getSupportedFormatsForID(SDL_CameraID id) noexcept
{
    int count = 0;
    SDL_CameraSpec **specs = SDL_GetCameraSupportedFormats(id, &count);
    std::vector<SDL_CameraSpec> result;
    if (specs != nullptr)
    {
        try
        {
            result.reserve(static_cast<size_t>(count));
            for (int i = 0; i < count; ++i)
            {
                result.push_back(*specs[i]);
            }
        }
        catch (std::bad_alloc const &)
        {
            SDL_OutOfMemory();
            result.clear();
        }
    }
    SDL_free(specs);
    return result;
}

//! @param	id	The ID of the device
//! @return The name, or an empty string on failure.
std::string Camera::getNameForID(SDL_CameraID id) noexcept
{
    char const *name = SDL_GetCameraName(id);
    if (name == nullptr)
    {
        return std::string();
    }
    try
    {
        return std::string(name);
    }
    catch (std::bad_alloc const &)
    {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @param	id	The ID of the device
//! @return The position, or SDL_CAMERA_POSITION_UNKNOWN on failure.
SDL_CameraPosition Camera::getPositionForID(SDL_CameraID id) noexcept
{
    return SDL_GetCameraPosition(id);
}

Camera::Frame::Frame(Camera camera, Surface surface, Uint64 timestamp) noexcept
    : camera_(std::move(camera)), surface_(std::move(surface)), timestamp_(timestamp)
{
}

Camera::Frame::~Frame()
{
    reset();
}

//! @param	other	The Frame to move from; it is left empty
Camera::Frame::Frame(Frame &&other) noexcept
    : camera_(std::move(other.camera_)), surface_(std::move(other.surface_)),
      timestamp_(std::exchange(other.timestamp_, 0))
{
}

//! @details This frame is returned to the camera, as reset does.
//!
//! @param	other	The Frame to move from; it is left empty
//! @return This Frame.
//! @see SDL_ReleaseCameraFrame
Camera::Frame &Camera::Frame::operator=(Frame &&other) noexcept
{
    if (this != &other)
    {
        reset();
        camera_ = std::move(other.camera_);
        surface_ = std::move(other.surface_);
        timestamp_ = std::exchange(other.timestamp_, 0);
    }
    return *this;
}

//! @return true if the Frame holds a frame of an open camera.
Camera::Frame::operator bool() const noexcept
{
    return surface_.get() != nullptr && camera_.get() != nullptr;
}

//! @details Every copy reads as empty once the Frame ends.
//!
//! @return The surface, or an empty Surface if the Frame is empty.
Surface Camera::Frame::surface() const noexcept
{
    return surface_;
}

//! @return The timestamp, or 0 if the Frame is empty.
Uint64 Camera::Frame::getTimestamp() const noexcept
{
    return timestamp_;
}

//! @details An empty Frame fails with "Parameter 'frame' is invalid".
//!
//! @return The copy, or an empty Surface on failure.
Surface Camera::Frame::copy() const
{
    if (!*this)
    {
        SDL_InvalidParamError("frame");
        return Surface();
    }
    return surface_.clone();
}

//! @details Every copy of surface() reads as empty afterwards. An empty Frame, or one after SDL_Quit, makes no SDL
//! call.
// The observation of the frame surface ends before SDL_ReleaseCameraFrame, because SDL puts the surface back for
// reuse instead of destroying it, and a later acquire, maybe on another thread, gets the same pointer.
void Camera::Frame::reset() noexcept
{
    SDL_Surface *frame = surface_.get();
    SDL_Camera *camera = camera_.get();
    if (frame && camera)
    {
        detail::endObservation(SDL_GetSurfaceProperties(frame));
        SDL_ReleaseCameraFrame(camera, frame);
    }
    surface_.reset();
    timestamp_ = 0;
    camera_.reset();
}

} // namespace Sdlx
