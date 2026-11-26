// Tests for GPURenderState, the owning SDL_GPURenderState wrapper, and the Renderer functions that use it. These run
// headless: they create a GPU device and an offscreen GPU renderer that draws to a texture. A machine without a usable
// GPU driver (such as a CI runner with no GPU) can't create a device, so the tests that need one are skipped there.
//
// A render state's fragment shader is linked with the GPU renderer's own vertex shaders, so it must be in the format
// the renderer uses for them (DXIL on Direct3D 12, which can't mix DXIL with DXBC), and its inputs must match their
// outputs. SDL builds those shaders with shadercross, which names the outputs by location (TEXCOORD0 for the color,
// TEXCOORD1 for the texture coordinates), not COLOR0. The test shader reads no inputs, so it links with any of them.
// It is carried as DXIL only, so these tests are skipped on a device that doesn't accept DXIL, such as a Vulkan or
// Metal device.
//
// SDL can't tell whether a render state has been destroyed, so the ownership tests check only which pointers each
// GPURenderState holds. The drawing test checks that a state works.

#include <Sdlx/GPUDevice.h>
#include <Sdlx/GPURenderState.h>
#include <Sdlx/GPUShader.h>
#include <Sdlx/Lifetime.h>
#include <Sdlx/Renderer.h>
#include <Sdlx/Surface.h>
#include <Sdlx/Texture.h>
#include <Sdlx/Window.h>

#include <gtest/gtest.h>

#include <type_traits>
#include <utility>

using Sdlx::GPUDevice;
using Sdlx::GPURenderState;
using Sdlx::GPUShader;
using Sdlx::Renderer;
using Sdlx::Surface;
using Sdlx::Texture;
using Sdlx::Window;

static_assert(!std::is_copy_constructible_v<GPURenderState>, "GPURenderState must not be copyable");
static_assert(!std::is_copy_assignable_v<GPURenderState>, "GPURenderState must not be copyable");
static_assert(std::is_nothrow_move_constructible_v<GPURenderState>, "GPURenderState must be nothrow movable");
static_assert(std::is_nothrow_move_assignable_v<GPURenderState>, "GPURenderState must be nothrow movable");
static_assert(std::is_nothrow_swappable_v<GPURenderState>, "GPURenderState must be nothrow swappable");
static_assert(!std::is_convertible_v<SDL_GPURenderState *, GPURenderState>, "Taking ownership must be explicit");
static_assert(!std::is_convertible_v<GPURenderState, bool>, "operator bool must be explicit");

