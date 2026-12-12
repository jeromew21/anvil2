# net/CMakeLists.txt
add_library(anvil2_net STATIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src/anvil2/network/websocket/websocket.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/anvil2/network/websocket/websocket.h"
)

target_include_directories(anvil2_net PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

set(IXWEBSOCKET_PATH "${CMAKE_CURRENT_SOURCE_DIR}/external/IXWebSocket-13.0.0")

if (EMSCRIPTEN)
    target_compile_definitions(anvil2_net PUBLIC ANVIL2_USE_EMSCRIPTEN_WS=1)
    target_link_options(anvil2_net INTERFACE "-lwebsocket.js")
else()
    target_compile_definitions(anvil2_net PUBLIC ANVIL2_USE_IXWEBSOCKET=1)

    set(CACERT_PEM_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cacert.pem")
    set(CACERT_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")

    file(READ "${CACERT_PEM_PATH}" CACERT_HEX HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," CACERT_BYTES "${CACERT_HEX}")

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/cacert.h.in"
        "${CACERT_GENERATED_DIR}/cacert.h"
        @ONLY
    )

    target_include_directories(anvil2_net PRIVATE "${CACERT_GENERATED_DIR}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CACERT_PEM_PATH}")

    # 2. Configure IXWebSocket + TLS backends
    set(USE_TLS ON CACHE BOOL "" FORCE)
    set(USE_ZLIB OFF CACHE BOOL "" FORCE)
    set(IXWEBSOCKET_INSTALL OFF CACHE BOOL "" FORCE)

    if (APPLE)
        set(USE_SECURE_TRANSPORT ON CACHE BOOL "" FORCE)
        set(USE_OPEN_SSL OFF CACHE BOOL "" FORCE)
        set(USE_MBED_TLS OFF CACHE BOOL "" FORCE)
    else()
        include(FetchContent)
        set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
        set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)

        set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
        add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/external/mbedtls-2.28.9")
        # FetchContent_Declare(
        #     mbedtls
        #     GIT_REPOSITORY https://github.com/Mbed-TLS/mbedtls.git
        #     GIT_TAG        v2.28.9
        #     GIT_SHALLOW    TRUE
        # )
        # FetchContent_MakeAvailable(mbedtls)
        unset(CMAKE_POLICY_VERSION_MINIMUM)

        set(MBEDTLS_INCLUDE_DIRS "${mbedtls_SOURCE_DIR}/include" CACHE PATH "" FORCE)
        set(MBEDTLS_LIBRARY mbedtls CACHE STRING "" FORCE)
        set(MBEDX509_LIBRARY mbedx509 CACHE STRING "" FORCE)
        set(MBEDCRYPTO_LIBRARY mbedcrypto CACHE STRING "" FORCE)

        set(USE_MBED_TLS ON CACHE BOOL "" FORCE)
        set(USE_OPEN_SSL OFF CACHE BOOL "" FORCE)
        set(USE_SECURE_TRANSPORT OFF CACHE BOOL "" FORCE)
    endif()

    add_subdirectory("${IXWEBSOCKET_PATH}")
    target_link_libraries(anvil2_net PRIVATE ixwebsocket::ixwebsocket)

    if (WIN32)
        target_link_libraries(anvil2_net PRIVATE ws2_32 crypt32 bcrypt)
    endif()
endif()
