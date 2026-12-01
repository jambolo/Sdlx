#include "GPUShader.h"

#include "GPUShaderLoad.h"

#include <utility>

namespace
{

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUShaderCreateInfo withoutPointers(SDL_GPUShaderCreateInfo info) noexcept
{
    info.code = nullptr;
    info.entrypoint = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx
{

//! @details Wraps SDL_CreateGPUShader. On failure (for example, when the device doesn't accept the code's format),
//! the GPUShader owns nothing; call SDL_GetError for the reason.
//! @param	device	The device that creates the shader (see also GPUDevice::createShader)
//! @param	info	The description of the shader: its code, format, stage, entry point, and the numbers of
//!					resources it uses, which must match the code. The drivers copy or compile the code while
//!					creating the shader, so it can be freed afterward.
GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info) : info_{}
{
    shader_ = SDL_CreateGPUShader(device.get(), &info);
    if (shader_ != nullptr)
    {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

//! @param	device	The device that created the shader
//! @param	shader	The shader to own. It may be nullptr.
//! @param	info	The description the shader was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUShader. The device must be the device that
//!            created the shader; a non-null shader with an empty device is not kept and leaks.
GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info) noexcept
    : info_{}
{
    if (shader != nullptr && device.get() != nullptr)
    {
        device_ = device;
        shader_ = shader;
        info_ = withoutPointers(info);
    }
}

//! @details Wraps SDL_CreateGPUShader. The file is `<directory>/<name>.spv` (SPIR-V), `<directory>/<name>.dxil`
//! (DXIL) or `<directory>/<name>.msl` (MSL), chosen by the format in that order of preference; an empty directory
//! means the file name alone, and a directory that ends in a slash or backslash is not given another. The entry
//! point is main, or main0 for MSL. There is no fallback: if the file of the first accepted format can't be read,
//! the load fails.
//! @param	device				The device that creates the shader
//! @param	directory			The directory of the shader files
//! @param	name				The file name without the extension
//! @param	stage				The stage of the shader
//! @param	numSamplers			The number of samplers the shader uses
//! @param	numStorageTextures	The number of storage textures the shader uses
//! @param	numStorageBuffers	The number of storage buffers the shader uses
//! @param	numUniformBuffers	The number of uniform buffers the shader uses
//! @return	The shader, or an empty GPUShader on failure; call SDL_GetError for the reason.
GPUShader GPUShader::load(GPUDevice const &device, std::string const &directory, std::string const &name,
                          SDL_GPUShaderStage stage, Uint32 numSamplers, Uint32 numStorageTextures,
                          Uint32 numStorageBuffers, Uint32 numUniformBuffers)
{
    detail::ShaderCode code;
    if (!detail::loadShaderCode(device, directory, name, code))
    {
        return GPUShader();
    }
    SDL_GPUShaderCreateInfo info{};
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    info.format = code.format;
    info.stage = stage;
    info.num_samplers = numSamplers;
    info.num_storage_textures = numStorageTextures;
    info.num_storage_buffers = numStorageBuffers;
    info.num_uniform_buffers = numUniformBuffers;
    info.props = 0;
    return GPUShader(device, info);
}

//! @details Wraps SDL_CreateGPUShader. The order is SPIR-V, DXIL, MSL, DXBC. The entry point is main, or main0 for
//! MSL.
//! @param	device				The device that creates the shader
//! @param	blobs				The code in each format; missing formats are skipped
//! @param	stage				The stage of the shader
//! @param	numSamplers			The number of samplers the shader uses
//! @param	numStorageTextures	The number of storage textures the shader uses
//! @param	numStorageBuffers	The number of storage buffers the shader uses
//! @param	numUniformBuffers	The number of uniform buffers the shader uses
//! @return	The shader, or an empty GPUShader on failure; call SDL_GetError for the reason.
GPUShader GPUShader::load(GPUDevice const &device, GPUShaderBlobs const &blobs, SDL_GPUShaderStage stage,
                          Uint32 numSamplers, Uint32 numStorageTextures, Uint32 numStorageBuffers,
                          Uint32 numUniformBuffers)
{
    detail::ShaderCode code;
    if (!detail::selectShaderCode(device, blobs, code))
    {
        return GPUShader();
    }
    SDL_GPUShaderCreateInfo info{};
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    info.format = code.format;
    info.stage = stage;
    info.num_samplers = numSamplers;
    info.num_storage_textures = numStorageTextures;
    info.num_storage_buffers = numStorageBuffers;
    info.num_uniform_buffers = numUniformBuffers;
    info.props = 0;
    return GPUShader(device, info);
}

GPUShader::GPUShader() noexcept : info_{} {}

//! @details Wraps SDL_ReleaseGPUShader.
GPUShader::~GPUShader()
{
    if (SDL_GPUShader *shader = get())
    {
        SDL_ReleaseGPUShader(device_.get(), shader);
    }
}

//! @param	other	The GPUShader to take the shader from
GPUShader::GPUShader(GPUShader &&other) noexcept
    : device_(std::move(other.device_)), shader_(std::exchange(other.shader_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUShaderCreateInfo{}))
{
}

//! @details Self-move leaves the shader alone.
//! @param	other	The GPUShader to take the shader from
//! @return	This GPUShader
GPUShader &GPUShader::operator=(GPUShader &&other) noexcept
{
    if (this != &other)
    {
        GPUShader moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @note   The returned pointer is borrowed. Do not call SDL_ReleaseGPUShader on it.
//! @return	The shader, or nullptr
SDL_GPUShader *GPUShader::get() const noexcept
{
    return device_.get() != nullptr ? shader_ : nullptr;
}

//! @return	The device
GPUDevice GPUShader::getDevice() const noexcept
{
    return device_;
}

//! @warning    Ownership is transferred. The caller must call SDL_ReleaseGPUShader on the returned pointer, with
//!             the device: call getDevice first and keep that GPUDevice until then, because release drops the
//!             shader's share and may destroy the device.
//! @return	The shader, or nullptr
SDL_GPUShader *GPUShader::release() noexcept
{
    SDL_GPUShader *result = get();
    shader_ = nullptr;
    info_ = SDL_GPUShaderCreateInfo{};
    device_.reset();
    return result;
}

//! @details Wraps SDL_ReleaseGPUShader.
void GPUShader::reset() noexcept
{
    GPUShader empty;
    swap(empty);
}

//! @param	device	The device that created the shader
//! @param	shader	The shader to own. It may be nullptr.
//! @param	info	The description the shader was created with, if known, for getInfo
//! @warning   Ownership is transferred. Do not call SDL_ReleaseGPUShader. The device must be the device that
//!            created the shader; a non-null shader with an empty device is not kept and leaks.
void GPUShader::reset(GPUDevice const &device, SDL_GPUShader *shader,
                      SDL_GPUShaderCreateInfo const &info /* = {} */) noexcept
{
    if (shader != shader_)
    {
        GPUShader adopted(device, shader, info);
        swap(adopted);
    }
}

//! @param	other	The GPUShader to exchange with
void GPUShader::swap(GPUShader &other) noexcept
{
    device_.swap(other.device_);
    std::swap(shader_, other.shader_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
