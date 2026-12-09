cmake_minimum_required(VERSION 3.16)

project(ableton_link_pi_display
    VERSION 0.4.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LINK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/link" CACHE PATH "Path to Ableton/link checkout")

if(NOT EXISTS "${LINK_ROOT}/AbletonLinkConfig.cmake")
    message(FATAL_ERROR
        "Ableton/link was not found at ${LINK_ROOT}.\n"
        "Add it with:\n"
        "  git submodule add https://github.com/Ableton/link third_party/link\n"
        "  git submodule update --init --recursive\n"
    )
endif()

include("${LINK_ROOT}/AbletonLinkConfig.cmake")

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)

add_executable(link-pi-display
    src/main.cpp
    src/Config.cpp
    src/DisplayText.cpp
    src/LinkEngine.cpp
    src/SdlRenderer.cpp
)

target_include_directories(link-pi-display
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_link_libraries(link-pi-display
    PRIVATE
        Ableton::Link
        PkgConfig::SDL2
        PkgConfig::SDL2_TTF
        pthread
)

target_compile_options(link-pi-display
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

install(TARGETS link-pi-display DESTINATION bin)

# v0.5 config parser test harness (standalone, no SDL/Link required)
add_executable(config_parser_tests
    tests/config_parser_tests.cpp
    src/Config.cpp
)

target_include_directories(config_parser_tests
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

target_compile_options(config_parser_tests
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
)

# Linux syscall fixture harness. Run with an existing private fixture parent:
# runtime_instance_guard_tests /absolute/private/task-owned/root
# This target does not link SDL/Link and cannot select a production lease path.
add_executable(runtime_instance_guard_tests tests/runtime_instance_guard_tests.cpp)
target_include_directories(runtime_instance_guard_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(runtime_instance_guard_tests PRIVATE -Wall -Wextra -Wpedantic)

# Additive native cache instrumentation target (GNU/Clang ELF --wrap).
# No compatibility hints are set here: the runner owns test-process environment.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_executable(renderer_cache_tests
        tests/renderer_cache_tests.cpp src/SdlRenderer.cpp src/Config.cpp src/DisplayText.cpp)
    target_include_directories(renderer_cache_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(renderer_cache_tests PRIVATE PkgConfig::SDL2 PkgConfig::SDL2_TTF)
    target_compile_options(renderer_cache_tests PRIVATE -Wall -Wextra -Wpedantic)
    foreach(symbol TTF_OpenFont TTF_CloseFont TTF_RenderUTF8_Blended
            SDL_CreateTextureFromSurface SDL_RenderCopy SDL_DestroyTexture SDL_FreeSurface SDL_DestroyRenderer)
        target_link_options(renderer_cache_tests PRIVATE "-Wl,--wrap=${symbol}")
    endforeach()
endif()