namespace
{

constexpr SDL_GPUShaderFormat ALL_FORMATS = SDL_GPU_SHADERFORMAT_PRIVATE | SDL_GPU_SHADERFORMAT_SPIRV |
                                            SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL |
                                            SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_METALLIB;

constexpr int SIZE = 4;

// A fragment shader for the GPU renderer that draws opaque red over whatever is drawn, in HLSL:
//
//     float4 main() : SV_Target
//     {
//         return float4(1.0, 0.0, 0.0, 1.0);
//     }
//
// compiled with the Windows SDK's dxc (which signs it with dxil.dll):
// dxc -nologo -T ps_6_0 -E main -Qstrip_reflect -Qstrip_debug -Fo renderer_red.dxil renderer_red.hlsl
Uint8 const RENDERER_RED_DXIL[] = {
    0x44, 0x58, 0x42, 0x43, 0x25, 0x65, 0xb4, 0x34, 0x81, 0xb6, 0xb2, 0x8b, 0x50, 0xe8, 0xbf, 0x2f,
    0xb4, 0x1f, 0x9b, 0x1e, 0x01, 0x00, 0x00, 0x00, 0x7c, 0x05, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00,
    0x38, 0x00, 0x00, 0x00, 0x48, 0x00, 0x00, 0x00, 0x58, 0x00, 0x00, 0x00, 0x94, 0x00, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x1c, 0x01, 0x00, 0x00, 0x53, 0x46, 0x49, 0x30, 0x08, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x49, 0x53, 0x47, 0x31, 0x08, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x4f, 0x53, 0x47, 0x31, 0x34, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x28, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x0f, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x53, 0x56, 0x5f, 0x54, 0x61, 0x72, 0x67, 0x65,
    0x74, 0x00, 0x00, 0x00, 0x50, 0x53, 0x56, 0x30, 0x64, 0x00, 0x00, 0x00, 0x34, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x6d, 0x61, 0x69,
    0x6e, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x44, 0x10, 0x03, 0x00, 0x00, 0x00,
    0x48, 0x41, 0x53, 0x48, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x61, 0xfe, 0xb3, 0xcf,
    0xcc, 0x92, 0x44, 0xa5, 0xa6, 0xa0, 0x5c, 0xe0, 0xe3, 0x17, 0x30, 0x00, 0x44, 0x58, 0x49, 0x4c,
    0x58, 0x04, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x16, 0x01, 0x00, 0x00, 0x44, 0x58, 0x49, 0x4c,
    0x00, 0x01, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x40, 0x04, 0x00, 0x00, 0x42, 0x43, 0xc0, 0xde,
    0x21, 0x0c, 0x00, 0x00, 0x0d, 0x01, 0x00, 0x00, 0x0b, 0x82, 0x20, 0x00, 0x02, 0x00, 0x00, 0x00,
    0x13, 0x00, 0x00, 0x00, 0x07, 0x81, 0x23, 0x91, 0x41, 0xc8, 0x04, 0x49, 0x06, 0x10, 0x32, 0x39,
    0x92, 0x01, 0x84, 0x0c, 0x25, 0x05, 0x08, 0x19, 0x1e, 0x04, 0x8b, 0x62, 0x80, 0x10, 0x45, 0x02,
    0x42, 0x92, 0x0b, 0x42, 0x84, 0x10, 0x32, 0x14, 0x38, 0x08, 0x18, 0x4b, 0x0a, 0x32, 0x42, 0x88,
    0x48, 0x90, 0x14, 0x20, 0x43, 0x46, 0x88, 0xa5, 0x00, 0x19, 0x32, 0x42, 0xe4, 0x48, 0x0e, 0x90,
    0x11, 0x22, 0xc4, 0x50, 0x41, 0x51, 0x81, 0x8c, 0xe1, 0x83, 0xe5, 0x8a, 0x04, 0x21, 0x46, 0x06,
    0x51, 0x18, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x1b, 0x88, 0xe0, 0xff, 0xff, 0xff, 0xff, 0x07,
    0x40, 0x02, 0x00, 0x00, 0x49, 0x18, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x13, 0x82, 0x00, 0x00,
    0x89, 0x20, 0x00, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x32, 0x22, 0x08, 0x09, 0x20, 0x64, 0x85, 0x04,
    0x13, 0x22, 0xa4, 0x84, 0x04, 0x13, 0x22, 0xe3, 0x84, 0xa1, 0x90, 0x14, 0x12, 0x4c, 0x88, 0x8c,
    0x0b, 0x84, 0x84, 0x4c, 0x10, 0x28, 0x23, 0x00, 0x25, 0x00, 0x8a, 0x39, 0x02, 0x30, 0x98, 0x23,
    0x40, 0x66, 0x00, 0x8a, 0x01, 0x33, 0x43, 0x45, 0x36, 0x10, 0x90, 0x02, 0x03, 0x00, 0x00, 0x00,
    0x13, 0x14, 0x72, 0xc0, 0x87, 0x74, 0x60, 0x87, 0x36, 0x68, 0x87, 0x79, 0x68, 0x03, 0x72, 0xc0,
    0x87, 0x0d, 0xaf, 0x50, 0x0e, 0x6d, 0xd0, 0x0e, 0x7a, 0x50, 0x0e, 0x6d, 0x00, 0x0f, 0x7a, 0x30,
    0x07, 0x72, 0xa0, 0x07, 0x73, 0x20, 0x07, 0x6d, 0x90, 0x0e, 0x71, 0xa0, 0x07, 0x73, 0x20, 0x07,
    0x6d, 0x90, 0x0e, 0x78, 0xa0, 0x07, 0x73, 0x20, 0x07, 0x6d, 0x90, 0x0e, 0x71, 0x60, 0x07, 0x7a,
    0x30, 0x07, 0x72, 0xd0, 0x06, 0xe9, 0x30, 0x07, 0x72, 0xa0, 0x07, 0x73, 0x20, 0x07, 0x6d, 0x90,
    0x0e, 0x76, 0x40, 0x07, 0x7a, 0x60, 0x07, 0x74, 0xd0, 0x06, 0xe6, 0x10, 0x07, 0x76, 0xa0, 0x07,
    0x73, 0x20, 0x07, 0x6d, 0x60, 0x0e, 0x73, 0x20, 0x07, 0x7a, 0x30, 0x07, 0x72, 0xd0, 0x06, 0xe6,
    0x60, 0x07, 0x74, 0xa0, 0x07, 0x76, 0x40, 0x07, 0x6d, 0xe0, 0x0e, 0x78, 0xa0, 0x07, 0x71, 0x60,
    0x07, 0x7a, 0x30, 0x07, 0x72, 0xa0, 0x07, 0x76, 0x40, 0x07, 0x43, 0x9e, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x86, 0x3c, 0x06, 0x10, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x64, 0x81, 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x32, 0x1e, 0x98, 0x10,
    0x19, 0x11, 0x4c, 0x90, 0x8c, 0x09, 0x26, 0x47, 0xc6, 0x04, 0x43, 0x9a, 0x12, 0x18, 0x01, 0x28,
    0x89, 0x62, 0x28, 0x83, 0xf2, 0x20, 0x2a, 0x89, 0x02, 0x19, 0x01, 0x28, 0x04, 0xca, 0xb1, 0x04,
    0x80, 0x00, 0x00, 0x00, 0x79, 0x18, 0x00, 0x00, 0x3b, 0x00, 0x00, 0x00, 0x1a, 0x03, 0x4c, 0x90,
    0x46, 0x02, 0x13, 0x44, 0x8f, 0x0c, 0x6f, 0xec, 0xed, 0x4d, 0x0c, 0x24, 0xc6, 0x25, 0xc7, 0x45,
    0xc6, 0x06, 0x46, 0xc6, 0x25, 0xe6, 0x06, 0x04, 0x45, 0x26, 0x86, 0x4c, 0x06, 0xc7, 0xec, 0x46,
    0xe6, 0x26, 0x65, 0x43, 0x10, 0x4c, 0x10, 0x06, 0x61, 0x82, 0x30, 0x0c, 0x1b, 0x84, 0x81, 0x98,
    0x20, 0x0c, 0xc4, 0x06, 0x61, 0x30, 0x28, 0xc0, 0xcd, 0x4d, 0x10, 0x86, 0x62, 0xc3, 0x80, 0x24,
    0xc4, 0x04, 0x21, 0x61, 0x36, 0x04, 0xcb, 0x04, 0x41, 0x00, 0x48, 0xb4, 0x85, 0xa5, 0xb9, 0x31,
    0x99, 0xb2, 0xfa, 0xa2, 0x0a, 0x93, 0x3b, 0x2b, 0xa3, 0x9b, 0x20, 0x10, 0xc8, 0x04, 0x81, 0x48,
    0x36, 0x04, 0xc4, 0x04, 0x81, 0x50, 0x26, 0x08, 0xc4, 0x32, 0x41, 0x18, 0x8c, 0x09, 0xc2, 0x70,
    0x6c, 0x10, 0x2a, 0x6b, 0xc3, 0x42, 0x3c, 0x50, 0x24, 0x4d, 0x03, 0x45, 0x4c, 0xd7, 0x86, 0x00,
    0xdb, 0x30, 0x00, 0x19, 0xb0, 0xa1, 0x68, 0x1c, 0x0d, 0x00, 0xaa, 0xb0, 0xb1, 0xd9, 0xb5, 0xb9,
    0xa4, 0x91, 0x95, 0xb9, 0xd1, 0x4d, 0x09, 0x82, 0x2a, 0x64, 0x78, 0x2e, 0x76, 0x65, 0x72, 0x73,
    0x69, 0x6f, 0x6e, 0x53, 0x02, 0xa2, 0x09, 0x19, 0x9e, 0x8b, 0x5d, 0x18, 0x9b, 0x5d, 0x99, 0xdc,
    0x94, 0xc0, 0xa8, 0x43, 0x86, 0xe7, 0x32, 0x87, 0x16, 0x46, 0x56, 0x26, 0xd7, 0xf4, 0x46, 0x56,
    0xc6, 0x36, 0x25, 0x48, 0xea, 0x90, 0xe1, 0xb9, 0xd8, 0xa5, 0x95, 0xdd, 0x25, 0x91, 0x4d, 0xd1,
    0x85, 0xd1, 0x95, 0x4d, 0x09, 0x96, 0x3a, 0x64, 0x78, 0x2e, 0x65, 0x6e, 0x74, 0x72, 0x79, 0x50,
    0x6f, 0x69, 0x6e, 0x74, 0x73, 0x53, 0x02, 0x0d, 0x79, 0x18, 0x00, 0x00, 0x4c, 0x00, 0x00, 0x00,
    0x33, 0x08, 0x80, 0x1c, 0xc4, 0xe1, 0x1c, 0x66, 0x14, 0x01, 0x3d, 0x88, 0x43, 0x38, 0x84, 0xc3,
    0x8c, 0x42, 0x80, 0x07, 0x79, 0x78, 0x07, 0x73, 0x98, 0x71, 0x0c, 0xe6, 0x00, 0x0f, 0xed, 0x10,
    0x0e, 0xf4, 0x80, 0x0e, 0x33, 0x0c, 0x42, 0x1e, 0xc2, 0xc1, 0x1d, 0xce, 0xa1, 0x1c, 0x66, 0x30,
    0x05, 0x3d, 0x88, 0x43, 0x38, 0x84, 0x83, 0x1b, 0xcc, 0x03, 0x3d, 0xc8, 0x43, 0x3d, 0x8c, 0x03,
    0x3d, 0xcc, 0x78, 0x8c, 0x74, 0x70, 0x07, 0x7b, 0x08, 0x07, 0x79, 0x48, 0x87, 0x70, 0x70, 0x07,
    0x7a, 0x70, 0x03, 0x76, 0x78, 0x87, 0x70, 0x20, 0x87, 0x19, 0xcc, 0x11, 0x0e, 0xec, 0x90, 0x0e,
    0xe1, 0x30, 0x0f, 0x6e, 0x30, 0x0f, 0xe3, 0xf0, 0x0e, 0xf0, 0x50, 0x0e, 0x33, 0x10, 0xc4, 0x1d,
    0xde, 0x21, 0x1c, 0xd8, 0x21, 0x1d, 0xc2, 0x61, 0x1e, 0x66, 0x30, 0x89, 0x3b, 0xbc, 0x83, 0x3b,
    0xd0, 0x43, 0x39, 0xb4, 0x03, 0x3c, 0xbc, 0x83, 0x3c, 0x84, 0x03, 0x3b, 0xcc, 0xf0, 0x14, 0x76,
    0x60, 0x07, 0x7b, 0x68, 0x07, 0x37, 0x68, 0x87, 0x72, 0x68, 0x07, 0x37, 0x80, 0x87, 0x70, 0x90,
    0x87, 0x70, 0x60, 0x07, 0x76, 0x28, 0x07, 0x76, 0xf8, 0x05, 0x76, 0x78, 0x87, 0x77, 0x80, 0x87,
    0x5f, 0x08, 0x87, 0x71, 0x18, 0x87, 0x72, 0x98, 0x87, 0x79, 0x98, 0x81, 0x2c, 0xee, 0xf0, 0x0e,
    0xee, 0xe0, 0x0e, 0xf5, 0xc0, 0x0e, 0xec, 0x30, 0x03, 0x62, 0xc8, 0xa1, 0x1c, 0xe4, 0xa1, 0x1c,
    0xcc, 0xa1, 0x1c, 0xe4, 0xa1, 0x1c, 0xdc, 0x61, 0x1c, 0xca, 0x21, 0x1c, 0xc4, 0x81, 0x1d, 0xca,
    0x61, 0x06, 0xd6, 0x90, 0x43, 0x39, 0xc8, 0x43, 0x39, 0x98, 0x43, 0x39, 0xc8, 0x43, 0x39, 0xb8,
    0xc3, 0x38, 0x94, 0x43, 0x38, 0x88, 0x03, 0x3b, 0x94, 0xc3, 0x2f, 0xbc, 0x83, 0x3c, 0xfc, 0x82,
    0x3b, 0xd4, 0x03, 0x3b, 0xb0, 0xc3, 0x0c, 0xc4, 0x21, 0x07, 0x7c, 0x70, 0x03, 0x7a, 0x28, 0x87,
    0x76, 0x80, 0x87, 0x19, 0xd1, 0x43, 0x0e, 0xf8, 0xe0, 0x06, 0xe4, 0x20, 0x0e, 0xe7, 0xe0, 0x06,
    0xf6, 0x10, 0x0e, 0xf2, 0xc0, 0x0e, 0xe1, 0x90, 0x0f, 0xef, 0x50, 0x0f, 0xf4, 0x00, 0x00, 0x00,
    0x71, 0x20, 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x16, 0x50, 0x0d, 0x97, 0xef, 0x3c, 0xbe, 0x34,
    0x39, 0x11, 0x81, 0x52, 0xd3, 0x43, 0x4d, 0x7e, 0x71, 0xdb, 0x06, 0x40, 0x30, 0x00, 0xd2, 0x00,
    0x61, 0x20, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x13, 0x04, 0x41, 0x2c, 0x10, 0x00, 0x00, 0x00,
    0x05, 0x00, 0x00, 0x00, 0x34, 0xa5, 0x40, 0x54, 0x02, 0x45, 0x50, 0x06, 0x54, 0x63, 0x04, 0x20,
    0x08, 0x82, 0xf8, 0x37, 0x02, 0x00, 0x00, 0x00, 0x23, 0x06, 0x09, 0x00, 0x82, 0x60, 0x60, 0x48,
    0x06, 0x04, 0x25, 0xc2, 0x88, 0x41, 0x02, 0x80, 0x20, 0x18, 0x18, 0x92, 0x01, 0x41, 0x45, 0x30,
    0x62, 0x90, 0x00, 0x20, 0x08, 0x06, 0x86, 0x64, 0x40, 0x10, 0x11, 0x8c, 0x18, 0x24, 0x00, 0x08,
    0x82, 0x81, 0x21, 0x19, 0x10, 0x34, 0x08, 0x08, 0x00, 0x00, 0x00, 0x00,
};

} // namespace

