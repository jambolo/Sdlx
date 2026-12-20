#include "GPUShader.h"

#include "GPUShaderLoad.h"

#include <cstdint>
#include <utility>

namespace {

// Returns a copy of a description without its pointers and properties, since what they point to may be freed.
SDL_GPUShaderCreateInfo withoutPointers(SDL_GPUShaderCreateInfo info) noexcept {
    info.code = nullptr;
    info.entrypoint = nullptr;
    info.props = 0;
    return info;
}

} // anonymous namespace

namespace Sdlx {

//! @details The code is copied or compiled while the shader is created, so it can be freed afterward.
//! GPUDevice::createShader does the same.
//!
//! On failure (for example, when the device doesn't accept the code's format), the GPUShader is empty; call
//! SDL_GetError for the reason.
//!
//! @param device The device that creates the shader
//! @param info The description of the shader: its code, format, stage, entry point, and the numbers of resources it
//! uses, which must match the code.
//! @see SDL_CreateGPUShader
GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShaderCreateInfo const &info) : info_{} {
    shader_ = SDL_CreateGPUShader(device.get(), &info);
    if (shader_ != nullptr) {
        device_ = device;
        info_ = withoutPointers(info);
    }
}

//! @details The GPUShader releases the shader when it is destroyed. If the shader is nullptr or the device is empty,
//! the GPUShader is empty; a shader given with an empty device is never released.
//!
//! @param device The device that created the shader
//! @param shader The shader to own, or nullptr
//! @param info The description the shader was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUShader on the shader afterward.
//! @warning   The device must be the one that created the shader.
GPUShader::GPUShader(GPUDevice const &device, SDL_GPUShader *shader, SDL_GPUShaderCreateInfo const &info) noexcept
    : info_{} {
    if (shader != nullptr && device.get() != nullptr) {
        device_ = device;
        shader_ = shader;
        info_ = withoutPointers(info);
    }
}

//! @details The file is chosen by the first format, in the order SPIR-V, DXIL, MSL, that the device accepts:
//! `<directory>/<name>.spv`, `<directory>/<name>.dxil` or `<directory>/<name>.msl`. An empty directory means the file
//! name alone, and a directory that ends in a slash or backslash is not given another. Only that one file is tried: if
//! it can't be read, the load fails, even if the file of another accepted format exists. DXBC is not loaded from files.
//!
//! The code's entry point must be named main, or main0 for MSL. The file is read whole and can be changed or deleted
//! afterward.
//!
//! @code{.cpp}
//! // Reads shaders/sprite.vert.spv on a device that accepts SPIR-V, shaders/sprite.vert.dxil on one that
//! // accepts DXIL but not SPIR-V, and so on.
//! GPUShader vertexShader = GPUShader::load(device, "shaders", "sprite.vert", GPUShader::Stage::VERTEX, 0, 0, 0, 1);
//! if (!vertexShader) {
//!     SDL_Log("Shader loading failed: %s", SDL_GetError());
//! }
//! @endcode
//!
//! @param device The device that creates the shader
//! @param directory The directory of the shader files
//! @param name The file name without the extension
//! @param stage The stage of the shader
//! @param numSamplers The number of samplers the shader uses
//! @param numStorageTextures The number of storage textures the shader uses
//! @param numStorageBuffers The number of storage buffers the shader uses
//! @param numUniformBuffers The number of uniform buffers the shader uses
//! @return The shader, or an empty GPUShader on failure; call SDL_GetError for the reason.
//! @see SDL_GetGPUShaderFormats, SDL_CreateGPUShader
GPUShader GPUShader::load(GPUDevice const &device, std::string const &directory, std::string const &name,
                          GPUShader::Stage stage, std::uint32_t numSamplers, std::uint32_t numStorageTextures,
                          std::uint32_t numStorageBuffers, std::uint32_t numUniformBuffers) {
    detail::ShaderCode code;
    if (!detail::loadShaderCode(device, directory, name, code)) {
        return GPUShader();
    }
    SDL_GPUShaderCreateInfo info{};
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    info.format = code.format;
    info.stage = static_cast<SDL_GPUShaderStage>(stage);
    info.num_samplers = numSamplers;
    info.num_storage_textures = numStorageTextures;
    info.num_storage_buffers = numStorageBuffers;
    info.num_uniform_buffers = numUniformBuffers;
    info.props = 0;
    return GPUShader(device, info);
}

