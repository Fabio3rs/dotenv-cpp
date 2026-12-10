include(CMakePackageConfigHelpers)

set(DOTENV_CMAKE_INSTALL_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/dotenv")
set(DOTENV_DOC_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/doc/dotenv")
set(DOTENV_PUBLIC_HEADERS
    include/dotenv.h include/dotenv.hpp
    include/dotenv_errors.h include/dotenv_types.h include/dotenv_mmap.hpp
    "${DOTENV_GENERATED_INCLUDE_DIR}/dotenv_config.h")
if(DOTENV_BUILD_SIMD)
    list(APPEND DOTENV_PUBLIC_HEADERS include/dotenv_simd.hpp)
endif()

install(TARGETS dotenv_lib EXPORT dotenvTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT development
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT runtime
        NAMELINK_COMPONENT development
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}" COMPONENT runtime)
install(FILES ${DOTENV_PUBLIC_HEADERS}
    DESTINATION "${DOTENV_HEADER_INSTALL_DIR}" COMPONENT development)
install(EXPORT dotenvTargets NAMESPACE dotenv::
    DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}" COMPONENT development)

configure_package_config_file(
    cmake/dotenvConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfig.cmake"
    INSTALL_DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}")
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfigVersion.cmake"
    DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}" COMPONENT development)
install(FILES LICENSE README.md docs/dotenv-syntax.md
    DESTINATION "${DOTENV_DOC_INSTALL_DIR}" COMPONENT development)

include("${CMAKE_CURRENT_LIST_DIR}/DotenvPkgConfig.cmake")
