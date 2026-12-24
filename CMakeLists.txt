# topspin3 - ReXGlue Recompiled Project (Top Spin 3, Xbox 360)
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(topspin3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT REXSDK_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rexglue-sdk/CMakeLists.txt")
    set(REXSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rexglue-sdk" CACHE PATH "Path to rexglue-sdk source tree")
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/generated/rexglue.cmake")
    include(generated/rexglue.cmake)
else()
    # Fresh clone: codegen hasn't run yet. Configure only the SDK so the
    # `rexglue` tool can be built; reconfigure after `rexglue codegen`.
    if(NOT REXSDK_DIR)
        message(FATAL_ERROR "generated/rexglue.cmake is missing and REXSDK_DIR is not set.")
    endif()
    add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
    message(STATUS "generated/rexglue.cmake not found: configured the SDK only.")
    return()
endif()

set(TS3_SOURCES
    src/main.cpp
    src/topspin3_icon.cpp
    src/topspin3_install.cpp
    src/topspin3_launcher.cpp
    src/topspin3_probe.cpp
    src/topspin3_menu.cpp
    src/topspin3_mouse.cpp
    src/topspin3_overlay.cpp
    src/topspin3_pacing.cpp
    src/topspin3_pause.cpp
    src/topspin3_pc_settings.cpp
    src/topspin3_power.cpp
    src/topspin3_swing.cpp
    src/topspin3_shader_prep.cpp
    src/topspin3_widescreen.cpp
)

if(WIN32)
    add_executable(topspin3 WIN32 ${TS3_SOURCES})
else()
    add_executable(topspin3 ${TS3_SOURCES})
endif()

rexglue_setup_target(topspin3 GPU_PLUGINS xenos)
if(WIN32)
    target_link_libraries(topspin3 PRIVATE dbghelp)
endif()
target_include_directories(topspin3 PRIVATE third_party/rexglue-sdk/thirdparty/xxHash
                                           third_party/rexglue-sdk/thirdparty/stb)

if(NOT WIN32 AND TARGET rexruntime)
    add_custom_command(TARGET topspin3 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:rexruntime> $<TARGET_FILE_DIR:topspin3>
        VERBATIM)
endif()
