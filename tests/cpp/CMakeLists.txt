symusic_add_submodule(Catch2)

# --- Core Catch2 unit test suite ---
add_executable(symusic_test test_main.cpp)
symusic_apply_warnings(symusic_test)
target_link_libraries(symusic_test PRIVATE Catch2::Catch2WithMain symusic::symusic)
target_include_directories(symusic_test PRIVATE "${PROJECT_SOURCE_DIR}/src")
set_property(TARGET symusic_test PROPERTY RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_custom_command(TARGET symusic_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/tests/testcases" "$<TARGET_FILE_DIR:symusic_test>/testcases"
)
add_test(NAME symusic_ctest COMMAND symusic_test)
set_tests_properties(symusic_ctest PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/tests")

# --- Strict C99 ABI v1 standalone test (no -lm, no symusic link) ---
if(NOT CMAKE_C_COMPILER_LOADED)
    enable_language(C)
endif()
add_executable(symusic_c_abi_test test_c_score_abi.c)
symusic_apply_warnings(symusic_c_abi_test)
target_include_directories(symusic_c_abi_test PRIVATE "${PROJECT_SOURCE_DIR}/include")
set_target_properties(symusic_c_abi_test PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
if(MSVC)
    target_compile_options(symusic_c_abi_test PRIVATE /WX)
else()
    target_compile_options(symusic_c_abi_test PRIVATE -pedantic-errors -Werror)
endif()
add_test(NAME symusic_c_abi_ctest COMMAND symusic_c_abi_test)

# --- Stdlib-only public C++20 header audit (zero third-party include paths) ---
add_executable(symusic_header_audit header_audit.cpp)
symusic_apply_warnings(symusic_header_audit)
target_include_directories(symusic_header_audit PRIVATE "${PROJECT_SOURCE_DIR}/include")
set_target_properties(symusic_header_audit PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
if(MSVC)
    target_compile_options(symusic_header_audit PRIVATE /WX)
else()
    target_compile_options(symusic_header_audit PRIVATE -pedantic-errors -Werror)
endif()
add_test(NAME symusic_header_audit_ctest COMMAND symusic_header_audit)

# --- 4 CMake consumer smoke tests (submodule, fetchcontent, find_package, host_fmt) ---
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/consumers/run_consumer.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/run_consumer.cmake"
    @ONLY
)
foreach(_consumer IN ITEMS submodule fetchcontent find_package host_fmt)
    if(_consumer STREQUAL "find_package" AND NOT SYMUSIC_INSTALL)
        continue()
    endif()
    add_test(
        NAME "symusic_consumer_${_consumer}"
        COMMAND "${CMAKE_COMMAND}"
            "-Dconsumer=${_consumer}"
            "-Dconfig=$<CONFIG>"
            -P "${CMAKE_CURRENT_BINARY_DIR}/run_consumer.cmake"
    )
endforeach()
