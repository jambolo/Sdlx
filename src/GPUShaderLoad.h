// Internal header, used by GPUShader.cpp: selects the shader code a device accepts, from
// files on disk or from code in memory.

#pragma once

#include "GPUDevice.h"
#include "GPUShader.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <new>
#include <string>
#include <vector>

namespace Sdlx::detail {

//! The shader code chosen for a device, with its size, format and entry point.
//!
//! loadShaderCode and selectShaderCode fill it in. The code is in data when it was read from a file, and in the
//! caller's blob otherwise.
struct ShaderCode {
    std::vector<std::uint8_t> data;                            //!< The file contents when loaded from disk, else empty.
    std::uint8_t const *code = nullptr;                        //!< The chosen code.
    std::size_t size = 0;                                      //!< The size of the code in bytes.
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID; //!< The format of the code.
    char const *entrypoint = nullptr;                          //!< The entry point: "main", or "main0" for MSL.
};

//! Reads a whole file.
//!
//! The contents replace what bytes held before. It fails if the file can't be opened or read, or if memory runs out.
//!
//! @param path The path of the file, in UTF-8
//! @param bytes Receives the contents
//! @return true on success, false on failure; call SDL_GetError for the reason.
inline bool readFile(std::string const &path, std::vector<std::uint8_t> &bytes) {
    try {
        std::ifstream file(std::filesystem::u8path(path), std::ios::binary);
        if (!file) {
            SDL_SetError("Couldn't open %s", path.c_str());
            return false;
        }
        bytes.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        if (file.bad()) {
            SDL_SetError("Couldn't read %s", path.c_str());
            return false;
        }
        return true;
    } catch (std::bad_alloc const &) {
        return SDL_OutOfMemory();
    } catch (std::exception const &) {
        SDL_SetError("Couldn't read %s", path.c_str());
        return false;
    }
}

//! Loads the shader code of the first format, of SPIR-V, DXIL and MSL, that the device accepts.
//!
//! The file is `<directory>/<name>.spv`, `.dxil` or `.msl`; an empty directory means the file name alone, and a
//! directory that ends in a slash or backslash is not given another. If the file of the first accepted format can't
//! be read, the load fails. It also fails if the device is empty or accepts none of the three formats.
//!
//! @param device The device that will create the shader
//! @param directory The directory of the shader files
//! @param name The file name without the extension
//! @param code Receives the code; on success it owns the file contents
//! @return true on success, false on failure; call SDL_GetError for the reason.
inline bool loadShaderCode(GPUDevice const &device, std::string const &directory, std::string const &name,
                           ShaderCode &code) {
    if (device.get() == nullptr) {
        SDL_SetError("Invalid GPU device");
        return false;
    }
    SDL_GPUShaderFormat const formats = static_cast<SDL_GPUShaderFormat>(device.getShaderFormats());
    struct Candidate {
        SDL_GPUShaderFormat format;
        char const *extension;
        char const *entrypoint;
    };
    Candidate const candidates[] = {
        {SDL_GPU_SHADERFORMAT_SPIRV, ".spv", "main"},
        {SDL_GPU_SHADERFORMAT_DXIL, ".dxil", "main"},
        {SDL_GPU_SHADERFORMAT_MSL, ".msl", "main0"},
    };
    for (Candidate const &candidate : candidates) {
        if ((formats & candidate.format) == 0) {
            continue;
        }
        std::string path;
        if (directory.empty()) {
            path = name + candidate.extension;
        } else if (directory.back() == '/' || directory.back() == '\\') {
            path = directory + name + candidate.extension;
        } else {
            path = directory + "/" + name + candidate.extension;
        }
        if (!readFile(path, code.data)) {
            return false;
        }
        code.code = code.data.data();
        code.size = code.data.size();
        code.format = candidate.format;
        code.entrypoint = candidate.entrypoint;
        return true;
    }
    SDL_SetError("The device accepts none of the shader formats SPIR-V, DXIL and MSL");
    return false;
}

//! Picks the first of the blobs, in the order SPIR-V, DXIL, MSL, DXBC, that the device accepts and that is present.
//!
//! A blob is present when its code is not nullptr and its size is not 0. It fails if the device is empty or accepts
//! none of the blobs that are present. The code is not copied, so the blob must outlive the use of the result.
//!
//! @param device The device that will create the shader
//! @param blobs The code in each format
//! @param code Receives the chosen code, which points into the blob
//! @return true on success, false on failure; call SDL_GetError for the reason.
inline bool selectShaderCode(GPUDevice const &device, GPUShaderBlobs const &blobs, ShaderCode &code) {
    if (device.get() == nullptr) {
        SDL_SetError("Invalid GPU device");
        return false;
    }
    SDL_GPUShaderFormat const formats = static_cast<SDL_GPUShaderFormat>(device.getShaderFormats());
    struct Candidate {
        SDL_GPUShaderFormat format;
        GPUShaderBlob const &blob;
        char const *entrypoint;
    };
    Candidate const candidates[] = {
        {SDL_GPU_SHADERFORMAT_SPIRV, blobs.spirv, "main"},
        {SDL_GPU_SHADERFORMAT_DXIL, blobs.dxil, "main"},
        {SDL_GPU_SHADERFORMAT_MSL, blobs.msl, "main0"},
        {SDL_GPU_SHADERFORMAT_DXBC, blobs.dxbc, "main"},
    };
    for (Candidate const &candidate : candidates) {
        if ((formats & candidate.format) != 0 && candidate.blob.code != nullptr && candidate.blob.size > 0) {
            code.code = candidate.blob.code;
            code.size = candidate.blob.size;
            code.format = candidate.format;
            code.entrypoint = candidate.entrypoint;
            return true;
        }
    }
    SDL_SetError("The device accepts none of the given shader formats");
    return false;
}

} // namespace Sdlx::detail
