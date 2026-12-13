cmake_minimum_required(VERSION 3.21)

project(
    symusic_fluidsynth
    VERSION 0.1.0
    DESCRIPTION "Standalone LGPL-2.1-or-later FluidSynth 2.6+ backend for symusic"
    LANGUAGES C CXX
)

option(SYMUSIC_FLUIDSYNTH_BUILD_PYTHON "Build the symusic_fluidsynth._core nanobind extension" OFF)
option(SYMUSIC_FLUIDSYNTH_BUILD_TESTS "Build C++20 tests for symusic-fluidsynth" OFF)
option(SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED "Build bundled libfluidsynth + Vorbis-only libsndfile (requires CMake 3.25+)" OFF)
option(SYMUSIC_FLUIDSYNTH_INSTALL "Generate install rules and CMake package config" ${PROJECT_IS_TOP_LEVEL})
set(SYMUSIC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../.." CACHE PATH "Optional path to symusic source directory")
set(SYMUSIC_FLUIDSYNTH_NANOBIND_DIR "" CACHE PATH "Optional path to nanobind source directory")
set(SYMUSIC_FLUIDSYNTH_CATCH2_DIR "" CACHE PATH "Optional path to Catch2 source directory")

if(SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED AND CMAKE_VERSION VERSION_LESS 3.25)
    message(FATAL_ERROR "SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED requires CMake 3.25 or newer (found ${CMAKE_VERSION}).")
endif()

if(NOT EXISTS "${SYMUSIC_SOURCE_DIR}/CMakeLists.txt"
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/_build_vendor/symusic/CMakeLists.txt")
    set(SYMUSIC_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/_build_vendor/symusic")
endif()

if(SYMUSIC_FLUIDSYNTH_INSTALL)
    find_package(symusic CONFIG REQUIRED)
elseif(NOT TARGET symusic::symusic)
    set(SYMUSIC_BUILD_PYTHON OFF)
    set(SYMUSIC_BUILD_TESTS OFF)
    set(SYMUSIC_BUILD_BENCHMARKS OFF)
    set(SYMUSIC_BUILD_EXAMPLES OFF)
    set(SYMUSIC_INSTALL OFF)
    add_subdirectory("${SYMUSIC_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/symusic" EXCLUDE_FROM_ALL)
endif()

find_package(Threads REQUIRED)

add_library(symusic_fluidsynth STATIC
    src/fluid_synth.cpp
)
add_library(symusic::fluidsynth ALIAS symusic_fluidsynth)
add_library(symusic_fluidsynth::symusic_fluidsynth ALIAS symusic_fluidsynth)

target_compile_features(symusic_fluidsynth PUBLIC cxx_std_20)
set_target_properties(symusic_fluidsynth PROPERTIES
    CXX_EXTENSIONS OFF
    POSITION_INDEPENDENT_CODE ON
)

target_include_directories(symusic_fluidsynth
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(symusic_fluidsynth
    PUBLIC
        symusic::symusic
    PRIVATE
        Threads::Threads
        ${CMAKE_DL_LIBS}
)

if(MSVC)
    target_compile_options(symusic_fluidsynth PRIVATE /W4 /permissive-)
else()
    target_compile_options(symusic_fluidsynth PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional system libfluidsynth discovery notice (runtime loaded dynamically via dlopen/LoadLibrary).
if(SYMUSIC_FLUIDSYNTH_BUILD_BUNDLED)
    add_subdirectory(cmake/fluidsynth)
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(FLUIDSYNTH QUIET fluidsynth>=2.6)
        if(FLUIDSYNTH_FOUND)
            message(STATUS "symusic-fluidsynth: found system FluidSynth ${FLUIDSYNTH_VERSION} (loaded dynamically at runtime)")
        else()
            message(STATUS "symusic-fluidsynth: system FluidSynth >= 2.6 not found via pkg-config; will resolve dynamically at runtime")
        endif()
    endif()
endif()

if(SYMUSIC_FLUIDSYNTH_BUILD_PYTHON)
    find_package(Python 3.10 REQUIRED COMPONENTS Interpreter Development.Module
        OPTIONAL_COMPONENTS Development.SABIModule)

    if(SYMUSIC_FLUIDSYNTH_NANOBIND_DIR AND EXISTS "${SYMUSIC_FLUIDSYNTH_NANOBIND_DIR}/CMakeLists.txt")
        add_subdirectory("${SYMUSIC_FLUIDSYNTH_NANOBIND_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/nanobind" EXCLUDE_FROM_ALL)
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../3rdparty/nanobind/CMakeLists.txt")
        add_subdirectory(
            "${CMAKE_CURRENT_SOURCE_DIR}/../../3rdparty/nanobind"
            "${CMAKE_CURRENT_BINARY_DIR}/nanobind"
            EXCLUDE_FROM_ALL
        )
    elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/_build_vendor/nanobind/CMakeLists.txt")
        add_subdirectory(
            "${CMAKE_CURRENT_SOURCE_DIR}/_build_vendor/nanobind"
            "${CMAKE_CURRENT_BINARY_DIR}/nanobind"
            EXCLUDE_FROM_ALL
        )
    else()
        execute_process(
            COMMAND "${Python_EXECUTABLE}" -m nanobind --cmake_dir
            OUTPUT_STRIP_TRAILING_WHITESPACE
            OUTPUT_VARIABLE _nb_cmake_dir
            ERROR_QUIET
            RESULT_VARIABLE _nb_rc
        )
        if(_nb_rc EQUAL 0 AND _nb_cmake_dir)
            list(APPEND CMAKE_PREFIX_PATH "${_nb_cmake_dir}")
        endif()
        find_package(nanobind CONFIG REQUIRED)
    endif()

    set(_nb_extra_args)
    if(Python_VERSION VERSION_GREATER_EQUAL 3.12
       AND Python_INTERPRETER_ID STREQUAL "Python"
       AND NOT CMAKE_CXX_COMPILER_ID STREQUAL "Emscripten")
        list(APPEND _nb_extra_args STABLE_ABI)
    endif()

    nanobind_add_module(
        _core
        NB_STATIC
        ${_nb_extra_args}
        python/bindings.cpp
    )
    target_link_libraries(_core PRIVATE symusic_fluidsynth)
    set_target_properties(_core PROPERTIES INTERPROCEDURAL_OPTIMIZATION OFF)

    # nanobind v3.1.0 headers use stdio declarations without including <cstdio>;
    # libc++ does not provide them transitively under limited-API builds.
    get_target_property(_fs_nb_libraries _core LINK_LIBRARIES)
    list(FILTER _fs_nb_libraries INCLUDE REGEX "^nanobind-static($|-)")
    foreach(_fs_nb_target IN ITEMS _core ${_fs_nb_libraries})
        target_compile_options(${_fs_nb_target} PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:$<IF:$<CXX_COMPILER_ID:MSVC>,/FIcstdio,SHELL:-include Python.h -include cstdio>>"
        )
    endforeach()

    if(APPLE)
        set_target_properties(_core PROPERTIES INSTALL_RPATH "@loader_path;@loader_path/_vendor/fluidsynth")
    elseif(UNIX)
        set_target_properties(_core PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/_vendor/fluidsynth")
    endif()

    install(TARGETS _core LIBRARY DESTINATION symusic_fluidsynth)
endif()

if(SYMUSIC_FLUIDSYNTH_BUILD_TESTS)
    include(CTest)
    enable_testing()
    add_subdirectory(tests/cpp)
endif()

if(SYMUSIC_FLUIDSYNTH_INSTALL)
    include(GNUInstallDirs)
    include(CMakePackageConfigHelpers)

    install(TARGETS symusic_fluidsynth
        EXPORT symusic_fluidsynthTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
    install(DIRECTORY include/symusic_fluidsynth
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(EXPORT symusic_fluidsynthTargets
        NAMESPACE symusic_fluidsynth::
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/symusic_fluidsynth"
    )
    configure_package_config_file(
        cmake/symusic_fluidsynthConfig.cmake.in
        "${CMAKE_CURRENT_BINARY_DIR}/symusic_fluidsynthConfig.cmake"
        INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/symusic_fluidsynth"
    )
    write_basic_package_version_file(
        "${CMAKE_CURRENT_BINARY_DIR}/symusic_fluidsynthConfigVersion.cmake"
        VERSION "${PROJECT_VERSION}"
        COMPATIBILITY SameMajorVersion
    )
    install(FILES
        "${CMAKE_CURRENT_BINARY_DIR}/symusic_fluidsynthConfig.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/symusic_fluidsynthConfigVersion.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/symusic_fluidsynth"
    )
endif()
