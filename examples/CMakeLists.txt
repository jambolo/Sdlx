cmake_minimum_required(VERSION 3.24...4.5)

# The SDL3 examples, rewritten to use Sdlx. Every example is its own executable. Data files go next to the executable,
# where SDL_GetBasePath() finds them.

function(sdlx_add_example name)
    cmake_parse_arguments(EX "" "" "SOURCES;DATAFILES" ${ARGN})
    if(NOT EX_SOURCES)
        message(FATAL_ERROR "sdlx_add_example(${name}) needs at least one source")
    endif()

    add_executable(${name} ${EX_SOURCES})
    target_link_libraries(${name} PRIVATE ${PROJECT_NAME}::${PROJECT_NAME})
    if(TARGET SDL3::SDL3_main)
        target_link_libraries(${name} PRIVATE SDL3::SDL3_main)
    endif()
    set_target_properties(${name} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        COMPILE_WARNING_AS_ERROR ${${PROJECT_NAME}_WARNINGS_AS_ERRORS}
    )
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    foreach(data IN LISTS EX_DATAFILES)
        add_custom_command(TARGET ${name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/data/${data}" "$<TARGET_FILE_DIR:${name}>/${data}"
        )
    endforeach()

    # On Windows, copy the DLLs that the example depends on (if any) next to it.
    if(WIN32)
        add_custom_command(TARGET ${name} POST_BUILD
            COMMAND "$<$<BOOL:$<TARGET_RUNTIME_DLLS:${name}>>:${CMAKE_COMMAND};-E;copy_if_different;$<TARGET_RUNTIME_DLLS:${name}>;$<TARGET_FILE_DIR:${name}>>"
            COMMAND_EXPAND_LISTS
        )
    endif()
endfunction()

sdlx_add_example(renderer-clear SOURCES renderer/01-clear/clear.cpp)
sdlx_add_example(renderer-primitives SOURCES renderer/02-primitives/primitives.cpp)
sdlx_add_example(renderer-lines SOURCES renderer/03-lines/lines.cpp)
sdlx_add_example(renderer-points SOURCES renderer/04-points/points.cpp)
sdlx_add_example(renderer-rectangles SOURCES renderer/05-rectangles/rectangles.cpp)
sdlx_add_example(renderer-textures SOURCES renderer/06-textures/textures.cpp DATAFILES sample.png)
sdlx_add_example(renderer-streaming-textures SOURCES renderer/07-streaming-textures/streaming-textures.cpp)
sdlx_add_example(renderer-rotating-textures SOURCES renderer/08-rotating-textures/rotating-textures.cpp DATAFILES sample.png)
sdlx_add_example(renderer-scaling-textures SOURCES renderer/09-scaling-textures/scaling-textures.cpp DATAFILES sample.png)
sdlx_add_example(renderer-geometry SOURCES renderer/10-geometry/geometry.cpp DATAFILES sample.png)
sdlx_add_example(renderer-color-mods SOURCES renderer/11-color-mods/color-mods.cpp DATAFILES sample.png)
sdlx_add_example(renderer-viewport SOURCES renderer/14-viewport/viewport.cpp DATAFILES sample.png)
sdlx_add_example(renderer-cliprect SOURCES renderer/15-cliprect/cliprect.cpp DATAFILES sample.png)
sdlx_add_example(renderer-read-pixels SOURCES renderer/17-read-pixels/read-pixels.cpp DATAFILES sample.png)
sdlx_add_example(renderer-debug-text SOURCES renderer/18-debug-text/debug-text.cpp)
sdlx_add_example(renderer-affine-textures SOURCES renderer/19-affine-textures/affine-textures.cpp DATAFILES sample.png)
sdlx_add_example(renderer-blending SOURCES renderer/20-blending/blending.cpp)
sdlx_add_example(audio-simple-playback SOURCES audio/01-simple-playback/simple-playback.cpp)
sdlx_add_example(audio-simple-playback-callback SOURCES audio/02-simple-playback-callback/simple-playback-callback.cpp)
sdlx_add_example(audio-load-wav SOURCES audio/03-load-wav/load-wav.cpp DATAFILES sample.wav)
sdlx_add_example(audio-multiple-streams SOURCES audio/04-multiple-streams/multiple-streams.cpp DATAFILES sample.wav sword.wav)
sdlx_add_example(audio-planar-data SOURCES audio/05-planar-data/planar-data.cpp)
sdlx_add_example(input-joystick-polling SOURCES input/01-joystick-polling/joystick-polling.cpp)
sdlx_add_example(input-joystick-events SOURCES input/02-joystick-events/joystick-events.cpp)
sdlx_add_example(input-gamepad-polling SOURCES input/03-gamepad-polling/gamepad-polling.cpp DATAFILES gamepad_front.png)
sdlx_add_example(input-gamepad-events SOURCES input/04-gamepad-events/gamepad-events.cpp)
sdlx_add_example(input-gamepad-rumble SOURCES input/05-gamepad-rumble/gamepad-rumble.cpp)
sdlx_add_example(camera-read-and-draw SOURCES camera/01-read-and-draw/read-and-draw.cpp)
sdlx_add_example(pen-drawing-lines SOURCES pen/01-drawing-lines/drawing-lines.cpp)
sdlx_add_example(asyncio-load-bitmaps SOURCES asyncio/01-load-bitmaps/load-bitmaps.cpp
    DATAFILES sample.png gamepad_front.png speaker.png icon2x.png)
sdlx_add_example(storage-user SOURCES storage/01-user/user.cpp)
sdlx_add_example(misc-power SOURCES misc/01-power/power.cpp)
sdlx_add_example(misc-clipboard SOURCES misc/02-clipboard/clipboard.cpp)
sdlx_add_example(misc-locale SOURCES misc/03-locale/locale.cpp)
sdlx_add_example(misc-dialog SOURCES misc/04-dialog/dialog.cpp)
sdlx_add_example(demo-snake SOURCES demo/01-snake/snake.cpp)
sdlx_add_example(demo-woodeneye-008 SOURCES demo/02-woodeneye-008/woodeneye-008.cpp)
sdlx_add_example(demo-infinite-monkeys SOURCES demo/03-infinite-monkeys/infinite-monkeys.cpp)
sdlx_add_example(demo-bytepusher SOURCES demo/04-bytepusher/bytepusher.cpp)
sdlx_add_example(gpu-orbital-simulation SOURCES gpu/01-orbital-simulation/orbit.cpp gpu/01-orbital-simulation/math.cpp)
