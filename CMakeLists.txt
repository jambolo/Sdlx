# Sdlx Library

cmake_minimum_required(VERSION 3.28...4.5)
project(Sdlx
    VERSION 0.0.4
    DESCRIPTION "An adaptation of SDL3 to C++"
    LANGUAGES CXX
)

# Feature requirements
include(CMakeDependentOption)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

#########################################################################
# Build settings                                                        #
#########################################################################

option(BUILD_SHARED_LIBS "Build libraries as DLLs" OFF)

# Set default build type if not specified. A project that uses Sdlx chooses its own build type.
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

cmake_dependent_option(${PROJECT_NAME}_BUILD_TESTS
    "Enable building tests for ${PROJECT_NAME}"
    OFF
    "PROJECT_IS_TOP_LEVEL"
    OFF
)

# Install and export rules are generated only when asked for. They install only Sdlx: the installed package finds SDL3
# and SDL3_image with find_dependency, so a project that uses it must provide them.
option(${PROJECT_NAME}_INSTALL "Generate the install and export rules for ${PROJECT_NAME}" ${PROJECT_IS_TOP_LEVEL})

# The SDL3 examples, rewritten to use Sdlx. They are off by default because they are only for reading and running.
option(${PROJECT_NAME}_BUILD_EXAMPLES "Build the ${PROJECT_NAME} examples" OFF)

# Treat compiler warnings in Sdlx and its tests as errors. This is not done with CMAKE_COMPILE_WARNING_AS_ERROR, which
# would also apply to the dependencies that are built from source.
option(${PROJECT_NAME}_WARNINGS_AS_ERRORS "Treat compiler warnings in ${PROJECT_NAME} and its tests as errors" OFF)

if(PROJECT_IS_TOP_LEVEL)
    set(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY "" CACHE PATH "Doxygen output directory (empty to disable)")
else()
    set(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY "")
endif()

#########################################################################
# Dependencies                                                          #
#########################################################################

include(FetchContent)

# Every fetched dependency is SYSTEM, so that Sdlx's warning flags don't report problems in its headers, and
# EXCLUDE_FROM_ALL, so that only what is used gets built and none of its install rules run.

if (${PROJECT_NAME}_BUILD_TESTS)
    FetchContent_Declare(
        GoogleTest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.18.0
        SYSTEM
        EXCLUDE_FROM_ALL
    )
    # Installing GoogleTest is never wanted, and its install rules would fail for targets left out of the build
    set(INSTALL_GTEST OFF CACHE BOOL "Enable installation of googletest" FORCE)
    FetchContent_MakeAvailable(GoogleTest)
endif()

# A parent project may already provide SDL3 or SDL3_image (with add_subdirectory, for example). Use its targets
# instead of adding the library a second time.

if(NOT TARGET SDL3::SDL3)
    # Sdlx calls SDL 3.4 functions (SDL_CreateAnimatedCursor), so an installed SDL3 must be 3.4 or newer
    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.4.20
        GIT_SHALLOW    TRUE
        SYSTEM
        EXCLUDE_FROM_ALL
        FIND_PACKAGE_ARGS 3.4 CONFIG  # Must come last, since it takes every argument after it
    )
    # Installing Sdlx never installs a fetched SDL3
    set(SDL_INSTALL OFF CACHE BOOL "Enable SDL3 installation" FORCE)
    FetchContent_MakeAvailable(SDL3)
endif()

if(NOT TARGET SDL3_image::SDL3_image)
    FetchContent_Declare(
        SDL3_image
        GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
        GIT_TAG        release-3.4.8
        GIT_SHALLOW    TRUE
        GIT_SUBMODULES ""   # Skip the vendored codec libraries; use the built-in decoders
        SYSTEM
        EXCLUDE_FROM_ALL
        FIND_PACKAGE_ARGS 3 CONFIG  # Must come last, since it takes every argument after it
    )
    # Installing Sdlx never installs a fetched SDL3_image
    set(SDLIMAGE_INSTALL OFF CACHE BOOL "Enable SDL3_image installation" FORCE)
    set(SDLIMAGE_VENDORED OFF CACHE BOOL "Use vendored third-party libraries" FORCE)
    set(SDLIMAGE_AVIF OFF CACHE BOOL "Support AVIF images" FORCE)
    set(SDLIMAGE_JXL OFF CACHE BOOL "Support JPEG-XL images" FORCE)
    set(SDLIMAGE_TIF OFF CACHE BOOL "Support TIFF images" FORCE)
    set(SDLIMAGE_WEBP OFF CACHE BOOL "Support WebP images" FORCE)
    FetchContent_MakeAvailable(SDL3_image)
