cmake_minimum_required(VERSION 3.21)
project(symusic_consumer_submodule LANGUAGES CXX)

add_subdirectory("${SYMUSIC_SOURCE_DIR}" symusic)
if($CACHE{SYMUSIC_INSTALL})
    message(FATAL_ERROR "Embedded symusic enables installation by default")
endif()

add_executable(consumer_submodule ../main.cpp)
target_link_libraries(consumer_submodule PRIVATE symusic::symusic)

enable_testing()
add_test(NAME consumer_submodule COMMAND consumer_submodule)
