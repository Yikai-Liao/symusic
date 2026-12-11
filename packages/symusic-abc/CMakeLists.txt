cmake_minimum_required(VERSION 3.21)

project(symusic_abc VERSION 0.1.0 LANGUAGES C)

option(SYMUSIC_ABC_BUILD_TESTS "Build standalone C unit tests for memfs" OFF)
set(SYMUSIC_ABC_ABCMIDI_DIR "" CACHE PATH "Path to unmodified upstream abcmidi sources")

if(NOT SYMUSIC_ABC_ABCMIDI_DIR)
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/../../3rdparty/abcmidi/parseabc.c")
        set(SYMUSIC_ABC_ABCMIDI_DIR "${CMAKE_CURRENT_LIST_DIR}/../../3rdparty/abcmidi")
    elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/third_party/abcmidi/parseabc.c")
        set(SYMUSIC_ABC_ABCMIDI_DIR "${CMAKE_CURRENT_LIST_DIR}/third_party/abcmidi")
    else()
        message(
            FATAL_ERROR
            "Could not find unmodified abcmidi sources. "
            "Initialize 3rdparty/abcmidi or set -DSYMUSIC_ABC_ABCMIDI_DIR=<path>."
        )
    endif()
endif()

# Strict C99 library implementing the zero-/tmp memfs VFS and framed pipe IPC.
add_library(abcmidi_memfs STATIC "${CMAKE_CURRENT_LIST_DIR}/csrc/memfs.c")
target_include_directories(abcmidi_memfs PUBLIC "${CMAKE_CURRENT_LIST_DIR}/csrc")
set_target_properties(abcmidi_memfs PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(abcmidi_memfs PRIVATE -Wall -Wextra -Werror)
elseif(MSVC)
    target_compile_options(abcmidi_memfs PRIVATE /W4 /WX)
    target_compile_definitions(abcmidi_memfs PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

set(abcmidi_abc2midi_wrappers
    "${CMAKE_CURRENT_LIST_DIR}/csrc/parseabc_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/store_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/genmidi_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/midifile_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/queues_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/parser2_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/stresspat_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/music_utils_wrapper.c"
)

set(abcmidi_midi2abc_wrappers
    "${CMAKE_CURRENT_LIST_DIR}/csrc/midifile_wrapper.c"
    "${CMAKE_CURRENT_LIST_DIR}/csrc/midi2abc_wrapper.c"
)

function(symusic_abc_add_tool target_name main_src)
    set(wrapper_sources ${ARGN})
    add_library(${target_name}_objs OBJECT ${wrapper_sources})
    set_target_properties(${target_name}_objs PROPERTIES C_STANDARD 90 C_STANDARD_REQUIRED OFF)
    target_include_directories(
        ${target_name}_objs
        PRIVATE
            "${SYMUSIC_ABC_ABCMIDI_DIR}"
            "${CMAKE_CURRENT_LIST_DIR}/csrc"
    )
    target_compile_definitions(
        ${target_name}_objs
        PRIVATE
            ANSILIBS
            HAVE_CONFIG_H
            _CRT_SECURE_NO_WARNINGS
    )
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        target_compile_options(
            ${target_name}_objs
            PRIVATE
                -Wno-comment
                -Wno-deprecated-non-prototype
                -Wno-knr-promoted-parameter
                -Wno-parentheses
                -Wno-unused-value
        )
    elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        target_compile_options(
            ${target_name}_objs
            PRIVATE
                -Wno-comment
                -Wno-old-style-definition
                -Wno-parentheses
                -Wno-strict-prototypes
                -Wno-unused-value
        )
    elseif(MSVC)
        target_compile_options(
            ${target_name}_objs
            PRIVATE
                /wd4100
                /wd4996
        )
    endif()

    add_executable(${target_name} "${main_src}" $<TARGET_OBJECTS:${target_name}_objs>)
    set_target_properties(${target_name} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(${target_name} PRIVATE abcmidi_memfs)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Werror)
    elseif(MSVC)
        target_compile_options(${target_name} PRIVATE /W4 /WX)
    endif()
    if(NOT WIN32)
        target_link_libraries(${target_name} PRIVATE m)
    endif()
endfunction()

symusic_abc_add_tool(
    abc2midi
    "${CMAKE_CURRENT_LIST_DIR}/csrc/abc2midi_main.c"
    ${abcmidi_abc2midi_wrappers}
)
symusic_abc_add_tool(
    midi2abc
    "${CMAKE_CURRENT_LIST_DIR}/csrc/midi2abc_main.c"
    ${abcmidi_midi2abc_wrappers}
)

if(SKBUILD)
    install(TARGETS abc2midi midi2abc RUNTIME DESTINATION "symusic_abc/bin")
else()
    install(TARGETS abc2midi midi2abc RUNTIME DESTINATION "bin")
endif()

if(SYMUSIC_ABC_BUILD_TESTS)
    enable_testing()
    add_executable(test_memfs "${CMAKE_CURRENT_LIST_DIR}/csrc/test_memfs.c")
    set_target_properties(test_memfs PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
    target_link_libraries(test_memfs PRIVATE abcmidi_memfs)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(test_memfs PRIVATE -Wall -Wextra -Werror)
    elseif(MSVC)
        target_compile_options(test_memfs PRIVATE /W4 /WX)
    endif()
    if(NOT WIN32)
        target_link_libraries(test_memfs PRIVATE m)
    endif()
    add_test(NAME test_memfs COMMAND test_memfs)
endif()
