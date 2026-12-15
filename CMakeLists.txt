cmake_minimum_required(VERSION 3.20)

set(ANVIL2_VERSION_MAJOR 0)
set(ANVIL2_VERSION_MINOR 1)
set(ANVIL2_VERSION_PATCH 0)
set(ANVIL2_VERSION_STRING "${ANVIL2_VERSION_MAJOR}.${ANVIL2_VERSION_MINOR}.${ANVIL2_VERSION_PATCH}")

if (APPLE)
  project(anvil2-kit VERSION "${ANVIL2_VERSION_STRING}" LANGUAGES C CXX OBJC)
else()
  project(anvil2-kit VERSION "${ANVIL2_VERSION_STRING}" LANGUAGES C CXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(ANVIL2_BUILD_LUA "Build Lua scripting support" ON)
option(ANVIL2_BUILD_BOX2D "Build Box2D support" ON)
option(ANVIL2_BUILD_EXAMPLES "Build examples" ON)
option(ANVIL2_BUILD_DOCS "Build documentation" OFF)
option(ANVIL2_BUILD_SDL "Build SDL" ON)
option(ANVIL2_BUILD_NET "Build network libraries" ON)

option(BUILD_SHARED_LIBS "Build shared libraries" OFF)

if(EMSCRIPTEN)
  set(PLATFORM_WEB TRUE)
  set(PLATFORM "Web")
endif()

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
set(LUA_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/Lua-5.4.7")
set(SOL_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/sol2")
set(BOX2D_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/box2d-3.2.0")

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

set(ANVIL_CORE_SOURCES
  src/anvil2/math/vec2.hpp
  src/anvil2/math/vec2.cpp

  src/anvil2/layout/layout.h
  src/anvil2/layout/layout.cpp

  src/anvil2/random/random.hpp
  src/anvil2/random/random.cpp

  src/anvil2/tween/tween.hpp
  src/anvil2/tween/tween.cpp

  src/anvil2/particle_system/particle_system.h
  src/anvil2/particle_system/particle_system.cpp
)

add_library(anvil2_core STATIC ${ANVIL_CORE_SOURCES})

target_include_directories(anvil2_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
  target_compile_options(anvil2_core PRIVATE
    -Wall
    -Wextra
    -Wpedantic
  )
elseif(MSVC)
  target_compile_options(anvil2_core PRIVATE
    /W4
  )
endif()

target_link_libraries(anvil2_core PUBLIC
  raylib # for particle system
  frameflow::frameflow # for layout abstraction
)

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
)

add_library(anvil2 STATIC ${ANVIL_SOURCES})

target_include_directories(anvil2 PUBLIC
  "${IMGUI_PATH}"
  "${IMGUI_PATH}/misc/cpp"
  "${RLIMGUI_PATH}"
  "${CMAKE_CURRENT_SOURCE_DIR}/external/include" # header-only libraries
)

target_link_libraries(anvil2 PUBLIC
  freetype
  harfbuzz
  fmt::fmt
  PhysFS::PhysFS
  spdlog::spdlog
  SDL3::SDL3
  anvil2_core
)

if (ANVIL2_BUILD_NET)
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/network")
  target_link_libraries(anvil2 PUBLIC anvil2_net)
endif()

if (ANVIL2_BUILD_LUA)
  add_subdirectory("${LUA_PATH}")
  add_subdirectory("${SOL_PATH}")
  target_link_libraries(anvil2 PUBLIC lua_static sol2::sol2)
endif()

if (ANVIL2_BUILD_BOX2D)
  add_subdirectory("${BOX2D_PATH}")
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