// These need no renderer.

TEST(GPURenderStateTest, DefaultOwnsNothing)
{
    GPURenderState s;
    EXPECT_EQ(s.get(), nullptr);
    EXPECT_FALSE(s);
    EXPECT_EQ(s.release(), nullptr);
    float const value = 1.0f;
    EXPECT_FALSE(s.setFragmentUniforms(0, &value, sizeof(value)));
}

TEST(GPURenderStateTest, CreatingWithoutARendererFails)
{
    SDL_GPURenderStateCreateInfo info{};
    GPURenderState s(Renderer(), info);
    EXPECT_FALSE(s);
}

TEST(GPURenderStateTest, DestroyingNothingKeepsTheError)
{
    SDL_SetError("unchanged");
    {
        GPURenderState s;
        s.reset();
    }
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

TEST(GPURenderStateTest, ASoftwareRendererHasNoGPUDevice)
{
    Surface target(SIZE, SIZE, SDL_PIXELFORMAT_RGBA32);
    ASSERT_TRUE(target);
    Renderer renderer(target);
    ASSERT_TRUE(renderer) << SDL_GetError();
    EXPECT_FALSE(renderer.getGPUDevice());
}

namespace
{

// Creates a device, an offscreen GPU renderer drawing to a texture, and the red fragment shader for each test, or
// skips the test if no driver works on this machine or the device accepts none of the test shaders' formats
class GPURenderStateWithRendererTest : public ::testing::Test
{
  protected:
    // A GPU device needs the video subsystem, even without a window. The dummy driver keeps it headless.
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            GTEST_SKIP() << "The dummy video driver is not available: " << SDL_GetError();
        }
        videoInitialized_ = true;
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_)
        {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        if (!(device_.getShaderFormats() & SDL_GPU_SHADERFORMAT_DXIL))
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") doesn't accept the test shader's format, DXIL";
        }
        SDL_GPUShaderCreateInfo fragmentInfo{};
        fragmentInfo.code = RENDERER_RED_DXIL;
        fragmentInfo.code_size = sizeof(RENDERER_RED_DXIL);
        fragmentInfo.entrypoint = "main";
        fragmentInfo.format = SDL_GPU_SHADERFORMAT_DXIL;
        fragmentInfo.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;

        renderer_ = Renderer(device_, Window());
        ASSERT_TRUE(renderer_) << SDL_GetError();
        ASSERT_EQ(renderer_.getGPUDevice().get(), device_.get());
        ASSERT_TRUE(renderer_.getGPUDevice().owns());
        target_ = renderer_.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, SIZE, SIZE);
        ASSERT_TRUE(target_) << SDL_GetError();
        ASSERT_TRUE(renderer_.setTarget(target_)) << SDL_GetError();

        redShader_ = GPUShader(device_, fragmentInfo);
        ASSERT_TRUE(redShader_) << SDL_GetError();
        info_.fragment_shader = redShader_.get();
    }

    // The state is cleared from the renderer, and everything is destroyed in the reverse order of its dependencies
    void TearDown() override
    {
        if (renderer_)
        {
            renderer_.setGPURenderState(GPURenderState());
            renderer_.setTarget(Texture());
        }
        redShader_.reset();
        target_.reset();
        renderer_.reset();
        device_.reset();
        if (videoInitialized_)
        {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    // Fills the target with the draw color, through the current render state if there is one, and returns the color
    // of its top-left pixel
    SDL_Color fill()
    {
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(renderer_.setDrawColor(0, 0, 255, 255));
        EXPECT_TRUE(renderer_.fillRect(nullptr));
        Surface pixels = renderer_.readPixels();
        EXPECT_TRUE(pixels) << SDL_GetError();
        if (pixels)
        {
            EXPECT_TRUE(pixels.readPixel(0, 0, color.r, color.g, color.b, color.a));
        }
        return color;
    }

    GPUDevice device_;
    Renderer renderer_;
    Texture target_;
    GPUShader redShader_;
    SDL_GPURenderStateCreateInfo info_{}; // A state that draws with the red fragment shader

  private:
    bool videoInitialized_ = false;
};

} // namespace

