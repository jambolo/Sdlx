// Internal header, shared by GPUShader.cpp and GPUComputePipeline.cpp: selects the shader code a device accepts, from
// files on disk or from code in memory.

#pragma once

#include "GPUDevice.h"
#include "GPUShader.h"
#include "IOStream.h"
#include "Memory.h"

#include <SDL3/SDL.h>

#include <cstddef>
#include <string>

namespace Sdlx::detail
{

// The code chosen for a device, and what SDL needs to know about it
struct ShaderCode
{
    SdlPtr<Uint8[]> data;                                     // file contents when loaded from disk, else null
    Uint8 const *code = nullptr;                              // the code to pass to SDL
    std::size_t size = 0;                                     // its size in bytes
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    char const *entrypoint = nullptr;                         // a string literal: "main" or "main0"
};

// Loads <directory>/<name>.spv|.dxil|.msl, in the first of those formats the device accepts. Returns false with
// SDL_GetError set on failure.
inline bool loadShaderCode(GPUDevice const &device, std::string const &directory, std::string const &name,
                           ShaderCode &code)
{
    if (device.get() == nullptr)
    {
        SDL_SetError("Invalid GPU device");
        return false;
    }
    SDL_GPUShaderFormat const formats = device.getShaderFormats();
    struct Candidate
    {
        SDL_GPUShaderFormat format;
        char const *extension;
        char const *entrypoint;
    };
    Candidate const candidates[] = {
        {SDL_GPU_SHADERFORMAT_SPIRV, ".spv", "main"},
        {SDL_GPU_SHADERFORMAT_DXIL, ".dxil", "main"},
        {SDL_GPU_SHADERFORMAT_MSL, ".msl", "main0"},
    };
    for (Candidate const &candidate : candidates)
    {
        if ((formats & candidate.format) == 0)
        {
            continue;
        }
        std::string path;
        if (directory.empty())
        {
            path = name + candidate.extension;
        }
        else if (directory.back() == '/' || directory.back() == '\\')
        {
            path = directory + name + candidate.extension;
        }
        else
        {
            path = directory + "/" + name + candidate.extension;
        }
        std::size_t size = 0;
        code.data = IOStream::loadFile(path.c_str(), size);
        if (!code.data)
        {
            return false;
        }
        code.code = code.data.get();
        code.size = size;
        code.format = candidate.format;
        code.entrypoint = candidate.entrypoint;
        return true;
    }
    SDL_SetError("The device accepts none of the shader formats SPIR-V, DXIL and MSL");
    return false;
}

// Picks the first of the blobs, in the order SPIR-V, DXIL, MSL, DXBC, that the device accepts and that is present.
// Returns false with SDL_GetError set on failure.
inline bool selectShaderCode(GPUDevice const &device, GPUShaderBlobs const &blobs, ShaderCode &code)
{
    if (device.get() == nullptr)
    {
        SDL_SetError("Invalid GPU device");
        return false;
    }
    SDL_GPUShaderFormat const formats = device.getShaderFormats();
    struct Candidate
    {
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
    for (Candidate const &candidate : candidates)
    {
        if ((formats & candidate.format) != 0 && candidate.blob.code != nullptr && candidate.blob.size > 0)
        {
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
