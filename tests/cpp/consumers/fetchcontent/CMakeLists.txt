cmake_minimum_required(VERSION 3.21)
project(symusic_consumer_fetchcontent LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    symusic
    SOURCE_DIR "${SYMUSIC_SOURCE_DIR}"
)
FetchContent_MakeAvailable(symusic)

add_executable(consumer_fetchcontent ../main.cpp)
target_link_libraries(consumer_fetchcontent PRIVATE symusic::symusic)

enable_testing()
add_test(NAME consumer_fetchcontent COMMAND consumer_fetchcontent)
