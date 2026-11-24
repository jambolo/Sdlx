# Sdlx Library

# 3.24 is needed for FIND_PACKAGE_ARGS in FetchContent_Declare
cmake_minimum_required(VERSION 3.24)
project(Sdlx
    VERSION 0.1.0
    DESCRIPTION "SDL extension library"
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

# Only enable certain features when this is the main project
set(IS_TOP_LEVEL_PROJECT OFF)
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(IS_TOP_LEVEL_PROJECT ON)
endif()

# Set default build type if not specified. A project that uses Sdlx chooses its own build type.
if(IS_TOP_LEVEL_PROJECT AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

cmake_dependent_option(${PROJECT_NAME}_BUILD_TESTS
    "Enable building tests for ${PROJECT_NAME}"
    OFF
    "IS_TOP_LEVEL_PROJECT"
    OFF
)

# Install and export rules are generated only when asked for. They require SDL3 and SDL3_image to be installable
# too, which a project that uses Sdlx may not want.
option(${PROJECT_NAME}_INSTALL "Generate the install and export rules for ${PROJECT_NAME}" ${IS_TOP_LEVEL_PROJECT})

if(IS_TOP_LEVEL_PROJECT)
    set(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY "" CACHE PATH "Doxygen output directory (empty to disable)")
else()
    set(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY "")
endif()

#########################################################################
# Dependencies                                                          #
#########################################################################

if (${PROJECT_NAME}_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        GoogleTest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.18.0
    )
    FetchContent_MakeAvailable(GoogleTest)
endif()

include(FetchContent)

# A parent project may already provide SDL3 or SDL3_image (with add_subdirectory, for example). Use its targets
# instead of adding the library a second time.

if(NOT TARGET SDL3::SDL3)
    FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.4.20
        GIT_SHALLOW    TRUE
        FIND_PACKAGE_ARGS 3 CONFIG
    )
    if(${PROJECT_NAME}_INSTALL)
        # Put a fetched SDL3 in an export set so Sdlx can be exported and installed
        set(SDL_INSTALL ON CACHE BOOL "Enable SDL3 installation" FORCE)
    endif()
    FetchContent_MakeAvailable(SDL3)
endif()

if(NOT TARGET SDL3_image::SDL3_image)
    FetchContent_Declare(
        SDL3_image
        GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
        GIT_TAG        release-3.4.8
        GIT_SHALLOW    TRUE
        GIT_SUBMODULES ""   # Skip the vendored codec libraries; use the built-in decoders
        FIND_PACKAGE_ARGS 3 CONFIG
    )
    if(${PROJECT_NAME}_INSTALL)
        set(SDLIMAGE_INSTALL ON CACHE BOOL "Enable SDL3_image installation" FORCE)
    endif()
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
    include/Sdlx/Cursor.h
    include/Sdlx/GLContext.h
    include/Sdlx/Event.h
    include/Sdlx/GPUBuffer.h
    include/Sdlx/GPUCommandBuffer.h
    include/Sdlx/GPUComputePass.h
    include/Sdlx/GPUComputePipeline.h
    include/Sdlx/GPUCopyPass.h
    include/Sdlx/GPUDevice.h
    include/Sdlx/GPUFence.h
    include/Sdlx/GPUGraphicsPipeline.h
    include/Sdlx/GPURenderPass.h
    include/Sdlx/GPURenderState.h
    include/Sdlx/GPUSampler.h
    include/Sdlx/GPUShader.h
    include/Sdlx/GPUTexture.h
    include/Sdlx/GPUTransferBuffer.h
    include/Sdlx/Palette.h
    include/Sdlx/Renderer.h
    include/Sdlx/Sdlx.h
    include/Sdlx/Sprite.h
    include/Sdlx/Surface.h
    include/Sdlx/Texture.h
    include/Sdlx/Window.h
)

set(SOURCES
    src/Cursor.cpp
    src/GLContext.cpp
    src/Event.cpp
    src/GPUBuffer.cpp
    src/GPUCommandBuffer.cpp
    src/GPUComputePass.cpp
    src/GPUComputePipeline.cpp
    src/GPUCopyPass.cpp
    src/GPUDevice.cpp
    src/GPUFence.cpp
    src/GPUGraphicsPipeline.cpp
    src/GPURenderPass.cpp
    src/GPURenderState.cpp
    src/GPUSampler.cpp
    src/GPUShader.cpp
    src/GPUTexture.cpp
    src/GPUTransferBuffer.cpp
    src/Palette.cpp
    src/Renderer.cpp
    src/Sdlx.cpp
    src/Sprite.cpp
    src/Surface.cpp
    src/Texture.cpp
    src/Window.cpp
)

# The public headers are a file set so that install(TARGETS ... FILE_SET HEADERS) installs them
target_sources(${PROJECT_NAME}
    PRIVATE
        ${SOURCES}
    PUBLIC
        FILE_SET HEADERS
        BASE_DIRS include
        FILES ${PUBLIC_HEADERS}
)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${PUBLIC_HEADERS} ${SOURCES})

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

target_link_libraries(${PROJECT_NAME}
    PUBLIC  SDL3::SDL3
    PRIVATE SDL3_image::SDL3_image
)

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
    if(DOXYGEN_FOUND)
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
    if(IS_TOP_LEVEL_PROJECT)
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
    if(IS_TOP_LEVEL_PROJECT)
        message(STATUS "${PROJECT_NAME}: Testing is disabled. Set ${PROJECT_NAME}_BUILD_TESTS to ON to enable.")
    endif()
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

    # Create and install package configuration files
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion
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
    if(IS_TOP_LEVEL_PROJECT)
        export(PACKAGE ${PROJECT_NAME})
    endif()

    # Install documentation if built. A relative output directory is relative to the source directory, which is where
    # Doxygen runs.
    if(${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY AND DOXYGEN_FOUND)
        install(DIRECTORY ${${PROJECT_NAME}_DOXYGEN_OUTPUT_DIRECTORY}/html
                DESTINATION ${CMAKE_INSTALL_DOCDIR}
                OPTIONAL)
    endif()

elseif(IS_TOP_LEVEL_PROJECT)
    message(STATUS "${PROJECT_NAME}: Install rules are disabled. Set ${PROJECT_NAME}_INSTALL to ON to enable.")
endif()
