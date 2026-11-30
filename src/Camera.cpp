#include "Camera.h"

#include "ErrorSaver.h"
#include "Lifetime.h"
#include "Take.h"

#include <new>
#include <utility>

namespace Sdlx
{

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

Camera &Camera::operator=(Camera const &other) noexcept
{
    Camera copy(other);
    swap(copy);
    return *this;
}

Camera::Camera(Camera &&other) noexcept : hold_(std::move(other.hold_)), shared_(std::move(other.shared_))
{
}

Camera &Camera::operator=(Camera &&other) noexcept
{
    if (this != &other)
    {
        Camera moved(std::move(other));
        swap(moved);
    }
    return *this;
}

SDL_Camera *Camera::get() const noexcept
{
    return detail::sharedGet(shared_);
}

SDL_Camera *Camera::release() noexcept
{
    SDL_Camera *result = get();
    detail::sharedRelease(shared_);
    hold_.reset();
    return result;
}

void Camera::reset(SDL_Camera *camera /* = nullptr */) noexcept
{
    if (camera != nullptr && camera == get())
    {
        return;
    }
    Camera adopted(camera);
    swap(adopted);
}

void Camera::swap(Camera &other) noexcept
{
    hold_.swap(other.hold_);
    shared_.swap(other.shared_);
}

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

int Camera::getNumDrivers() noexcept
{
    return SDL_GetNumCameraDrivers();
}

char const *Camera::getDriverName(int index) noexcept
{
    if (index < 0 || index >= SDL_GetNumCameraDrivers())
    {
        SDL_InvalidParamError("index");
        return nullptr;
    }
    return SDL_GetCameraDriver(index);
}

char const *Camera::getCurrentDriver() noexcept
{
    return SDL_GetCurrentCameraDriver();
}

std::vector<SDL_CameraID> Camera::getAll() noexcept
{
    int count = 0;
    return detail::takeArray(SDL_GetCameras(&count), count);
}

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

Camera::Frame::Frame(Frame &&other) noexcept
    : camera_(std::move(other.camera_)), surface_(std::move(other.surface_)),
      timestamp_(std::exchange(other.timestamp_, 0))
{
}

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

Camera::Frame::operator bool() const noexcept
{
    return surface_.get() != nullptr && camera_.get() != nullptr;
}

Surface Camera::Frame::surface() const noexcept
{
    return surface_;
}

Uint64 Camera::Frame::getTimestamp() const noexcept
{
    return timestamp_;
}

Surface Camera::Frame::copy() const
{
    if (!*this)
    {
        SDL_InvalidParamError("frame");
        return Surface();
    }
    return surface_.clone();
}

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