TEST_F(GPURenderStateWithRendererTest, CreatesAState)
{
    GPURenderState s(renderer_, info_);
    EXPECT_TRUE(s) << SDL_GetError();
}

TEST_F(GPURenderStateWithRendererTest, RendererCreatesAState)
{
    GPURenderState s = renderer_.createGPURenderState(info_);
    EXPECT_TRUE(s) << SDL_GetError();
}

TEST_F(GPURenderStateWithRendererTest, CreatingWithoutAShaderFails)
{
    GPURenderState s = renderer_.createGPURenderState(SDL_GPURenderStateCreateInfo{});
    EXPECT_FALSE(s);
}

TEST_F(GPURenderStateWithRendererTest, ReplacesTheFragmentShader)
{
    SDL_Color const plain = fill();
    EXPECT_EQ(plain.r, 0);
    EXPECT_EQ(plain.b, 255);

    GPURenderState state = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(state) << SDL_GetError();
    ASSERT_TRUE(renderer_.setGPURenderState(state));
    SDL_Color const custom = fill();
    EXPECT_EQ(custom.r, 255);
    EXPECT_EQ(custom.g, 0);
    EXPECT_EQ(custom.b, 0);

    ASSERT_TRUE(renderer_.setGPURenderState(GPURenderState())); // cleared before the state is destroyed
    SDL_Color const cleared = fill();
    EXPECT_EQ(cleared.r, 0);
    EXPECT_EQ(cleared.b, 255);
}

