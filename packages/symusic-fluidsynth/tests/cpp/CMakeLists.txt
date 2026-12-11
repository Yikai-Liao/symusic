if(SYMUSIC_FLUIDSYNTH_CATCH2_DIR AND EXISTS "${SYMUSIC_FLUIDSYNTH_CATCH2_DIR}/CMakeLists.txt")
    add_subdirectory("${SYMUSIC_FLUIDSYNTH_CATCH2_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/Catch2" EXCLUDE_FROM_ALL)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../../../3rdparty/Catch2/CMakeLists.txt")
    add_subdirectory(
        "${CMAKE_CURRENT_SOURCE_DIR}/../../../../3rdparty/Catch2"
        "${CMAKE_CURRENT_BINARY_DIR}/Catch2"
        EXCLUDE_FROM_ALL
    )
else()
    find_package(Catch2 3 REQUIRED)
endif()

add_library(fluid_runtime_fixture SHARED fluid_runtime_fixture.cpp)
target_compile_features(fluid_runtime_fixture PRIVATE cxx_std_20)

add_executable(test_fluid_synth test_fluid_synth.cpp)
target_link_libraries(test_fluid_synth PRIVATE symusic_fluidsynth Catch2::Catch2WithMain)
target_compile_definitions(test_fluid_synth PRIVATE
    SYMUSIC_TEST_FLUID_RUNTIME="$<TARGET_FILE:fluid_runtime_fixture>"
)

if(FLUIDSYNTH_FOUND)
    target_compile_definitions(test_fluid_synth PRIVATE SYMUSIC_TEST_HAS_SYSTEM_FLUIDSYNTH=1)
endif()

add_test(NAME symusic_fluidsynth_cpp_tests COMMAND test_fluid_synth)
