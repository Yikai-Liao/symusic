# 4-tier PRIVATE dependency resolution pipeline (CMake 3.21 floor):
#   1. Existing TARGET (reuse host fmt::fmt-header-only / minimidi::minimidi)
#   2. find_package() (system / vcpkg / Conan)
#   3. 3rdparty/ (offline git submodule)
#   4. FetchContent (online fallback; disabled when FETCHCONTENT_FULLY_DISCONNECTED=ON)

include(FetchContent)

macro(_symusic_add_submodule subdir)
    set(_symusic_restore_log_level FALSE)
    if(NOT DEFINED CMAKE_MESSAGE_LOG_LEVEL)
        set(CMAKE_MESSAGE_LOG_LEVEL WARNING)
        set(_symusic_restore_log_level TRUE)
    endif()
    add_subdirectory(
        "${PROJECT_SOURCE_DIR}/3rdparty/${subdir}"
        "${PROJECT_BINARY_DIR}/3rdparty/${subdir}"
        EXCLUDE_FROM_ALL
    )
    if(_symusic_restore_log_level)
        unset(CMAKE_MESSAGE_LOG_LEVEL)
    endif()
endmacro()

# --- fmt (header-only PRIVATE dep inside src/repr.cpp) ---
if(NOT TARGET fmt::fmt-header-only)
    find_package(fmt QUIET CONFIG)
endif()
if(NOT TARGET fmt::fmt-header-only)
    set(FMT_DOC OFF CACHE BOOL "" FORCE)
    set(FMT_TEST OFF CACHE BOOL "" FORCE)
    set(FMT_INSTALL OFF CACHE BOOL "" FORCE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/fmt/CMakeLists.txt")
        _symusic_add_submodule(fmt)
    elseif(FETCHCONTENT_FULLY_DISCONNECTED)
        message(FATAL_ERROR
            "Missing fmt::fmt-header-only and FETCHCONTENT_FULLY_DISCONNECTED is ON. "
            "Provide fmt via find_package/TARGET or run python3 scripts/update_submodules.py."
        )
    else()
        FetchContent_Declare(
            fmt
            GIT_REPOSITORY https://github.com/fmtlib/fmt.git
            GIT_TAG 12.2.1
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(fmt)
    endif()
endif()
if(NOT TARGET fmt::fmt-header-only)
    message(FATAL_ERROR "Failed to resolve fmt::fmt-header-only target.")
endif()

# --- minimidi (header-only PRIVATE dep inside src/io/) ---
if(NOT TARGET minimidi::minimidi)
    find_package(minimidi 0.10 QUIET CONFIG)
endif()
if(NOT TARGET minimidi::minimidi)
    set(MINIMIDI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(MINIMIDI_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
    set(MINIMIDI_INSTALL OFF CACHE BOOL "" FORCE)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/minimidi/CMakeLists.txt")
        _symusic_add_submodule(minimidi)
    elseif(FETCHCONTENT_FULLY_DISCONNECTED)
        message(FATAL_ERROR
            "Missing minimidi::minimidi and FETCHCONTENT_FULLY_DISCONNECTED is ON. "
            "Provide minimidi via find_package/TARGET or run python3 scripts/update_submodules.py."
        )
    else()
        FetchContent_Declare(
            minimidi
            GIT_REPOSITORY https://github.com/lzqlzzq/minimidi.git
            GIT_TAG a0827c896f69f10d08366ebc20bc5075b478ff4b
        )
        FetchContent_MakeAvailable(minimidi)
    endif()
endif()
if(NOT TARGET minimidi::minimidi)
    message(FATAL_ERROR "Failed to resolve minimidi::minimidi target.")
endif()

macro(symusic_resolve_python_dependencies)
    if(NOT TARGET pyvec::pyvec)
        find_package(pyvec QUIET CONFIG)
    endif()
    if(NOT TARGET pyvec::pyvec AND EXISTS "${PROJECT_SOURCE_DIR}/3rdparty/pyvec/CMakeLists.txt")
        set(PYVEC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(PYVEC_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
        set(PYVEC_INSTALL OFF CACHE BOOL "" FORCE)
        _symusic_add_submodule(pyvec)
    endif()
    if(NOT TARGET pyvec::pyvec)
        message(FATAL_ERROR "Missing pyvec::pyvec. Install pyvec or run python3 scripts/update_submodules.py.")
    endif()

    if(NOT COMMAND nanobind_add_module)
        find_package(nanobind QUIET CONFIG)
    endif()
    if(NOT COMMAND nanobind_add_module AND EXISTS "${PROJECT_SOURCE_DIR}/3rdparty/nanobind/CMakeLists.txt")
        _symusic_add_submodule(nanobind)
    endif()
    if(NOT COMMAND nanobind_add_module)
        message(FATAL_ERROR "Missing nanobind_add_module. Install nanobind or run python3 scripts/update_submodules.py.")
    endif()

    if(NOT TARGET zpp_bits::zpp_bits)
        find_package(zpp_bits QUIET CONFIG)
    endif()
    if(NOT TARGET zpp_bits::zpp_bits AND EXISTS "${PROJECT_SOURCE_DIR}/3rdparty/zpp_bits/zpp_bits.h")
        add_library(zpp_bits::zpp_bits INTERFACE IMPORTED)
        target_include_directories(zpp_bits::zpp_bits SYSTEM INTERFACE "${PROJECT_SOURCE_DIR}/3rdparty/zpp_bits")
    endif()
    if(NOT TARGET zpp_bits::zpp_bits)
        message(FATAL_ERROR "Missing zpp_bits::zpp_bits. Install zpp_bits or run python3 scripts/update_submodules.py.")
    endif()
endmacro()

# Helper for tests/cpp/: resolves Catch2 via the same 4-tier pipeline.
macro(symusic_resolve_catch2)
    if(NOT TARGET Catch2::Catch2WithMain)
        find_package(Catch2 3 QUIET CONFIG)
    endif()
    if(NOT TARGET Catch2::Catch2WithMain)
        if(EXISTS "${PROJECT_SOURCE_DIR}/3rdparty/Catch2/CMakeLists.txt")
            _symusic_add_submodule(Catch2)
        elseif(FETCHCONTENT_FULLY_DISCONNECTED)
            message(FATAL_ERROR
                "Missing Catch2::Catch2WithMain and FETCHCONTENT_FULLY_DISCONNECTED is ON. "
                "Run python3 scripts/update_submodules.py or install Catch2 v3."
            )
        else()
            FetchContent_Declare(
                Catch2
                GIT_REPOSITORY https://github.com/catchorg/Catch2.git
                GIT_TAG v3.16.1
                GIT_SHALLOW TRUE
            )
            FetchContent_MakeAvailable(Catch2)
        endif()
    endif()
endmacro()