TEST_F(GPURenderStateWithRendererTest, FragmentUniforms)
{
    GPURenderState s = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(s) << SDL_GetError();
    float const values[4] = {1.0f, 2.0f, 3.0f, 4.0f};
    EXPECT_TRUE(s.setFragmentUniforms(0, values, sizeof(values))) << SDL_GetError();
    EXPECT_TRUE(s.setFragmentUniforms(0, values, sizeof(values))) << SDL_GetError(); // replaces the data
}

TEST_F(GPURenderStateWithRendererTest, MoveConstructionTransfersOwnership)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    SDL_GPURenderState *raw = a.get();
    GPURenderState b(std::move(a));
    EXPECT_EQ(a.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    EXPECT_EQ(b.get(), raw);
}

TEST_F(GPURenderStateWithRendererTest, MoveAssignmentTransfersOwnership)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(b);
    SDL_GPURenderState *raw = b.get();
    a = std::move(b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
}

TEST_F(GPURenderStateWithRendererTest, SelfMoveAssignmentKeepsTheState)
{
    GPURenderState s = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(s);
    SDL_GPURenderState *raw = s.get();
    GPURenderState &alias = s;
    s = std::move(alias);
    EXPECT_EQ(s.get(), raw);
}

TEST_F(GPURenderStateWithRendererTest, ReleaseGivesUpOwnership)
{
    GPURenderState s = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(s);
    SDL_GPURenderState *raw = s.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(s);
    SDL_DestroyGPURenderState(raw);
}

