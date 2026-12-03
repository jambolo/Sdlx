cmake_minimum_required(VERSION 3.24...4.5)

# GTest may already be provided by the parent via FetchContent
if(NOT TARGET GTest::gtest)
    find_package(GTest REQUIRED)
endif()
include(GoogleTest)

# Function to create test executables (not named add_test, which is a CMake command)
function(sdlx_add_test test_name source_file)
    add_executable(${test_name} ${source_file})
    set_target_properties(${test_name} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        COMPILE_WARNING_AS_ERROR ${${PROJECT_NAME}_WARNINGS_AS_ERRORS}
    )
    if(WIN32)
        target_compile_definitions(${test_name}
            PRIVATE
                NOMINMAX
                WIN32_LEAN_AND_MEAN
                VC_EXTRALEAN
                _CRT_SECURE_NO_WARNINGS
                _SECURE_SCL=0
                _SCL_SECURE_NO_WARNINGS
        )
    endif()

    target_link_libraries(${test_name}
        PRIVATE
            ${PROJECT_NAME}::${PROJECT_NAME}
            GTest::gtest
            GTest::gtest_main
    )
    # The library's internal headers (Lifetime.h, Callbacks.h, Take.h), for the tests that check internals
    target_include_directories(${test_name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    # On Windows, copy the DLLs that the test depends on (if any) next to it, so that it can run. This must come before
    # gtest_discover_tests, which runs the test after it is built.
    if(WIN32)
        add_custom_command(TARGET ${test_name} POST_BUILD
            COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:${test_name}>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${test_name}>;$<TARGET_FILE_DIR:${test_name}>>"
            COMMAND_EXPAND_LISTS
        )
    endif()

    gtest_discover_tests(${test_name})
    message(STATUS "Added test executable: ${test_name}")
endfunction()

file(GLOB SOURCES "*.cpp")

message(STATUS "Building tests for ${PROJECT_NAME}")

foreach(FILE ${SOURCES})
    get_filename_component(TEST ${FILE} NAME_WE)
    sdlx_add_test("${PROJECT_NAME}_${TEST}" ${FILE})
endforeach()

# The SDLX_APPLICATION_MAIN program: its main comes from SDL (SDL_main.h through Sdlx/ApplicationMain.h), so it is
# built without gtest_main and registered with add_test. It lives in a subdirectory, so the glob above skips it.
set(APPLICATION_MAIN ${PROJECT_NAME}_ApplicationMain)
add_executable(${APPLICATION_MAIN} ApplicationMain/ApplicationMain.cpp)
set_target_properties(${APPLICATION_MAIN} PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    COMPILE_WARNING_AS_ERROR ${${PROJECT_NAME}_WARNINGS_AS_ERRORS}
)
if(WIN32)
    target_compile_definitions(${APPLICATION_MAIN}
        PRIVATE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
            VC_EXTRALEAN
            _CRT_SECURE_NO_WARNINGS
            _SECURE_SCL=0
            _SCL_SECURE_NO_WARNINGS
    )
endif()
target_link_libraries(${APPLICATION_MAIN} PRIVATE ${PROJECT_NAME}::${PROJECT_NAME})
if(WIN32)
    add_custom_command(TARGET ${APPLICATION_MAIN} POST_BUILD
        COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:${APPLICATION_MAIN}>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${APPLICATION_MAIN}>;$<TARGET_FILE_DIR:${APPLICATION_MAIN}>>"
        COMMAND_EXPAND_LISTS
    )
endif()
add_test(NAME ApplicationMain.RunsIterationsAndExits COMMAND ${APPLICATION_MAIN})
set_tests_properties(ApplicationMain.RunsIterationsAndExits PROPERTIES TIMEOUT 60)
message(STATUS "Added test executable: ${APPLICATION_MAIN}")