endif()

# include(FetchContent)
# FetchContent_Declare(
#     nlohmann_json
#     GIT_REPOSITORY https://github.com/nlohmann/json.git
#     GIT_TAG v3.12.0
#     GIT_SHALLOW TRUE
# )
# FetchContent_MakeAvailable(nlohmann_json)

# if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
#     find_package(Misc REQUIRED)
# endif()

#########################################################################
# Build                                                                 #
#########################################################################

add_library(${PROJECT_NAME})
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

set(PUBLIC_HEADERS
    include/Sdlx/Application.h
    include/Sdlx/ApplicationMain.h
    include/Sdlx/AudioDevice.h
    include/Sdlx/AudioStream.h
    include/Sdlx/Camera.h
    include/Sdlx/Clipboard.h
    include/Sdlx/Cursor.h
    include/Sdlx/Display.h
    include/Sdlx/Gamepad.h
    include/Sdlx/Enums.h
    include/Sdlx/ErrorSaver.h
    include/Sdlx/Event.h
    include/Sdlx/EventFilter.h
    include/Sdlx/EventWatch.h
    include/Sdlx/FileDialog.h
    include/Sdlx/GPUBuffer.h
    include/Sdlx/GPUCommandBuffer.h
    include/Sdlx/GPUCopyPass.h
    include/Sdlx/GPUDevice.h
    include/Sdlx/GPUFence.h
    include/Sdlx/GPUGraphicsPipeline.h
    include/Sdlx/GPUGraphicsPipelineBuilder.h
    include/Sdlx/GPURenderPass.h
    include/Sdlx/GPURenderState.h
    include/Sdlx/GPUSampler.h
    include/Sdlx/GPUShader.h
    include/Sdlx/GPUTexture.h
    include/Sdlx/GPUTransferBuffer.h
    include/Sdlx/GPUUploader.h
    include/Sdlx/Haptic.h
    include/Sdlx/Hints.h
    include/Sdlx/Joystick.h
    include/Sdlx/Keyboard.h
    include/Sdlx/Memory.h
    include/Sdlx/MessageDialog.h
    include/Sdlx/Mouse.h
    include/Sdlx/Palette.h
    include/Sdlx/PixelFormat.h
    include/Sdlx/Properties.h
    include/Sdlx/Renderer.h
    include/Sdlx/Sdlx.h
    include/Sdlx/Sensor.h
    include/Sdlx/Session.h
    include/Sdlx/Sprite.h
    include/Sdlx/Subsystem.h
    include/Sdlx/Surface.h
    include/Sdlx/Texture.h
    include/Sdlx/TextureAtlas.h
    include/Sdlx/Video.h
    include/Sdlx/VirtualJoystick.h
    include/Sdlx/Window.h
)

set(SOURCES
    src/Application.cpp
    src/AudioDevice.cpp
    src/AudioStream.cpp
    src/Camera.cpp
    src/Clipboard.cpp
    src/Cursor.cpp
    src/Display.cpp
    src/Gamepad.cpp
    src/ErrorSaver.cpp
    src/Event.cpp
    src/EventFilter.cpp
    src/EventWatch.cpp
    src/FileDialog.cpp
    src/GPUBuffer.cpp
    src/GPUCommandBuffer.cpp
    src/GPUCopyPass.cpp
    src/GPUDevice.cpp
    src/GPUFence.cpp
    src/GPUGraphicsPipeline.cpp
    src/GPUGraphicsPipelineBuilder.cpp
    src/GPURenderPass.cpp
    src/GPURenderState.cpp
    src/GPUSampler.cpp
    src/GPUShader.cpp
    src/GPUTexture.cpp
    src/GPUTransferBuffer.cpp
    src/GPUUploader.cpp
    src/Haptic.cpp
    src/HapticEffect.cpp
    src/Hints.cpp
    src/Joystick.cpp
    src/Keyboard.cpp
    src/Lifetime.cpp
    src/Memory.cpp
    src/MessageDialog.cpp
    src/Mouse.cpp
    src/Palette.cpp
    src/PixelFormat.cpp
    src/Properties.cpp
    src/Renderer.cpp
    src/Sdlx.cpp
    src/Sensor.cpp
    src/Session.cpp
    src/Sprite.cpp
    src/StdStreamIO.cpp
    src/Subsystem.cpp
    src/Surface.cpp
    src/Texture.cpp
    src/TextureAtlas.cpp
    src/Video.cpp
    src/VirtualJoystick.cpp
    src/Window.cpp
)

