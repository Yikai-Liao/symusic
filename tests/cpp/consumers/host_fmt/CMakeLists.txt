cmake_minimum_required(VERSION 3.21)
project(symusic_consumer_host_fmt LANGUAGES CXX)

# Host adds its own fmt target before embedding symusic; Tier-1 TARGET reuse avoids collisions.
set(FMT_DOC OFF CACHE BOOL "" FORCE)
set(FMT_TEST OFF CACHE BOOL "" FORCE)
set(FMT_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${SYMUSIC_FMT_DIR}" host_fmt EXCLUDE_FROM_ALL)

add_subdirectory("${SYMUSIC_SOURCE_DIR}" symusic)

add_executable(consumer_host_fmt ../main.cpp)
target_compile_definitions(consumer_host_fmt PRIVATE SYMUSIC_CONSUMER_HOST_FMT=1)
target_link_libraries(consumer_host_fmt PRIVATE symusic::symusic fmt::fmt-header-only)

enable_testing()
add_test(NAME consumer_host_fmt COMMAND consumer_host_fmt)
