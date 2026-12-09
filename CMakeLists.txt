cmake_minimum_required(VERSION 3.20)
project(vi_spectator_cam VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VI_SPECTATOR_BUILD_TESTS "Build standalone host unit tests" ON)

add_library(vi-spectator-cam SHARED
    src/main.cpp
)

target_include_directories(vi-spectator-cam
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_include_directories(vi-spectator-cam SYSTEM
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/vise
)

if(WIN32)
    set_target_properties(vi-spectator-cam PROPERTIES
        PREFIX ""
        OUTPUT_NAME "vi-spectator-cam"
        SUFFIX ".asi"
    )
    if(MINGW)
        target_link_options(vi-spectator-cam PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()
else()
    set_target_properties(vi-spectator-cam PROPERTIES
        PREFIX ""
        OUTPUT_NAME "vi-spectator-cam"
        SUFFIX ".so"
        CXX_VISIBILITY_PRESET hidden
    )
endif()

if(MSVC)
    target_compile_options(vi-spectator-cam PRIVATE /W4 /WX)
else()
    target_compile_options(vi-spectator-cam PRIVATE -Wall -Wextra -Werror)
endif()

if(VI_SPECTATOR_BUILD_TESTS)
    enable_testing()
    add_executable(vi-spectator-cam-tests
        tests/math_test.cpp
    )
    target_include_directories(vi-spectator-cam-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(vi-spectator-cam-tests PRIVATE /W4 /WX)
    else()
        target_compile_options(vi-spectator-cam-tests PRIVATE -Wall -Wextra -Werror)
    endif()
    add_test(NAME math_and_config COMMAND vi-spectator-cam-tests)
endif()
