include(CMakePackageConfigHelpers)

set(symusic_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/symusic")

install(TARGETS symusic
    EXPORT symusicTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)
install(FILES include/symusic.h DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY include/symusic DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

install(EXPORT symusicTargets
    FILE symusicTargets.cmake
    NAMESPACE symusic::
    DESTINATION "${symusic_package_dir}"
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/symusicConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/symusicConfig.cmake"
    INSTALL_DESTINATION "${symusic_package_dir}"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/symusicConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/symusicConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/symusicConfigVersion.cmake"
    DESTINATION "${symusic_package_dir}"
)
