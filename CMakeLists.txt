cmake_minimum_required(VERSION 3.20)
project(anvil2-kit VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

option(ANVIL2_BUILD_LUA "Build Lua scripting support" ON)
option(ANVIL2_BUILD_BOX2D "Build Box2D support" ON)
option(ANVIL2_BUILD_EXAMPLES "Build examples" ON)
option(ANVIL2_BUILD_DOCS "Build documentation" OFF)
option(ANVIL2_BUILD_SDL "Build SDL" ON)
option(ANVIL2_BUILD_WEBSOCKET_CLIENT "Build WebSocket client" ON)

option(BUILD_SHARED_LIBS "Build shared libraries" OFF)

if(EMSCRIPTEN)
    set(PLATFORM_WEB TRUE)
    set(PLATFORM "Web")
endif()

# Core dependencies
set(IMGUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui-1.92.7")
set(SDL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/SDL-release-3.4.20")
set(RAYLIB_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/raylib-6.2")
set(RLIMGUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/rlImGui-Raylib_6_0")
set(FREETYPE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/freetype-2.15.0")
set(HARFBUZZ_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/harfbuzz-14.6.0")
set(FMT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/fmt-12.1.0")
set(PHYSFS_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/physfs")
set(FRAMEFLOW_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/frameflow")
set(SPDLOG_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/spdlog-1.17.0")
set(IXWEBSOCKET_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/IXWebSocket-13.0.0")

if (ANVIL2_BUILD_SDL)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    add_subdirectory("${SDL_PATH}")

    set(PLATFORM "SDL" CACHE STRING "" FORCE)
    set(SDL_VERSION "3" CACHE STRING "" FORCE)
endif()

set(BUILD_EXAMPLES OFF)
set(BUILD_GAMES OFF)
add_subdirectory("${RAYLIB_PATH}")
unset(BUILD_EXAMPLES)
unset(BUILD_GAMES)

set(FT_DISABLE_PNG ON)
set(FT_DISABLE_BROTLI ON)
set(FT_DISABLE_BZIP2 ON)
set(FT_DISABLE_ZLIB ON)
add_subdirectory("${FREETYPE_PATH}")

add_subdirectory("${HARFBUZZ_PATH}")

set(PHYSFS_BUILD_STATIC ON)
set(PHYSFS_BUILD_SHARED OFF)
set(PHYSFS_BUILD_TEST OFF)
add_subdirectory("${PHYSFS_PATH}")

add_subdirectory("${FMT_PATH}")

add_subdirectory("${FRAMEFLOW_PATH}")

set(SPDLOG_FMT_EXTERNAL ON CACHE BOOL "" FORCE)
add_subdirectory("${SPDLOG_PATH}")

if (ANVIL2_BUILD_LUA)
    set(LUA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Lua-5.4.7")
    set(SOL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/sol2")
    add_subdirectory("${LUA_PATH}")
    add_subdirectory("${SOL_PATH}")
endif()

if (ANVIL2_BUILD_BOX2D)
    set(BOX2D_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/box2d-3.2.0")
    add_subdirectory("${BOX2D_PATH}")
endif()


set(ANVIL_SOURCES
    "${IMGUI_PATH}/imgui.h"
    "${IMGUI_PATH}/imgui.cpp"
    "${IMGUI_PATH}/imgui_widgets.cpp"
    "${IMGUI_PATH}/imgui_tables.cpp"
    "${IMGUI_PATH}/imgui_draw.cpp"
    "${IMGUI_PATH}/imgui_demo.cpp"
    "${IMGUI_PATH}/misc/cpp/imgui_stdlib.h"
    "${IMGUI_PATH}/misc/cpp/imgui_stdlib.cpp"
    "${IMGUI_PATH}/misc/freetype/imgui_freetype.h"
    "${IMGUI_PATH}/misc/freetype/imgui_freetype.cpp"
    "${RLIMGUI_PATH}/rlImGui.cpp"
    src/anvil2/math/vec2.cpp
    src/anvil2/layout/layout.cpp
    src/anvil2/random/random.cpp
    src/anvil2/tween/tween.cpp
    src/anvil2/particle_system/particle_system.cpp
    src/anvil2/network/websocket/websocket.cpp
)

add_library(anvil2 STATIC ${ANVIL_SOURCES})
target_compile_features(anvil2 PUBLIC cxx_std_20)

target_include_directories(anvil2 PUBLIC
    "${IMGUI_PATH}"
    "${IMGUI_PATH}/misc/cpp"
    "${RLIMGUI_PATH}"
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    "${CMAKE_CURRENT_SOURCE_DIR}/external/include"
)

target_link_libraries(anvil2 PUBLIC
    raylib
    freetype
    harfbuzz
    frameflow::frameflow
    fmt::fmt
    PhysFS::PhysFS
    spdlog::spdlog
    SDL3::SDL3
)

if (ANVIL2_BUILD_WEBSOCKET_CLIENT)
    if (EMSCRIPTEN)
        # Web: Use browser-native WebSockets via Emscripten (zero third-party libs)
        target_compile_definitions(anvil2 PRIVATE ANVIL2_USE_EMSCRIPTEN_WS=1)
        target_link_options(anvil2 PRIVATE "-lwebsocket.js")

    else()
        # Read cacert.pem at CMake configure time and generate cacert.h into the build folder
        set(CACERT_PEM_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cacert.pem")
        set(CACERT_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")

        file(READ "${CACERT_PEM_PATH}" CACERT_CONTENT)
        configure_file(
            "${CMAKE_CURRENT_SOURCE_DIR}/cacert.h.in"
            "${CACERT_GENERATED_DIR}/cacert.h"
            @ONLY
        )

        # Make #include "cacert.h" available to your target and re-run CMake if cacert.pem changes
        target_include_directories(anvil2 PRIVATE "${CACERT_GENERATED_DIR}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CACERT_PEM_PATH}")

        # Native (Windows, macOS, Linux): Use IXWebSocket
        target_compile_definitions(anvil2 PRIVATE ANVIL2_USE_IXWEBSOCKET=1)

        set(USE_TLS ON CACHE BOOL "" FORCE)
        set(USE_ZLIB OFF CACHE BOOL "" FORCE) # Keep OFF unless you need permessage-deflate
        set(IXWEBSOCKET_INSTALL OFF CACHE BOOL "" FORCE)

        if (APPLE)
            # macOS / iOS: Built-in SecureTransport (no external TLS library needed)
            set(USE_SECURE_TRANSPORT ON CACHE BOOL "" FORCE)
            set(USE_OPEN_SSL OFF CACHE BOOL "" FORCE)
            set(USE_MBED_TLS OFF CACHE BOOL "" FORCE)

        else()
            # Windows & Linux: Fetch MbedTLS automatically (pure C, no vcpkg/OpenSSL needed)
            set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
            set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
            set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)

            FetchContent_Declare(
                mbedtls
                GIT_REPOSITORY https://github.com/Mbed-TLS/mbedtls.git
                GIT_TAG        v3.6.2
                GIT_SHALLOW    TRUE
            )
            FetchContent_MakeAvailable(mbedtls)

            set(USE_MBED_TLS ON CACHE BOOL "" FORCE)
            set(USE_OPEN_SSL OFF CACHE BOOL "" FORCE)
            set(USE_SECURE_TRANSPORT OFF CACHE BOOL "" FORCE)
        endif()
      
        add_subdirectory("${IXWEBSOCKET_PATH}")
        target_link_libraries(anvil2 PRIVATE ixwebsocket::ixwebsocket)

        if (WIN32)
            target_link_libraries(anvil2 PRIVATE ws2_32 crypt32)
        endif()
    endif()
endif()


if (ANVIL2_BUILD_LUA)
    target_link_libraries(anvil2 PUBLIC lua_static sol2::sol2)
endif()

if (ANVIL2_BUILD_BOX2D)
    target_link_libraries(anvil2 PUBLIC box2d::box2d)
endif()

if (ANVIL2_BUILD_EXAMPLES)
    add_executable(hello-world examples/main.cpp)
    target_link_libraries(hello-world PRIVATE anvil2)
    add_executable(pong examples/pong.cpp)
    target_link_libraries(pong PRIVATE anvil2)
endif()

if (ANVIL2_BUILD_DOCS)
    find_package(Doxygen REQUIRED)

    add_custom_target(anvil2-docs
        COMMAND ${DOXYGEN_EXECUTABLE} ${PROJECT_SOURCE_DIR}/Doxyfile
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
        COMMENT "Generating documentation"
        VERBATIM
    )
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    target_compile_options(anvil2 PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()
