set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wno-reserved-user-defined-literal -Wno-narrowing -Wno-register -fpermissive")
cmake_minimum_required(VERSION 3.22)
project(mcpe061android C CXX)

# Native Android (arm64-v8a) build of libmain.so. Driven by Gradle
# (app/build.gradle -> externalNativeBuild). SDL2 sources are expected in ./SDL2;
# the CI workflow downloads them there.

if(NOT ANDROID)
    message(FATAL_ERROR "Configure this through Gradle / the Android NDK toolchain.")
endif()
if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Only arm64-v8a is supported, got '${ANDROID_ABI}'.")
endif()

# The game is C++03. If the build trips over "reference to 'byte' is ambiguous"
# (std::byte appeared in C++17), pass -DMC_CXX_STANDARD=14.
set(MC_CXX_STANDARD 17 CACHE STRING "C++ standard for the game")
set(CMAKE_CXX_STANDARD ${MC_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
add_compile_options(-march=armv8-a)

get_filename_component(HANDHELD "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
set(SRC_DIR    "${HANDHELD}/src")
set(RAKNET_DIR "${HANDHELD}/project/lib_projects/raknet/jni/RaknetSources")
set(SDL_DIR    "${CMAKE_CURRENT_SOURCE_DIR}/SDL2")

if(NOT EXISTS "${SDL_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "SDL2 sources not found in ${SDL_DIR}")
endif()
if(NOT EXISTS "${SRC_DIR}/main.cpp")
    message(FATAL_ERROR "${SRC_DIR}/main.cpp not found")
endif()

#
# SDL2
#
set(SDL_SHARED ON  CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/SDL2")

# Lets both <SDL.h> and <SDL2/SDL.h> resolve.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/sdlcompat")
file(CREATE_LINK "${SDL_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/sdlcompat/SDL2" SYMBOLIC)

include(FetchContent)

#
# libpng (not part of the NDK; zlib is)
#
set(PNG_SHARED    OFF CACHE BOOL "" FORCE)
set(PNG_STATIC    ON  CACHE BOOL "" FORCE)
set(PNG_FRAMEWORK OFF CACHE BOOL "" FORCE)
set(PNG_TESTS     OFF CACHE BOOL "" FORCE)
set(PNG_TOOLS     OFF CACHE BOOL "" FORCE)
FetchContent_Declare(libpng
    URL https://github.com/pnggroup/libpng/archive/refs/tags/v1.6.59.tar.gz)
FetchContent_MakeAvailable(libpng)

#
# OpenAL Soft, for the game's OpenAL sound backend (the one the web build uses).
# -DMC_WITH_OPENAL=OFF drops it if your sources pick OpenSL ES on Android.
#
option(MC_WITH_OPENAL "Build OpenAL Soft" ON)
if(MC_WITH_OPENAL)
    set(LIBTYPE "STATIC" CACHE STRING "" FORCE)
    set(ALSOFT_UTILS          OFF CACHE BOOL "" FORCE)
    set(ALSOFT_EXAMPLES       OFF CACHE BOOL "" FORCE)
    set(ALSOFT_INSTALL        OFF CACHE BOOL "" FORCE)
    set(ALSOFT_NO_CONFIG_UTIL ON  CACHE BOOL "" FORCE)
    FetchContent_Declare(openal
        URL https://github.com/kcat/openal-soft/archive/refs/tags/1.23.1.tar.gz)
    FetchContent_MakeAvailable(openal)
endif()

# 2013 code under a 2026 Clang.
#   -fsigned-char     ARM's char is unsigned; the web build was tested signed.
#   -ffp-contract=off no fused multiply-add, so worldgen matches other targets.
set(LEGACY_FLAGS
    -w
    -fsigned-char
    -fno-strict-aliasing
    -ffp-contract=off
    -Wno-register
    -Wno-c++11-narrowing
    -Wno-dynamic-exception-spec)

#
# RakNet: real UDP and real threads here, so no MC_WASM.
#
file(GLOB RAKNET_SOURCES "${RAKNET_DIR}/*.cpp")
add_library(raknet STATIC ${RAKNET_SOURCES})
target_include_directories(raknet PUBLIC "${RAKNET_DIR}")
target_compile_options(raknet PRIVATE ${LEGACY_FLAGS})
target_compile_definitions(raknet PRIVATE _LIBCPP_ENABLE_CXX17_REMOVED_FEATURES)

#
# Game
#
file(GLOB_RECURSE GAME_SOURCES "${SRC_DIR}/*.cpp")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/main_android[^/]*\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/main_dedicated\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/main_rpi\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/AppPlatform_win32\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "_web\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/Web[^/]*RakNet[^/]*\\.cpp$")
list(FILTER GAME_SOURCES EXCLUDE REGEX "/src/raknet/")

add_library(main SHARED
    ${GAME_SOURCES}
    native/android_entry.cpp
    native/AppPlatform_sdl_dialog_android.cpp)

# main.cpp alone gets the prefix header: it renames main() and steers the
# platform dispatch to the SDL2 entry point.
set_source_files_properties("${SRC_DIR}/main.cpp" PROPERTIES
    COMPILE_FLAGS "-include ${CMAKE_CURRENT_SOURCE_DIR}/native/mc_entry_prefix.h")

target_include_directories(main PRIVATE
    "${SRC_DIR}"
    "${RAKNET_DIR}"
    "${SDL_DIR}/include"
    "${CMAKE_CURRENT_BINARY_DIR}/sdlcompat"
    "${libpng_SOURCE_DIR}"
    "${libpng_BINARY_DIR}")

# ANDROID itself is already defined by the NDK toolchain.
target_compile_definitions(main PRIVATE
    MC_SDL2
    MC_DATA_DIR="data"
    _LIBCPP_ENABLE_CXX17_REMOVED_FEATURES)

target_compile_options(main PRIVATE ${LEGACY_FLAGS})

target_link_options(main PRIVATE -Wl,--no-undefined)

target_link_libraries(main PRIVATE
    raknet
    SDL2
    png_static
    z
    GLESv1_CM   # native fixed-function GLES 1.1, no GL4ES needed
    EGL
    OpenSLES
    android
    log)

if(MC_WITH_OPENAL)
    target_link_libraries(main PRIVATE OpenAL)
endif()
add_compile_options(-Wno-reserved-user-defined-literal -Wno-narrowing -Wno-register -fpermissive)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../src/client/gui/screens)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../../src/client/gui/screens)