TEST_F(GPURenderStateWithRendererTest, Reset)
{
    GPURenderState s = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(s);
    SDL_GPURenderState *raw = SDL_CreateGPURenderState(renderer_.get(), &info_);
    ASSERT_NE(raw, nullptr) << SDL_GetError();
    s.reset(renderer_, raw);
    EXPECT_EQ(s.get(), raw);
    s.reset(renderer_, raw); // the same state: nothing happens
    EXPECT_EQ(s.get(), raw);
    s.reset();
    EXPECT_FALSE(s);
}

TEST_F(GPURenderStateWithRendererTest, SwapExchangesStates)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    GPURenderState b;
    ASSERT_TRUE(a);
    SDL_GPURenderState *raw = a.get();
    a.swap(b);
    EXPECT_EQ(a.get(), nullptr);
    EXPECT_EQ(b.get(), raw);
    using std::swap;
    swap(a, b);
    EXPECT_EQ(a.get(), raw);
    EXPECT_EQ(b.get(), nullptr);
}

namespace
{

// The fragment shader info of the red DXIL shader
SDL_GPUShaderCreateInfo redShaderInfo()
{
    SDL_GPUShaderCreateInfo info{};
    info.code = RENDERER_RED_DXIL;
    info.code_size = sizeof(RENDERER_RED_DXIL);
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_DXIL;
    info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    return info;
}

// The red state draws opaque red over the blue draw color
void expectRed(SDL_Color const &color)
{
    EXPECT_EQ(color.r, 255);
    EXPECT_EQ(color.g, 0);
    EXPECT_EQ(color.b, 0);
}

// Without a state, the fill is the draw color, blue
void expectPlain(SDL_Color const &color)
{
    EXPECT_EQ(color.r, 0);
    EXPECT_EQ(color.b, 255);
}

// Creates a device, an offscreen GPU renderer drawing to a texture, and the red fragment shader for each test, or
// skips the test if no driver works on this machine or the device does not accept DXIL. The device holds the video
// subsystem, and TearDown quits SDL so that these tests do not depend on each other's state.
class GPURenderStateLifetime : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        device_ = GPUDevice(ALL_FORMATS, false);
        if (!device_)
        {
            GTEST_SKIP() << "The GPU device could not be created: " << SDL_GetError();
        }
        if (!(device_.getShaderFormats() & SDL_GPU_SHADERFORMAT_DXIL))
        {
            GTEST_SKIP() << "The device (" << device_.getDriver() << ") doesn't accept the test shader's format, DXIL";
        }
        renderer_ = Renderer(device_, Window());
        ASSERT_TRUE(renderer_) << SDL_GetError();
        target_ = renderer_.createTexture(SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, SIZE, SIZE);
        ASSERT_TRUE(target_) << SDL_GetError();
        ASSERT_TRUE(renderer_.setTarget(target_)) << SDL_GetError();
        redShader_ = GPUShader(device_, redShaderInfo());
        ASSERT_TRUE(redShader_) << SDL_GetError();
        info_.fragment_shader = redShader_.get();
    }

    void TearDown() override
    {
        target_.reset();
        renderer_.reset();
        redShader_.reset();
        device_.reset();
        SDL_Quit();
    }

    // Fills the target with the draw color, through the current render state if there is one, and returns the color
    // of its top-left pixel
    SDL_Color fill(Renderer &renderer)
    {
        SDL_Color color{0, 0, 0, 0};
        EXPECT_TRUE(renderer.setDrawColor(0, 0, 255, 255));
        EXPECT_TRUE(renderer.fillRect(nullptr));
        Surface pixels = renderer.readPixels();
        EXPECT_TRUE(pixels) << SDL_GetError();
        if (pixels)
        {
            EXPECT_TRUE(pixels.readPixel(0, 0, color.r, color.g, color.b, color.a));
        }
        return color;
    }

    GPUDevice device_;
    Renderer renderer_;
    Texture target_;
    GPUShader redShader_;
    SDL_GPURenderStateCreateInfo info_{}; // A state that draws with the red fragment shader
};

} // namespace

