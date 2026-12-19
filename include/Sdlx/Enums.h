// Enumerations of the values that Sdlx functions take and return.

#pragma once

#include <SDL3/SDL.h>

#include <type_traits>

namespace Sdlx {

//! Tells whether a scoped enumeration is a set of bits that combine.
//!
//! It is false unless specialized. A specialization that derives from std::true_type gives the enumeration the bitwise
//! operators |, &, ^ and ~, their assignment forms, and hasAny and hasAll.
//!
//! @code{.cpp}
//! Window window("Game", 640, 480, Window::Flags::RESIZABLE | Window::Flags::HIGH_PIXEL_DENSITY);
//! if (hasAny(window.getFlags(), Window::Flags::MINIMIZED))
//! {
//!     pause();
//! }
//! @endcode
//!
//! @tparam E The enumeration
template <typename E> struct IsBitmask : std::false_type {};

//! Combines two sets of bits.
//!
//! @param a,b The sets
//! @return The bits that are in either set.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E operator|(E a, E b) noexcept {
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) | static_cast<U>(b));
}

//! Intersects two sets of bits.
//!
//! @param a,b The sets
//! @return The bits that are in both sets.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E operator&(E a, E b) noexcept {
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) & static_cast<U>(b));
}

//! Gives the bits that are in exactly one of two sets.
//!
//! @param a,b The sets
//! @return The bits that are in one set but not the other.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E operator^(E a, E b) noexcept {
    using U = std::underlying_type_t<E>;
    return static_cast<E>(static_cast<U>(a) ^ static_cast<U>(b));
}

//! Complements a set of bits.
//!
//! @param a The set
//! @return Every bit that is not in the set.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E operator~(E a) noexcept {
    using U = std::underlying_type_t<E>;
    return static_cast<E>(~static_cast<U>(a));
}

//! Adds bits to a set.
//!
//! @param a The set to change
//! @param b The bits to add
//! @return a.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E &operator|=(E &a, E b) noexcept {
    return a = a | b;
}

//! Keeps only the bits of a set that are in another.
//!
//! @param a The set to change
//! @param b The bits to keep
//! @return a.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E &operator&=(E &a, E b) noexcept {
    return a = a & b;
}

//! Toggles bits in a set.
//!
//! @param a The set to change
//! @param b The bits to toggle
//! @return a.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr E &operator^=(E &a, E b) noexcept {
    return a = a ^ b;
}

//! Tests whether a set has any of some bits.
//!
//! @param flags The set
//! @param bits The bits to look for
//! @return true if at least one of the bits is in the set.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr bool hasAny(E flags, E bits) noexcept {
    return (flags & bits) != E{};
}

//! Tests whether a set has all of some bits.
//!
//! @param flags The set
//! @param bits The bits to look for
//! @return true if every one of the bits is in the set.
template <typename E, std::enable_if_t<IsBitmask<E>::value, int> = 0> constexpr bool hasAll(E flags, E bits) noexcept {
    return (flags & bits) == bits;
}

//! How drawn pixels are combined with the pixels already there.
//!
//! @see SDL_BlendMode
enum class BlendMode : SDL_BlendMode {
    //! No blending: the source replaces the destination.
    NONE = SDL_BLENDMODE_NONE,
    //! Alpha blending: the source is mixed with the destination by the source alpha.
    BLEND = SDL_BLENDMODE_BLEND,
    //! Alpha blending of a source whose colors are premultiplied by its alpha.
    BLEND_PREMULTIPLIED = SDL_BLENDMODE_BLEND_PREMULTIPLIED,
    //! Additive blending: the source color, scaled by its alpha, is added to the destination.
    ADD = SDL_BLENDMODE_ADD,
    //! Additive blending of a source whose colors are premultiplied by its alpha.
    ADD_PREMULTIPLIED = SDL_BLENDMODE_ADD_PREMULTIPLIED,
    //! Color modulation: the destination color is multiplied by the source color.
    MOD = SDL_BLENDMODE_MOD,
    //! Color multiplication, which also keeps part of the destination where the source is transparent.
    MUL = SDL_BLENDMODE_MUL,
    //! An invalid blend mode.
    INVALID = SDL_BLENDMODE_INVALID,
};

