cmake_minimum_required(VERSION 3.20)

if(APPLE AND NOT DEFINED CMAKE_CXX_COMPILER)
    find_program(HOMEBREW_GPP
        NAMES g++-16 g++-15 g++-14 g++-13
        PATHS /opt/homebrew/bin /usr/local/bin
        NO_DEFAULT_PATH
    )
    if(HOMEBREW_GPP)
        set(CMAKE_CXX_COMPILER "${HOMEBREW_GPP}")
        execute_process(
            COMMAND xcrun --show-sdk-path
            OUTPUT_VARIABLE MACOS_SDK_PATH
            OUTPUT_STRIP_TRAILING_WHITESPACE
        )
        if(MACOS_SDK_PATH)
            set(CMAKE_OSX_SYSROOT "${MACOS_SDK_PATH}" CACHE PATH "" FORCE)
        endif()
    endif()
endif()

project(c166 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE C166_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
)

add_executable(c166 ${C166_SOURCES})

include(CTest)
set(C166_TARGETS c166)

foreach(target IN LISTS C166_TARGETS)
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
        if(NOT MINGW)
            target_compile_options(${target} PRIVATE
                -fsanitize=address,undefined
                -fno-omit-frame-pointer
            )
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endforeach()
