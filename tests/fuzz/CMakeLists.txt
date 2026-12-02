if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "SYMUSIC_BUILD_FUZZERS requires Clang with -fsanitize=fuzzer support")
endif()

add_executable(fuzz_syms fuzz_syms.cpp)
symusic_apply_warnings(fuzz_syms)
target_link_libraries(fuzz_syms PRIVATE symusic::symusic)
target_include_directories(fuzz_syms PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_compile_options(fuzz_syms PRIVATE
    -fsanitize=fuzzer-no-link,address,undefined
    -fno-sanitize-recover=undefined
    -fno-omit-frame-pointer
)
target_link_options(fuzz_syms PRIVATE
    -fsanitize=fuzzer,address,undefined
)
set_property(TARGET fuzz_syms PROPERTY RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