//! How an image is mirrored.
//!
//! @see SDL_FlipMode
enum class FlipMode : std::underlying_type_t<SDL_FlipMode> {
    //! Do not flip.
    NONE = SDL_FLIP_NONE,
    //! Flip horizontally.
    HORIZONTAL = SDL_FLIP_HORIZONTAL,
    //! Flip vertically.
    VERTICAL = SDL_FLIP_VERTICAL,
    //! Flip horizontally and vertically (not a diagonal flip).
    HORIZONTAL_AND_VERTICAL = SDL_FLIP_HORIZONTAL_AND_VERTICAL,
};

//! A format of GPU texture texels.
//!
//! @see SDL_GPUTextureFormat
enum class GPUTextureFormat : std::underlying_type_t<SDL_GPUTextureFormat> {
    //! No format.
    INVALID = SDL_GPU_TEXTUREFORMAT_INVALID,
    //! The A8_UNORM format, the first of the unsigned normalized float color formats.
    A8_UNORM = SDL_GPU_TEXTUREFORMAT_A8_UNORM,
    //! The R8_UNORM format.
    R8_UNORM = SDL_GPU_TEXTUREFORMAT_R8_UNORM,
    //! The R8G8_UNORM format.
    R8G8_UNORM = SDL_GPU_TEXTUREFORMAT_R8G8_UNORM,
    //! The R8G8B8A8_UNORM format.
    R8G8B8A8_UNORM = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    //! The R16_UNORM format.
    R16_UNORM = SDL_GPU_TEXTUREFORMAT_R16_UNORM,
    //! The R16G16_UNORM format.
    R16G16_UNORM = SDL_GPU_TEXTUREFORMAT_R16G16_UNORM,
    //! The R16G16B16A16_UNORM format.
    R16G16B16A16_UNORM = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM,
    //! The R10G10B10A2_UNORM format.
    R10G10B10A2_UNORM = SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM,
    //! The B5G6R5_UNORM format.
    B5G6R5_UNORM = SDL_GPU_TEXTUREFORMAT_B5G6R5_UNORM,
    //! The B5G5R5A1_UNORM format.
    B5G5R5A1_UNORM = SDL_GPU_TEXTUREFORMAT_B5G5R5A1_UNORM,
    //! The B4G4R4A4_UNORM format.
    B4G4R4A4_UNORM = SDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM,
    //! The B8G8R8A8_UNORM format.
    B8G8R8A8_UNORM = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM,
    //! The BC1_RGBA_UNORM format, the first of the compressed unsigned normalized float color formats.
    BC1_RGBA_UNORM = SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM,
    //! The BC2_RGBA_UNORM format.
    BC2_RGBA_UNORM = SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM,
    //! The BC3_RGBA_UNORM format.
    BC3_RGBA_UNORM = SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM,
    //! The BC4_R_UNORM format.
    BC4_R_UNORM = SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM,
    //! The BC5_RG_UNORM format.
    BC5_RG_UNORM = SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM,
    //! The BC7_RGBA_UNORM format.
    BC7_RGBA_UNORM = SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM,
    //! The BC6H_RGB_FLOAT format, a compressed signed float color format.
    BC6H_RGB_FLOAT = SDL_GPU_TEXTUREFORMAT_BC6H_RGB_FLOAT,
    //! The BC6H_RGB_UFLOAT format, a compressed unsigned float color format.
    BC6H_RGB_UFLOAT = SDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT,
    //! The R8_SNORM format, the first of the signed normalized float color formats.
    R8_SNORM = SDL_GPU_TEXTUREFORMAT_R8_SNORM,
    //! The R8G8_SNORM format.
    R8G8_SNORM = SDL_GPU_TEXTUREFORMAT_R8G8_SNORM,
    //! The R8G8B8A8_SNORM format.
    R8G8B8A8_SNORM = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM,
    //! The R16_SNORM format.
    R16_SNORM = SDL_GPU_TEXTUREFORMAT_R16_SNORM,
    //! The R16G16_SNORM format.
    R16G16_SNORM = SDL_GPU_TEXTUREFORMAT_R16G16_SNORM,
    //! The R16G16B16A16_SNORM format.
    R16G16B16A16_SNORM = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM,
    //! The R16_FLOAT format, the first of the signed float color formats.
    R16_FLOAT = SDL_GPU_TEXTUREFORMAT_R16_FLOAT,
    //! The R16G16_FLOAT format.
    R16G16_FLOAT = SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT,
    //! The R16G16B16A16_FLOAT format.
    R16G16B16A16_FLOAT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
    //! The R32_FLOAT format.
    R32_FLOAT = SDL_GPU_TEXTUREFORMAT_R32_FLOAT,
    //! The R32G32_FLOAT format.
    R32G32_FLOAT = SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT,
    //! The R32G32B32A32_FLOAT format.
    R32G32B32A32_FLOAT = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT,
    //! The R11G11B10_UFLOAT format, an unsigned float color format.
    R11G11B10_UFLOAT = SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT,
    //! The R8_UINT format, the first of the unsigned integer color formats.
    R8_UINT = SDL_GPU_TEXTUREFORMAT_R8_UINT,
    //! The R8G8_UINT format.
    R8G8_UINT = SDL_GPU_TEXTUREFORMAT_R8G8_UINT,
    //! The R8G8B8A8_UINT format.
    R8G8B8A8_UINT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UINT,
    //! The R16_UINT format.
    R16_UINT = SDL_GPU_TEXTUREFORMAT_R16_UINT,
    //! The R16G16_UINT format.
    R16G16_UINT = SDL_GPU_TEXTUREFORMAT_R16G16_UINT,
    //! The R16G16B16A16_UINT format.
    R16G16B16A16_UINT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UINT,
    //! The R32_UINT format.
    R32_UINT = SDL_GPU_TEXTUREFORMAT_R32_UINT,
    //! The R32G32_UINT format.
    R32G32_UINT = SDL_GPU_TEXTUREFORMAT_R32G32_UINT,
    //! The R32G32B32A32_UINT format.
    R32G32B32A32_UINT = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_UINT,
    //! The R8_INT format, the first of the signed integer color formats.
    R8_INT = SDL_GPU_TEXTUREFORMAT_R8_INT,
    //! The R8G8_INT format.
    R8G8_INT = SDL_GPU_TEXTUREFORMAT_R8G8_INT,
    //! The R8G8B8A8_INT format.
    R8G8B8A8_INT = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_INT,
    //! The R16_INT format.
    R16_INT = SDL_GPU_TEXTUREFORMAT_R16_INT,
    //! The R16G16_INT format.
    R16G16_INT = SDL_GPU_TEXTUREFORMAT_R16G16_INT,
    //! The R16G16B16A16_INT format.
    R16G16B16A16_INT = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_INT,
    //! The R32_INT format.
    R32_INT = SDL_GPU_TEXTUREFORMAT_R32_INT,
    //! The R32G32_INT format.
    R32G32_INT = SDL_GPU_TEXTUREFORMAT_R32G32_INT,
    //! The R32G32B32A32_INT format.
    R32G32B32A32_INT = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_INT,
    //! The R8G8B8A8_UNORM_SRGB format, the first of the sRGB unsigned normalized color formats.
    R8G8B8A8_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
    //! The B8G8R8A8_UNORM_SRGB format.
    B8G8R8A8_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB,
    //! The BC1_RGBA_UNORM_SRGB format, the first of the compressed sRGB unsigned normalized color formats.
    BC1_RGBA_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB,
    //! The BC2_RGBA_UNORM_SRGB format.
    BC2_RGBA_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM_SRGB,
    //! The BC3_RGBA_UNORM_SRGB format.
    BC3_RGBA_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM_SRGB,
    //! The BC7_RGBA_UNORM_SRGB format.
    BC7_RGBA_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM_SRGB,
    //! The D16_UNORM format, the first of the depth formats.
    D16_UNORM = SDL_GPU_TEXTUREFORMAT_D16_UNORM,
    //! The D24_UNORM format.
    D24_UNORM = SDL_GPU_TEXTUREFORMAT_D24_UNORM,
    //! The D32_FLOAT format.
    D32_FLOAT = SDL_GPU_TEXTUREFORMAT_D32_FLOAT,
    //! The D24_UNORM_S8_UINT format.
    D24_UNORM_S8_UINT = SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT,
    //! The D32_FLOAT_S8_UINT format.
    D32_FLOAT_S8_UINT = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT,
    //! The ASTC_4X4_UNORM format, the first of the compressed ASTC normalized float color formats.
    ASTC_4X4_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM,
    //! The ASTC_5X4_UNORM format.
    ASTC_5X4_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM,
    //! The ASTC_5X5_UNORM format.
    ASTC_5X5_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM,
    //! The ASTC_6X5_UNORM format.
    ASTC_6X5_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM,
    //! The ASTC_6X6_UNORM format.
    ASTC_6X6_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM,
    //! The ASTC_8X5_UNORM format.
    ASTC_8X5_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM,
    //! The ASTC_8X6_UNORM format.
    ASTC_8X6_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM,
    //! The ASTC_8X8_UNORM format.
    ASTC_8X8_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM,
    //! The ASTC_10X5_UNORM format.
    ASTC_10X5_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM,
    //! The ASTC_10X6_UNORM format.
    ASTC_10X6_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM,
    //! The ASTC_10X8_UNORM format.
    ASTC_10X8_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM,
    //! The ASTC_10X10_UNORM format.
    ASTC_10X10_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM,
    //! The ASTC_12X10_UNORM format.
    ASTC_12X10_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM,
    //! The ASTC_12X12_UNORM format.
    ASTC_12X12_UNORM = SDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM,
    //! The ASTC_4X4_UNORM_SRGB format, the first of the compressed sRGB ASTC normalized float color formats.
    ASTC_4X4_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_4x4_UNORM_SRGB,
    //! The ASTC_5X4_UNORM_SRGB format.
    ASTC_5X4_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_5x4_UNORM_SRGB,
    //! The ASTC_5X5_UNORM_SRGB format.
    ASTC_5X5_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_5x5_UNORM_SRGB,
    //! The ASTC_6X5_UNORM_SRGB format.
    ASTC_6X5_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_6x5_UNORM_SRGB,
    //! The ASTC_6X6_UNORM_SRGB format.
    ASTC_6X6_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_6x6_UNORM_SRGB,
    //! The ASTC_8X5_UNORM_SRGB format.
    ASTC_8X5_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_8x5_UNORM_SRGB,
    //! The ASTC_8X6_UNORM_SRGB format.
    ASTC_8X6_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_8x6_UNORM_SRGB,
    //! The ASTC_8X8_UNORM_SRGB format.
    ASTC_8X8_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_8x8_UNORM_SRGB,
    //! The ASTC_10X5_UNORM_SRGB format.
    ASTC_10X5_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_10x5_UNORM_SRGB,
    //! The ASTC_10X6_UNORM_SRGB format.
    ASTC_10X6_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_10x6_UNORM_SRGB,
    //! The ASTC_10X8_UNORM_SRGB format.
    ASTC_10X8_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_10x8_UNORM_SRGB,
    //! The ASTC_10X10_UNORM_SRGB format.
    ASTC_10X10_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_10x10_UNORM_SRGB,
    //! The ASTC_12X10_UNORM_SRGB format.
    ASTC_12X10_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_12x10_UNORM_SRGB,
    //! The ASTC_12X12_UNORM_SRGB format.
    ASTC_12X12_UNORM_SRGB = SDL_GPU_TEXTUREFORMAT_ASTC_12x12_UNORM_SRGB,
    //! The ASTC_4X4_FLOAT format, the first of the compressed ASTC signed float color formats.
    ASTC_4X4_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_4x4_FLOAT,
    //! The ASTC_5X4_FLOAT format.
    ASTC_5X4_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_5x4_FLOAT,
    //! The ASTC_5X5_FLOAT format.
    ASTC_5X5_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_5x5_FLOAT,
    //! The ASTC_6X5_FLOAT format.
    ASTC_6X5_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_6x5_FLOAT,
    //! The ASTC_6X6_FLOAT format.
    ASTC_6X6_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_6x6_FLOAT,
    //! The ASTC_8X5_FLOAT format.
    ASTC_8X5_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_8x5_FLOAT,
    //! The ASTC_8X6_FLOAT format.
    ASTC_8X6_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_8x6_FLOAT,
    //! The ASTC_8X8_FLOAT format.
    ASTC_8X8_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_8x8_FLOAT,
    //! The ASTC_10X5_FLOAT format.
    ASTC_10X5_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_10x5_FLOAT,
    //! The ASTC_10X6_FLOAT format.
    ASTC_10X6_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_10x6_FLOAT,
    //! The ASTC_10X8_FLOAT format.
    ASTC_10X8_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_10x8_FLOAT,
    //! The ASTC_10X10_FLOAT format.
    ASTC_10X10_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_10x10_FLOAT,
    //! The ASTC_12X10_FLOAT format.
    ASTC_12X10_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_12x10_FLOAT,
    //! The ASTC_12X12_FLOAT format.
    ASTC_12X12_FLOAT = SDL_GPU_TEXTUREFORMAT_ASTC_12x12_FLOAT,
};

