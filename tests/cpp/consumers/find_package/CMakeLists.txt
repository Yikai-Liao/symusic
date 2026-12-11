cmake_minimum_required(VERSION 3.21)
project(symusic_consumer_find_package LANGUAGES CXX)

find_package(symusic 0.7 CONFIG REQUIRED PATHS "${CMAKE_PREFIX_PATH}" NO_DEFAULT_PATH)

add_executable(consumer_find_package ../main.cpp)
target_link_libraries(consumer_find_package PRIVATE symusic::symusic)

enable_testing()
add_test(NAME consumer_find_package COMMAND consumer_find_package)