//! @details The code used is the first blob, in the order SPIR-V, DXIL, MSL, DXBC, that is present and that the device
//! accepts. It fails if there is none. The code's entry point must be named main, or main0 for MSL. The code is
//! copied or compiled while the shader is created, so the blobs can be freed afterward.
//!
//! @code{.cpp}
//! GPUShaderBlobs blobs;
//! blobs.spirv = {spriteFragSpirv, sizeof(spriteFragSpirv)};
//! blobs.dxil = {spriteFragDxil, sizeof(spriteFragDxil)};
//! // Uses the SPIR-V code if the device accepts SPIR-V, else the DXIL code.
//! GPUShader fragmentShader = GPUShader::load(device, blobs, GPUShader::Stage::FRAGMENT, 1);
//! @endcode
//!
//! @param device The device that creates the shader
//! @param blobs The code in each format; missing formats are skipped
//! @param stage The stage of the shader
//! @param numSamplers The number of samplers the shader uses
//! @param numStorageTextures The number of storage textures the shader uses
//! @param numStorageBuffers The number of storage buffers the shader uses
//! @param numUniformBuffers The number of uniform buffers the shader uses
//! @return The shader, or an empty GPUShader on failure; call SDL_GetError for the reason.
//! @see SDL_GetGPUShaderFormats, SDL_CreateGPUShader
GPUShader GPUShader::load(GPUDevice const &device, GPUShaderBlobs const &blobs, GPUShader::Stage stage,
                          std::uint32_t numSamplers, std::uint32_t numStorageTextures, std::uint32_t numStorageBuffers,
                          std::uint32_t numUniformBuffers) {
    detail::ShaderCode code;
    if (!detail::selectShaderCode(device, blobs, code)) {
        return GPUShader();
    }
    SDL_GPUShaderCreateInfo info{};
    info.code = code.code;
    info.code_size = code.size;
    info.entrypoint = code.entrypoint;
    info.format = code.format;
    info.stage = static_cast<SDL_GPUShaderStage>(stage);
    info.num_samplers = numSamplers;
    info.num_storage_textures = numStorageTextures;
    info.num_storage_buffers = numStorageBuffers;
    info.num_uniform_buffers = numUniformBuffers;
    info.props = 0;
    return GPUShader(device, info);
}

//! @details get returns nullptr, and every field of getInfo is 0.
GPUShader::GPUShader() noexcept : info_{} {}

//! @details It releases the shader, if it holds one.
//! @see SDL_ReleaseGPUShader
GPUShader::~GPUShader() {
    if (SDL_GPUShader *shader = get()) {
        SDL_ReleaseGPUShader(device_.get(), shader);
    }
}

//! @details other is left empty.
//! @param other The GPUShader to move from
GPUShader::GPUShader(GPUShader &&other) noexcept
    : device_(std::move(other.device_)), shader_(std::exchange(other.shader_, nullptr)),
      info_(std::exchange(other.info_, SDL_GPUShaderCreateInfo{})) {}

//! @details The shader this GPUShader held before is released, and other is left empty. Moving a GPUShader to itself
//! keeps its shader.
//! @param other The GPUShader to move from
//! @return This GPUShader.
GPUShader &GPUShader::operator=(GPUShader &&other) noexcept {
    if (this != &other) {
        GPUShader moved(std::move(other));
        swap(moved);
    }
    return *this;
}

//! @details The GPUShader keeps ownership of the shader, so do not call SDL_ReleaseGPUShader on the pointer.
//! @return The shader, or nullptr if the GPUShader is empty.
SDL_GPUShader *GPUShader::get() const noexcept { return device_.get() != nullptr ? shader_ : nullptr; }

//! @details The result shares the device with the GPUShader. It is empty if the GPUShader is empty.
//! @return The device, or an empty GPUDevice.
GPUDevice GPUShader::getDevice() const noexcept { return device_; }

//! @details The GPUShader becomes empty and no longer releases the shader; the caller must release it with
//! SDL_ReleaseGPUShader.
//! @warning    SDL_ReleaseGPUShader needs the device. Call getDevice before release and keep that GPUDevice until the
//!             shader is released, because the device may be destroyed when the GPUShader lets go of it.
//! @return The shader, or nullptr if the GPUShader was empty.
SDL_GPUShader *GPUShader::release() noexcept {
    SDL_GPUShader *result = get();
    shader_ = nullptr;
    info_ = SDL_GPUShaderCreateInfo{};
    device_.reset();
    return result;
}

//! @details Pipelines already created with the shader are unaffected.
//! @see SDL_ReleaseGPUShader
void GPUShader::reset() noexcept {
    GPUShader empty;
    swap(empty);
}

//! @details The shader held before is released. Giving the shader that the GPUShader already holds does nothing. If
//! the new shader is nullptr or the device is empty, the GPUShader becomes empty; a shader given with an empty device
//! is never released.
//!
//! @param device The device that created the shader
//! @param shader The shader to own, or nullptr
//! @param info The description the shader was created with, returned by getInfo; leave it out if it isn't known
//! @warning   Do not call SDL_ReleaseGPUShader on the shader afterward.
//! @warning   The device must be the one that created the shader.
void GPUShader::reset(GPUDevice const &device, SDL_GPUShader *shader,
                      SDL_GPUShaderCreateInfo const &info /* = {} */) noexcept {
    if (shader != shader_) {
        GPUShader adopted(device, shader, info);
        swap(adopted);
    }
}

//! @details Their devices and descriptions are exchanged too.
//! @param other The GPUShader to exchange with
void GPUShader::swap(GPUShader &other) noexcept {
    device_.swap(other.device_);
    std::swap(shader_, other.shader_);
    std::swap(info_, other.info_);
}

} // namespace Sdlx