//! A kind of GPU texture.
//!
//! @see SDL_GPUTextureType
enum class GPUTextureType : std::underlying_type_t<SDL_GPUTextureType> {
    //! The texture is a 2-dimensional image.
    T2D = SDL_GPU_TEXTURETYPE_2D,
    //! The texture is a 2-dimensional array image.
    T2D_ARRAY = SDL_GPU_TEXTURETYPE_2D_ARRAY,
    //! The texture is a 3-dimensional image.
    T3D = SDL_GPU_TEXTURETYPE_3D,
    //! The texture is a cube image.
    CUBE = SDL_GPU_TEXTURETYPE_CUBE,
    //! The texture is a cube array image.
    CUBE_ARRAY = SDL_GPU_TEXTURETYPE_CUBE_ARRAY,
};

//! The ways a GPU texture can be used.
//!
//! @see SDL_GPUTextureUsageFlags
enum class GPUTextureUsageFlags : SDL_GPUTextureUsageFlags {
    //! The texture can be sampled.
    SAMPLER = SDL_GPU_TEXTUREUSAGE_SAMPLER,
    //! The texture can be a color render target.
    COLOR_TARGET = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
    //! The texture can be a depth-stencil target.
    DEPTH_STENCIL_TARGET = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET,
    //! The texture can be read as storage in graphics stages.
    GRAPHICS_STORAGE_READ = SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ,
    //! The texture can be read as storage in the compute stage.
    COMPUTE_STORAGE_READ = SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ,
    //! The texture can be written as storage in the compute stage.
    COMPUTE_STORAGE_WRITE = SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE,
    //! The texture can be read and written in the same compute shader.
    COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE = SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE,
};

