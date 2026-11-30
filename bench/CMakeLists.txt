_symusic_add_submodule(nanobench)
add_executable(io_bench io_bench.cpp)
target_include_directories(io_bench PRIVATE "${PROJECT_SOURCE_DIR}/examples/cpp")
target_link_libraries(io_bench PRIVATE symusic::symusic nanobench::nanobench)
