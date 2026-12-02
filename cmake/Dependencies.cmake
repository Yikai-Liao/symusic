# Every C++ dependency is a submodule under 3rdparty/, pinned by the repository.
# Installed copies are never searched for, so each build uses the pinned commit.

# Stops with instructions when the named submodules are not checked out.
function(symusic_require_submodules)
    foreach(name IN LISTS ARGN)
        file(GLOB entries "${PROJECT_SOURCE_DIR}/3rdparty/${name}/*")
        if(NOT entries)
            message(FATAL_ERROR
                "3rdparty/${name} is not checked out. Run python3 scripts/update_submodules.py."
            )
        endif()
    endforeach()
endfunction()

function(symusic_add_submodule name)
    symusic_require_submodules(${name})
    add_subdirectory("${PROJECT_SOURCE_DIR}/3rdparty/${name}" "${PROJECT_BINARY_DIR}/3rdparty/${name}"
        EXCLUDE_FROM_ALL
    )
endfunction()