//! A set of subsystems.
//!
//! @see SDL_InitFlags
enum class InitFlags : SDL_InitFlags {
    //! The audio subsystem; it initializes the events subsystem too.
    AUDIO = SDL_INIT_AUDIO,
    //! The video subsystem; it initializes the events subsystem too. Initialize it on the main thread.
    VIDEO = SDL_INIT_VIDEO,
    //! The joystick subsystem; it initializes the events subsystem too.
    JOYSTICK = SDL_INIT_JOYSTICK,
    //! The haptic subsystem.
    HAPTIC = SDL_INIT_HAPTIC,
    //! The gamepad subsystem; it initializes the joystick subsystem too.
    GAMEPAD = SDL_INIT_GAMEPAD,
    //! The events subsystem.
    EVENTS = SDL_INIT_EVENTS,
    //! The sensor subsystem; it initializes the events subsystem too.
    SENSOR = SDL_INIT_SENSOR,
    //! The camera subsystem; it initializes the events subsystem too.
    CAMERA = SDL_INIT_CAMERA,
};

//! The state of a battery.
//!
//! @see SDL_PowerState
enum class PowerState : std::underlying_type_t<SDL_PowerState> {
    //! Error determining power status.
    ERROR_STATE = SDL_POWERSTATE_ERROR,
    //! Cannot determine power status.
    UNKNOWN = SDL_POWERSTATE_UNKNOWN,
    //! Not plugged in, running on the battery.
    ON_BATTERY = SDL_POWERSTATE_ON_BATTERY,
    //! Plugged in, no battery available.
    NO_BATTERY = SDL_POWERSTATE_NO_BATTERY,
    //! Plugged in, charging battery.
    CHARGING = SDL_POWERSTATE_CHARGING,
    //! Plugged in, battery charged.
    CHARGED = SDL_POWERSTATE_CHARGED,
};

//! How a texture or surface is filtered when it is scaled.
//!
//! @see SDL_ScaleMode
enum class ScaleMode : std::underlying_type_t<SDL_ScaleMode> {
    //! An invalid mode.
    INVALID = SDL_SCALEMODE_INVALID,
    //! Nearest pixel sampling.
    NEAREST = SDL_SCALEMODE_NEAREST,
    //! Linear filtering.
    LINEAR = SDL_SCALEMODE_LINEAR,
    //! Nearest-pixel sampling with better scaling for pixel art.
    PIXEL_ART = SDL_SCALEMODE_PIXELART,
};

//! Lets InitFlags values be combined with the bitwise operators.
template <> struct IsBitmask<InitFlags> : std::true_type {};

//! Lets GPUTextureUsageFlags values be combined with the bitwise operators.
template <> struct IsBitmask<GPUTextureUsageFlags> : std::true_type {};

} // namespace Sdlx