// Destroying the current state clears it from the renderer, at the end of a scope and with reset
TEST_F(GPURenderStateLifetime, DestroyingTheCurrentStateClearsIt)
{
    {
        GPURenderState a = renderer_.createGPURenderState(info_);
        ASSERT_TRUE(a);
        ASSERT_TRUE(renderer_.setGPURenderState(a));
        expectRed(fill(renderer_));
    }
    expectPlain(fill(renderer_));
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    ASSERT_TRUE(renderer_.setGPURenderState(b));
    expectRed(fill(renderer_));
    b.reset();
    expectPlain(fill(renderer_));
}

// Destroying a state that is not current leaves the current one in place
TEST_F(GPURenderStateLifetime, DestroyingAnotherStateKeepsTheCurrentOne)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    b.reset();
    expectRed(fill(renderer_));
}

// Destroying a state that was current but was replaced leaves the new current state in place
TEST_F(GPURenderStateLifetime, DestroyingAFormerlyCurrentStateKeepsTheNewOne)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    ASSERT_TRUE(renderer_.setGPURenderState(b));
    a.reset();
    expectRed(fill(renderer_));
    b.reset();
    expectPlain(fill(renderer_));
}

// A state stays current when it is moved, by construction or by assignment
TEST_F(GPURenderStateLifetime, MovedStateStaysCurrent)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    GPURenderState b(std::move(a));
    a.reset(); // NOLINT(bugprone-use-after-move,clang-analyzer-cplusplus.Move)
    expectRed(fill(renderer_));
    GPURenderState c;
    c = std::move(b);
    expectRed(fill(renderer_));
    c.reset();
    expectPlain(fill(renderer_));
}

// Resetting a state to another one clears the old one from the renderer, and resetting to the same one does nothing
TEST_F(GPURenderStateLifetime, ResetClearsTheOldCurrentState)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    SDL_GPURenderState *raw = SDL_CreateGPURenderState(renderer_.get(), &info_);
    ASSERT_NE(raw, nullptr);
    a.reset(renderer_, raw);
    EXPECT_EQ(a.get(), raw);
    expectPlain(fill(renderer_));
    a.reset(renderer_, raw);
    EXPECT_EQ(a.get(), raw);
}

// A state adopted from a raw pointer is tracked like one the library created
TEST_F(GPURenderStateLifetime, AdoptedStateIsTracked)
{
    SDL_GPURenderState *raw = SDL_CreateGPURenderState(renderer_.get(), &info_);
    ASSERT_NE(raw, nullptr);
    GPURenderState s(renderer_, raw);
    EXPECT_EQ(s.get(), raw);
    ASSERT_TRUE(renderer_.setGPURenderState(s));
    expectRed(fill(renderer_));
    s.reset();
    expectPlain(fill(renderer_));
}

// Adopting with an empty renderer fails and leaves the raw state to the caller
TEST_F(GPURenderStateLifetime, AdoptingWithAnEmptyRendererLeavesTheStateToTheCaller)
{
    SDL_GPURenderState *raw = SDL_CreateGPURenderState(renderer_.get(), &info_);
    ASSERT_NE(raw, nullptr);
    {
        GPURenderState s(Renderer(), raw);
        EXPECT_FALSE(s);
        EXPECT_EQ(s.get(), nullptr);
        EXPECT_STREQ(SDL_GetError(), "Parameter 'renderer' is invalid");
    }
    SDL_DestroyGPURenderState(raw);
}

