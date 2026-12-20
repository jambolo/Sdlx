#include "Camera.h"

#include "ErrorSaver.h"
#include "Lifetime.h"
#include "Take.h"

#include <chrono>
#include <cstdint>
#include <new>
#include <utility>

namespace Sdlx {

//! @details The Camera closes the camera when its last copy is destroyed, and keeps the camera subsystem initialized
//! until then. With nullptr, the Camera is empty.
//!
//! On failure (when the camera subsystem cannot be kept initialized, for example), the camera is closed and the Camera
//! is empty; call SDL_GetError for the reason.
//!
//! @param camera The open camera to own, from SDL_OpenCamera, or nullptr
//! @warning   Do not call SDL_CloseCamera on the camera afterward, and do not give it to a second Camera; copy this
//!            Camera instead.
// A camera cannot be observed (SDL never resets a closed camera's properties ID), so a Camera has no borrow.
Camera::Camera(SDL_Camera *camera) noexcept {
    if (camera == nullptr) {
        return;
    }
    detail::SubsystemHold hold(SDL_INIT_CAMERA);
    if (!hold) {
        ErrorSaver saver;
        SDL_CloseCamera(camera);
        return;
    }
    detail::Shared<SDL_Camera> shared(camera, SDL_CloseCamera);
    if (!shared) {
        ErrorSaver saver;
        hold.reset();
        return;
    }
    hold_ = std::move(hold);
    shared_ = std::move(shared);
}

//! @details If the device cannot produce the requested format directly, the frames are converted to it, which costs
//! time; getSupportedFormatsForID lists the formats that need no conversion. On some systems the camera gives no frames
//! until the user approves access to it (see getPermissionState), which may happen at once or much later.
//!
//! The camera subsystem is initialized if it isn't already, and stays initialized while the Camera or a copy of it
//! exists. A device can be open only once: opening a device that is already open fails. On failure the Camera is
//! empty; call SDL_GetError for the reason.
//!
//! @param id The ID of the device, from getAll
//! @param spec The format to request, or nullptr to have a format chosen (see getFormat)
//! @return The open camera, or an empty Camera on failure.
Camera Camera::open(SDL_CameraID id, SDL_CameraSpec const *spec /* = nullptr */) noexcept {
    Camera result;
    detail::SubsystemHold hold(SDL_INIT_CAMERA);
    if (!hold) {
        return result;
    }
    SDL_Camera *camera = SDL_OpenCamera(id, spec);
    if (camera == nullptr) {
        ErrorSaver saver;
        hold.reset();
        return result;
    }
    detail::Shared<SDL_Camera> shared(camera, SDL_CloseCamera);
    if (!shared) {
        ErrorSaver saver;
        hold.reset();
        return result;
    }
    result.hold_ = std::move(hold);
    result.shared_ = std::move(shared);
    return result;
}

//! @details Afterward this Camera shares the camera of other, or is empty if other is. The camera it had before is
//! closed if no other Camera shares it, as the destructor does.
//!
//! @param other The Camera to copy
//! @return This Camera.
Camera &Camera::operator=(Camera const &other) noexcept {
    Camera copy(other);
    swap(copy);
    return *this;
}

//! @details The new Camera takes over the camera of other, and other is left empty.
//!
//! @param other The Camera to move from
Camera::Camera(Camera &&other) noexcept : hold_(std::move(other.hold_)), shared_(std::move(other.shared_)) {}

//! @details This Camera takes over the camera of other, and other is left empty. The camera this Camera had before is
//! closed if no other Camera shares it, as the destructor does.
//!
//! @param other The Camera to move from
//! @return This Camera.
Camera &Camera::operator=(Camera &&other) noexcept {
    if (this != &other) {
        Camera moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details Use the pointer for SDL functions that Camera doesn't provide. It stays owned by the Camera.
//!
//! @return The camera, or nullptr if the Camera is empty.
//! @warning   Do not call SDL_CloseCamera on the pointer.
SDL_Camera *Camera::get() const noexcept { return detail::sharedGet(shared_); }

//! @details The caller becomes responsible for closing the camera with SDL_CloseCamera, and the Camera is left empty.
//! No other Camera that shared the camera will close it either; they still hold it, so do not use them after the
//! caller closes it.
//!
//! The Camera stops keeping the camera subsystem initialized. If nothing else keeps it initialized, it quits at once,
//! which closes the released camera.
//!
//! @return The camera, or nullptr if the Camera was empty.
//! @warning   Keep the camera subsystem initialized (with a Subsystem, for example) while the released camera is used.
SDL_Camera *Camera::release() noexcept {
    SDL_Camera *result = get();
    detail::sharedRelease(shared_);
    hold_.reset();
    return result;
}

//! @details The Camera takes ownership of the new camera, as the constructor that takes a camera does. The camera it
//! had before is closed if no other Camera shares it, as the destructor does. Resetting a Camera to the camera it
//! already holds does nothing.
//!
//! @param camera The open camera to own, or nullptr to make the Camera empty
//! @warning   Do not call SDL_CloseCamera on the new camera afterward, and do not give it to a second Camera.
void Camera::reset(SDL_Camera *camera /* = nullptr */) noexcept {
    if (camera != nullptr && camera == get()) {
        return;
    }
    Camera adopted(camera);
    swap(adopted);
}

//! @details The two Cameras exchange their cameras.
//!
//! @param other The Camera to exchange with
void Camera::swap(Camera &other) noexcept {
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
}

//! @details It is the ID that open was given, which getNameForID and the other functions that take an ID accept.
//!
//! @return The device ID, or 0 on failure (the Camera is empty, for example); call SDL_GetError for the reason.
SDL_CameraID Camera::getID() const noexcept {
    SDL_Camera *camera = get();
    if (camera == nullptr) {
        SDL_InvalidParamError("camera");
        return 0;
    }
    return SDL_GetCameraID(camera);
}

//! @details It is the format of the frames that acquireFrame gives: the one requested at open, or the one chosen if
//! none was requested. It fails until the user has approved access to the camera, and if the Camera is empty.
//!
//! @param spec Receives the format; zeroed on failure
//! @return true on success, false on failure; call SDL_GetError for the reason.
bool Camera::getFormat(SDL_CameraSpec &spec) const noexcept {
    SDL_Camera *camera = get();
    if (camera == nullptr) {
        SDL_zero(spec);
        return SDL_InvalidParamError("camera");
    }
    return SDL_GetCameraFormat(camera, &spec);
}

//! @details The properties belong to the camera; the returned Properties does not destroy them.
//!
//! @return The properties, or an empty Properties on failure (the Camera is empty, for example); call SDL_GetError for
//!         the reason.
//! @warning   Once a device has been closed and opened again, the properties returned for it no longer work, even from
//!            the new Camera.
Properties Camera::getProperties() const noexcept {
    SDL_Camera *camera = get();
    if (camera == nullptr) {
        SDL_InvalidParamError("camera");
        return Properties::borrow(0);
    }
    return Properties::borrow(SDL_GetCameraProperties(camera));
}

//! @details On some systems the user must approve access to the camera, and the camera gives no frames until then.
//! The answer can come at once or much later; Event::Type::CAMERA_DEVICE_APPROVED or Event::Type::CAMERA_DEVICE_DENIED
//! is sent when it does.
//!
//! @return Camera::PermissionState::PENDING while the user has not answered, Camera::PermissionState::APPROVED
//!         or Camera::PermissionState::DENIED after; Camera::PermissionState::DENIED on failure (the Camera is
//!         empty, for example).
Camera::PermissionState Camera::getPermissionState() const noexcept {
    SDL_Camera *camera = get();
    if (camera == nullptr) {
        SDL_InvalidParamError("camera");
        return Camera::PermissionState::DENIED;
    }
    return static_cast<Camera::PermissionState>(SDL_GetCameraPermissionState(camera));
}

//! @details It never waits: call it regularly (once per rendered frame, for example) to get the frames as they
//! arrive. The Frame lends the image until it ends, then gives the frame back to the camera (see Frame). Several Frames
//! may exist at once, but end each one soon, or the camera may stop delivering frames:
//!
//! @code{.cpp}
//! Camera::Frame frame = camera.acquireFrame();
//! if (frame) // texture is a streaming texture of the camera's format and size
//!     texture.update(nullptr, frame.surface().get()->pixels, frame.surface().get()->pitch);
//! else if (*SDL_GetError() != '\0')
//!     SDL_Log("No frame: %s", SDL_GetError());
//! @endcode
//!
//! The Frame is empty when no frame is ready, and SDL_GetError is then empty. It is also empty until the user has
//! approved access to the camera (see getPermissionState), if the Camera is empty, and on other failures; SDL_GetError
//! then gives the reason.
//!
//! @return The frame, or an empty Frame.
Camera::Frame Camera::acquireFrame() const & {
    SDL_Camera *camera = get();
    if (!camera) {
        SDL_InvalidParamError("camera");
        return Frame();
    }
    SDL_ClearError();
    std::uint64_t timestamp = 0;
    SDL_Surface *frame = SDL_AcquireCameraFrame(camera, &timestamp);
    if (!frame) {
        return Frame();
    }
    Surface borrowed = Surface::borrow(frame);
    if (!borrowed) {
        {
            ErrorSaver saver;
            SDL_ReleaseCameraFrame(camera, frame);
        }
        return Frame();
    }
    return Frame(*this, std::move(borrowed),
                 std::chrono::nanoseconds(static_cast<std::chrono::nanoseconds::rep>(timestamp)));
}

//! @details The drivers are the ones this build of SDL can use, whether or not they work on this system. It needs no
//! camera subsystem.
//!
//! @return The number of drivers.
int Camera::getNumDrivers() noexcept { return SDL_GetNumCameraDrivers(); }

//! @details The names identify the drivers, for example in SDL_HINT_CAMERA_DRIVER. It needs no camera subsystem.
//!
//! @param index The index of the driver, from 0 to getNumDrivers() - 1
//! @return The name of the driver, which the caller must not free, or nullptr if the index is out of range.
char const *Camera::getDriverName(int index) noexcept {
    if (index < 0 || index >= SDL_GetNumCameraDrivers()) {
        SDL_InvalidParamError("index");
        return nullptr;
    }
    return SDL_GetCameraDriver(index);
}

//! @details The driver is chosen when the camera subsystem is initialized.
//!
//! @return The name of the driver, which the caller must not free, or nullptr if the camera subsystem is not
//!         initialized.
char const *Camera::getCurrentDriver() noexcept { return SDL_GetCurrentCameraDriver(); }

//! @details Pass an ID to open, or to the functions that describe a camera by its ID. It needs the camera subsystem to
//! be initialized.
//!
//! @return The IDs; empty if there are none, or on failure.
std::vector<SDL_CameraID> Camera::getAll() noexcept {
    int count = 0;
    return detail::takeArray(SDL_GetCameras(&count), count);
}

//! @details These are the formats the camera produces without conversion; open accepts others too, and converts. It
//! needs the camera subsystem to be initialized.
//!
//! @param id The ID of the device
//! @return The formats; empty on failure.
std::vector<SDL_CameraSpec> Camera::getSupportedFormatsForID(SDL_CameraID id) noexcept {
    int count = 0;
    SDL_CameraSpec **specs = SDL_GetCameraSupportedFormats(id, &count);
    std::vector<SDL_CameraSpec> result;
    if (specs != nullptr) {
        try {
            result.reserve(static_cast<size_t>(count));
            for (int i = 0; i < count; ++i) {
                result.push_back(*specs[i]);
            }
        } catch (std::bad_alloc const &) {
            SDL_OutOfMemory();
            result.clear();
        }
    }
    SDL_free(specs);
    return result;
}

//! @details The name is suitable to show to the user. It needs the camera subsystem to be initialized.
//!
//! @param id The ID of the device
//! @return The name, or an empty string on failure.
std::string Camera::getNameForID(SDL_CameraID id) noexcept {
    char const *name = SDL_GetCameraName(id);
    if (name == nullptr) {
        return std::string();
    }
    try {
        return std::string(name);
    } catch (std::bad_alloc const &) {
        SDL_OutOfMemory();
        return std::string();
    }
}

//! @details The position tells a front-facing camera from a back-facing one, on devices such as phones. It needs the
//! camera subsystem to be initialized.
//!
//! @param id The ID of the device
//! @return The position; Camera::Position::UNKNOWN if the camera has no known position, or on failure.
Camera::Position Camera::getPositionForID(SDL_CameraID id) noexcept {
    return static_cast<Camera::Position>(SDL_GetCameraPosition(id));
}

Camera::Frame::Frame(Camera camera, Surface surface, std::chrono::nanoseconds timestamp) noexcept
    : camera_(std::move(camera)), surface_(std::move(surface)), timestamp_(timestamp) {}

//! @details If the Frame holds a frame, it gives the frame back to the camera, as reset does, and the Surface from
//! surface() becomes empty, with every copy of it.
Camera::Frame::~Frame() { reset(); }

//! @details The new Frame takes over the frame of other, and other is left empty. The Surface from surface() stays
//! valid.
//!
//! @param other The Frame to move from
Camera::Frame::Frame(Frame &&other) noexcept
    : camera_(std::move(other.camera_)), surface_(std::move(other.surface_)),
      timestamp_(std::exchange(other.timestamp_, std::chrono::nanoseconds::zero())) {}

//! @details The frame this Frame held is given back to the camera first, as reset does. Then this Frame takes over the
//! frame of other, and other is left empty.
//!
//! @param other The Frame to move from
//! @return This Frame.
Camera::Frame &Camera::Frame::operator=(Frame &&other) noexcept {
    if (this != &other) {
        reset();
        camera_ = std::move(other.camera_);
        surface_ = std::move(other.surface_);
        timestamp_ = std::exchange(other.timestamp_, std::chrono::nanoseconds::zero());
    }
    return *this;
}

//! @details A Frame is empty if it was default-constructed, moved from or reset, if acquireFrame had no frame to give,
//! or after SDL_Quit.
//!
//! @return true if the Frame holds a frame.
Camera::Frame::operator bool() const noexcept { return surface_.get() != nullptr && camera_.get() != nullptr; }

//! @details The Surface refers to the frame's pixels, in the camera's format (see Camera::getFormat). It and every copy
//! of it become empty when the Frame ends; use copy to keep the image.
//!
//! @return The frame's image, or an empty Surface if the Frame is empty.
Surface Camera::Frame::surface() const noexcept { return surface_; }

//! @details Compare the timestamps of frames to learn the real frame rate, or to pace or synchronize the frames.
//!
//! @return The capture time, or a duration of 0 if the Frame is empty.
std::chrono::nanoseconds Camera::Frame::getTimestamp() const noexcept { return timestamp_; }

//! @details The new Surface has pixels of its own, and stays valid after the Frame ends.
//!
//! @return The copy, or an empty Surface on failure (the Frame is empty, for example); call SDL_GetError for the
//!         reason.
Surface Camera::Frame::copy() const {
    if (!*this) {
        SDL_InvalidParamError("frame");
        return Surface();
    }
    return surface_.clone();
}

//! @details The Frame is left empty, and the Surface from surface() becomes empty, with every copy of it. The camera
//! can then reuse the frame. An empty Frame does nothing.
// The observation of the frame surface ends before SDL_ReleaseCameraFrame, because SDL puts the surface back for
// reuse instead of destroying it, and a later acquire, maybe on another thread, gets the same pointer.
void Camera::Frame::reset() noexcept {
    SDL_Surface *frame = surface_.get();
    SDL_Camera *camera = camera_.get();
    if (frame && camera) {
        detail::endObservation(SDL_GetSurfaceProperties(frame));
        SDL_ReleaseCameraFrame(camera, frame);
    }
    surface_.reset();
    timestamp_ = std::chrono::nanoseconds::zero();
    camera_.reset();
}

} // namespace Sdlx