# Internal headers: not installed, and never included by a public header. Sources include them by bare name; the tests
# that check internals get src/ on their include path.
set(PRIVATE_HEADERS
    src/Callbacks.h
    src/Durations.h
    src/GPUCommandBufferState.h
    src/GPURenderStateRegistry.h
    src/GPUShaderLoad.h
    src/HapticState.h
    src/Lifetime.h
    src/StdStreamIO.h
    src/Take.h
)

# The public headers are a file set so that install(TARGETS ... FILE_SET HEADERS) installs them
target_sources(${PROJECT_NAME}
    PRIVATE
        ${SOURCES}
        ${PRIVATE_HEADERS}
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES ${PUBLIC_HEADERS}
)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${PUBLIC_HEADERS} ${SOURCES} ${PRIVATE_HEADERS})

set(PUBLIC_INCLUDE_PATHS
    $<INSTALL_INTERFACE:include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

set(PRIVATE_INCLUDE_PATHS
    .
    ${CMAKE_CURRENT_SOURCE_DIR}/include/${PROJECT_NAME}
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        ${PUBLIC_INCLUDE_PATHS}
    PRIVATE
#         $<TARGET_PROPERTY:nlohmann_json::nlohmann_json,INTERFACE_INCLUDE_DIRECTORIES>
#         $<$<TARGET_EXISTS:Misc::Misc>:$<TARGET_PROPERTY:Misc::Misc,INTERFACE_INCLUDE_DIRECTORIES>>
#         $<$<AND:$<TARGET_EXISTS:Wx::Wx>,$<BOOL:WIN32>>:$<TARGET_PROPERTY:Wx::Wx,INTERFACE_INCLUDE_DIRECTORIES>>
        ${PRIVATE_INCLUDE_PATHS}
)

if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4)
    target_compile_definitions(${PROJECT_NAME}
        PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            VC_EXTRALEAN
            _CRT_SECURE_NO_WARNINGS
            _SECURE_SCL=0
            _SCL_SECURE_NO_WARNINGS
    )
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# The SDL targets are kept out of Sdlx's exports, so SDL3 and SDL3_image need not be in an export set and installing
# Sdlx doesn't install them. The package config (cmake/SdlxConfig.cmake.in) finds them and links them to Sdlx::Sdlx.
# An exported link to SDL3::SDL3 can't be written here, even inside $<INSTALL_INTERFACE:...>: the export resolves the
# name to the fetched target and then requires that target in an export set. $<BUILD_LOCAL_INTERFACE:...> leaves it
# out of both the installed and the build-tree export. SDL3_image is also in the interface, as link-only so that its
# headers stay private: the export of a shared library names each private shared dependency that is not in the
# interface (IMPORTED_LINK_DEPENDENT_LIBRARIES), which would bring the fetched target back into the export.
target_link_libraries(${PROJECT_NAME}
    PUBLIC    $<BUILD_LOCAL_INTERFACE:SDL3::SDL3>
    PRIVATE   $<BUILD_LOCAL_INTERFACE:SDL3_image::SDL3_image>
    INTERFACE $<BUILD_LOCAL_INTERFACE:$<LINK_ONLY:SDL3_image::SDL3_image>>
)

if(${PROJECT_NAME}_WARNINGS_AS_ERRORS)
    set_target_properties(${PROJECT_NAME} PROPERTIES COMPILE_WARNING_AS_ERROR ON)
endif()

target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_17)
set_target_properties(${PROJECT_NAME} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    # The API has no export annotations, so a Windows DLL must export every symbol
    WINDOWS_EXPORT_ALL_SYMBOLS ON
)

# Debug builds of the library have the postfix "d", unless CMAKE_DEBUG_POSTFIX says otherwise. This is set on the
# target, not through CMAKE_DEBUG_POSTFIX, so that it does not affect the other targets in the build.
if(NOT DEFINED CMAKE_DEBUG_POSTFIX)
    set_target_properties(${PROJECT_NAME} PROPERTIES DEBUG_POSTFIX d)
endif()

#configure_file("${PROJECT_SOURCE_DIR}/Version.h.in" "${PROJECT_BINARY_DIR}/Version.h")

#########################################################################
# Documentation                                                         #
#########################################################################