// Releasing a state stops tracking it but leaves it set on the renderer
TEST_F(GPURenderStateLifetime, ReleaseLeavesTheStateCurrent)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    SDL_GPURenderState *raw = a.release();
    ASSERT_NE(raw, nullptr);
    EXPECT_FALSE(a);
    expectRed(fill(renderer_));
    ASSERT_TRUE(renderer_.setGPURenderState(GPURenderState()));
    expectPlain(fill(renderer_));
    SDL_DestroyGPURenderState(raw);
}

// A borrowed renderer handle shares the tracking of the renderer it borrows
TEST_F(GPURenderStateLifetime, BorrowedRendererSharesTheTracking)
{
    Renderer view = Renderer::borrow(renderer_.get());
    GPURenderState a(view, info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    expectRed(fill(renderer_));
    a.reset();
    expectPlain(fill(renderer_));
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    ASSERT_TRUE(view.setGPURenderState(b));
    expectRed(fill(renderer_));
    b.reset();
    expectPlain(fill(renderer_));
}

// A renderer refuses a state that belongs to another renderer
TEST_F(GPURenderStateLifetime, SettingAStateOfAnotherRendererFails)
{
    Renderer other(device_, Window());
    ASSERT_TRUE(other) << SDL_GetError();
    GPURenderState foreign = other.createGPURenderState(info_);
    ASSERT_TRUE(foreign);
    EXPECT_FALSE(renderer_.setGPURenderState(foreign));
    EXPECT_STREQ(SDL_GetError(), "The GPU render state belongs to another renderer");
    expectPlain(fill(renderer_));
    EXPECT_TRUE(other.setGPURenderState(foreign));
}

// Destroying a renderer destroys its states first, even with a draw queued that uses one
TEST_F(GPURenderStateLifetime, RendererEmptiesItsStatesBeforeItIsDestroyed)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    renderer_.setDrawColor(0, 0, 255, 255);
    ASSERT_TRUE(renderer_.fillRect(nullptr));
    renderer_.reset();
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);
    EXPECT_EQ(a.get(), nullptr);
    SDL_SetError("unchanged");
    a.reset();
    b.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// Running the renderer's pre-destroy steps empties its states and leaves the renderer usable
TEST_F(GPURenderStateLifetime, PreDestroyStepsEmptyTheStates)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    GPURenderState b = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(b);
    auto block = Sdlx::detail::getObjectState(SDL_GetRendererProperties(renderer_.get()));
    ASSERT_NE(block, nullptr);
    block->runPreDestroySteps();
    EXPECT_FALSE(a);
    EXPECT_FALSE(b);
    EXPECT_TRUE(renderer_);
    expectPlain(fill(renderer_));
    GPURenderState c = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(c);
    ASSERT_TRUE(renderer_.setGPURenderState(c));
    expectRed(fill(renderer_));
    block->runPreDestroySteps();
    EXPECT_FALSE(c);
    expectPlain(fill(renderer_));
}

// Moving the renderer keeps its states tracked, and destroying it afterwards empties them
TEST_F(GPURenderStateLifetime, MovingTheRendererKeepsItsStates)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    Renderer moved(std::move(renderer_));
    EXPECT_TRUE(a);
    expectRed(fill(moved));
    moved.reset();
    EXPECT_FALSE(a);
    SDL_SetError("unchanged");
    a.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// A state reads as empty and makes no SDL call once SDL destroys the renderer by another path
TEST_F(GPURenderStateLifetime, StateIsDroppedOnceSDLDestroysTheRenderer)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    SDL_Renderer *raw = renderer_.release();
    ASSERT_NE(raw, nullptr);
    SDL_DestroyRenderer(raw);
    EXPECT_FALSE(a);
    EXPECT_EQ(a.get(), nullptr);
    float const value = 1.0f;
    EXPECT_FALSE(a.setFragmentUniforms(0, &value, static_cast<Uint32>(sizeof(value))));
    EXPECT_STREQ(SDL_GetError(), "Parameter 'state' is invalid");
    SDL_SetError("unchanged");
    a.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}

// A state reads as empty and makes no SDL call once SDL_Quit has destroyed the renderer
TEST_F(GPURenderStateLifetime, StateIsEmptyAfterQuit)
{
    GPURenderState a = renderer_.createGPURenderState(info_);
    ASSERT_TRUE(a);
    ASSERT_TRUE(renderer_.setGPURenderState(a));
    SDL_Quit();
    EXPECT_FALSE(a);
    SDL_SetError("unchanged");
    a.reset();
    EXPECT_STREQ(SDL_GetError(), "unchanged");
}
