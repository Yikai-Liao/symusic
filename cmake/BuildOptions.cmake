# Standardized 0.7 pure-MIT core CMake options (see docs/v07-proposal/cpp-engineering.md).
option(SYMUSIC_BUILD_PYTHON "Build the nanobind Python extension" OFF)
option(SYMUSIC_BUILD_TESTS "Build the C++20 Catch2 test suite and audits" OFF)
option(SYMUSIC_BUILD_BENCHMARKS "Build the C++20 microbenchmarks" OFF)
option(SYMUSIC_BUILD_EXAMPLES "Build the C++20 examples" OFF)
option(SYMUSIC_BUILD_FUZZERS "Build libFuzzer targets (requires Clang)" OFF)
option(SYMUSIC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(SYMUSIC_INSTALL "Generate install() rules and symusicConfig.cmake" ${PROJECT_IS_TOP_LEVEL})
set(SYMUSIC_PYTHON_STUB "" CACHE FILEPATH
    "Pre-generated _core.pyi from a native build of the same revision (for cross-compiling wheels)"
)

function(symusic_apply_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 $<$<BOOL:${SYMUSIC_WARNINGS_AS_ERRORS}>:/WX>)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic $<$<BOOL:${SYMUSIC_WARNINGS_AS_ERRORS}>:-Werror>)
    endif()
endfunction()
