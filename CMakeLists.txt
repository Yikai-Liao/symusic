cmake_minimum_required(VERSION 3.21)
if(POLICY CMP0137)
    cmake_policy(SET CMP0137 NEW)
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum supported macOS version")
project(symusic VERSION 0.7.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_RULE_MESSAGES OFF CACHE BOOL "Show individual Makefile compile and link steps")
set_property(GLOBAL PROPERTY RULE_MESSAGES ${CMAKE_RULE_MESSAGES})

include(GNUInstallDirs)
include(cmake/BuildOptions.cmake)
include(cmake/Dependencies.cmake)

add_library(symusic STATIC
    src/audio.cpp
    src/c_score.cpp
    src/conversion.cpp
    src/event.cpp
    src/io/common.cpp
    src/io/midi.cpp
    src/pianoroll.cpp
    src/repr.cpp
    src/score.cpp
    src/track.cpp
    src/utils.cpp
)
add_library(symusic::symusic ALIAS symusic)

target_compile_features(symusic PUBLIC cxx_std_20)
target_include_directories(symusic
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
if(MSVC)
    target_compile_options(symusic PRIVATE /utf-8 /bigobj /Gm-)
endif()

# fmt (FMT_HEADER_ONLY inside src/repr.cpp) and minimidi (header-only inside src/io/) are
# build-time PRIVATE dependencies; installed static symusic::symusic stays self-contained
# with zero exported third-party targets or headers.
target_link_libraries(symusic
    PRIVATE
        $<BUILD_INTERFACE:fmt::fmt-header-only>
        $<BUILD_INTERFACE:minimidi::minimidi>
)

if(SYMUSIC_BUILD_PYTHON)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/bindings/python/CMakeLists.txt")
        add_subdirectory(bindings/python)
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/py_src/CMakeLists.txt")
        add_subdirectory(py_src)
    else()
        message(FATAL_ERROR "SYMUSIC_BUILD_PYTHON=ON but no Python binding directory was found.")
    endif()
endif()
if(SYMUSIC_BUILD_EXAMPLES)
    add_subdirectory(examples/cpp)
endif()
if(SYMUSIC_BUILD_BENCHMARKS)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/bench/CMakeLists.txt")
        add_subdirectory(bench)
    else()
        message(WARNING "SYMUSIC_BUILD_BENCHMARKS=ON but bench/CMakeLists.txt does not exist yet.")
    endif()
endif()
if(SYMUSIC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/cpp)
endif()
if(SYMUSIC_INSTALL)
    include(cmake/InstallCore.cmake)
endif()

message(STATUS
    "symusic ${PROJECT_VERSION}: Python=${SYMUSIC_BUILD_PYTHON}, tests=${SYMUSIC_BUILD_TESTS}, "
    "benchmarks=${SYMUSIC_BUILD_BENCHMARKS}, examples=${SYMUSIC_BUILD_EXAMPLES}, "
    "install=${SYMUSIC_INSTALL}"
)
