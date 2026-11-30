symusic_add_dependency(Catch2)

add_executable(symusic_test test_main.cpp)
target_link_libraries(symusic_test PRIVATE Catch2::Catch2WithMain symusic)
set_property(TARGET symusic_test PROPERTY RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_custom_command(TARGET symusic_test POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/tests/testcases" "$<TARGET_FILE_DIR:symusic_test>/testcases"
)
add_test(NAME symusic_ctest COMMAND symusic_test)
set_tests_properties(symusic_ctest PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/tests")

if(NOT CMAKE_C_COMPILER_LOADED)
    enable_language(C)
endif()
add_executable(symusic_c_abi_test test_c_score_abi.c)
target_include_directories(symusic_c_abi_test PRIVATE "${PROJECT_SOURCE_DIR}/include")
set_target_properties(symusic_c_abi_test PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
)
if(MSVC)
    target_compile_options(symusic_c_abi_test PRIVATE /W4 /WX)
else()
    target_compile_options(symusic_c_abi_test PRIVATE -pedantic-errors -Wall -Wextra -Werror)
endif()
add_test(NAME symusic_c_abi_ctest COMMAND symusic_c_abi_test)