if(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY)
    find_package(Doxygen OPTIONAL_COMPONENTS dot)
    if(Doxygen_FOUND)
        set(DOXYGEN_OUTPUT_DIRECTORY ${${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY})
        # Pass dot's location to Doxygen so the graphs don't depend on PATH. Without Graphviz,
        # Doxygen skips the graphs instead of failing on each one.
        if(Doxygen_dot_FOUND)
            set(DOXYGEN_HAVE_DOT YES)
            get_filename_component(DOXYGEN_DOT_DIR "${DOXYGEN_DOT_EXECUTABLE}" DIRECTORY)
        else()
            set(DOXYGEN_HAVE_DOT NO)
            set(DOXYGEN_DOT_DIR "")
            message(WARNING "Graphviz (dot) not found. Documentation will be generated without graphs.")
        endif()
        configure_file(${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in
                      ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
                      @ONLY)

        add_custom_target(${PROJECT_NAME}_docs
            COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            COMMENT "Generating ${PROJECT_NAME} API documentation with Doxygen"
            VERBATIM
            SOURCES ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
        )

        add_custom_target(docs ALL DEPENDS ${PROJECT_NAME}_docs)
    else()
        message(WARNING "Doxygen not found. Documentation will not be generated.")
    endif()
else()
    if(PROJECT_IS_TOP_LEVEL)
        message(STATUS "${PROJECT_NAME}: Documentation generation is disabled. Set ${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY to enable.")
    endif()
endif()

#########################################################################
# Testing                                                               #
#########################################################################

if(${PROJECT_NAME}_BUILD_TESTS)
    include(GoogleTest)
    include(CTest)
    enable_testing()
    message(STATUS "${PROJECT_NAME}: Testing is enabled")

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test/CMakeLists.txt")
        add_subdirectory(test)
    else()
        message(WARNING "${PROJECT_NAME}: test directory not found")
    endif()
else()
    if(PROJECT_IS_TOP_LEVEL)
        message(STATUS "${PROJECT_NAME}: Testing is disabled. Set ${PROJECT_NAME}_BUILD_TESTS to ON to enable.")
    endif()
endif()

#########################################################################
# Examples                                                              #
#########################################################################

if(${PROJECT_NAME}_BUILD_EXAMPLES)
    message(STATUS "${PROJECT_NAME}: Building examples")
    add_subdirectory(examples)
endif()

#########################################################################
# Installation                                                          #
#########################################################################

if(${PROJECT_NAME}_INSTALL)

    # Configure installation paths
    set(INSTALL_CONFIGDIR ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME})

    # Install the library and headers
    install(TARGETS ${PROJECT_NAME}
        EXPORT ${PROJECT_NAME}-targets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        FILE_SET HEADERS DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )

    # Install the targets file
    install(EXPORT ${PROJECT_NAME}-targets
        FILE ${PROJECT_NAME}Targets.cmake
        NAMESPACE ${PROJECT_NAME}::
        DESTINATION ${INSTALL_CONFIGDIR}
    )

    # Create and install package configuration files. Before 1.0, SameMajorVersion accepts any 0.y.z, so
    # SemanticVersion (4.4), which treats each 0.y as incompatible with the others, is used when it is available.
    set(PACKAGE_COMPATIBILITY SameMajorVersion)
    if(CMAKE_VERSION VERSION_GREATER_EQUAL 4.4)
        set(PACKAGE_COMPATIBILITY SemanticVersion)
    endif()
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY ${PACKAGE_COMPATIBILITY}
    )

    # Check if config template exists
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in)
        configure_package_config_file(
            ${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in
            ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
            INSTALL_DESTINATION ${INSTALL_CONFIGDIR}
        )
    else()
        # Create a basic config file if template doesn't exist
        file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake "
include(CMakeFindDependencyMacro)
include(\${CMAKE_CURRENT_LIST_DIR}/${PROJECT_NAME}Targets.cmake)
")
    endif()

    # Install configuration files
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        DESTINATION ${INSTALL_CONFIGDIR}
    )

    # Export from build tree for development
    export(EXPORT ${PROJECT_NAME}-targets
        FILE ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Targets.cmake
        NAMESPACE ${PROJECT_NAME}::
    )

    # Register package in user's package registry (only if top-level)
    if(PROJECT_IS_TOP_LEVEL)
        export(PACKAGE ${PROJECT_NAME})
    endif()

    # Install documentation if built. A relative output directory is relative to the source directory, which is where
    # Doxygen runs.
    if(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY AND Doxygen_FOUND)
        install(DIRECTORY ${${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY}/html
                DESTINATION ${CMAKE_INSTALL_DOCDIR}
                OPTIONAL)
    endif()

elseif(PROJECT_IS_TOP_LEVEL)
    message(STATUS "${PROJECT_NAME}: Install rules are disabled. Set ${PROJECT_NAME}_INSTALL to ON to enable.")
endif()
