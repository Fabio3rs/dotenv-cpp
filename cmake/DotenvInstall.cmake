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

set(DOTENV_MODULE_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/dotenv/modules")
set(DOTENV_MANIFEST_INSTALL_PATH "${CMAKE_INSTALL_LIBDIR}/dotenv.modules.json")
if(DOTENV_BUILD_MODULES)
    install(TARGETS dotenv_modules EXPORT dotenvModulesTargets
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT development
        FILE_SET cxx_modules DESTINATION "${DOTENV_MODULE_INSTALL_DIR}"
            COMPONENT development)
    install(EXPORT dotenvModulesTargets NAMESPACE dotenv::
        DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}"
        CXX_MODULES_DIRECTORY cxx-modules COMPONENT development)

    function(dotenv_manifest_path result path)
        if(IS_ABSOLUTE "${path}")
            set(relative "${path}")
        elseif(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
            set(relative "${CMAKE_INSTALL_PREFIX}/${path}")
        else()
            file(RELATIVE_PATH relative
                "/__dotenv_prefix__/${CMAKE_INSTALL_LIBDIR}"
                "/__dotenv_prefix__/${path}")
        endif()
        string(REPLACE "\\" "\\\\" relative "${relative}")
        string(REPLACE [=["]=] [=[\"]=] relative "${relative}")
        set(${result} "${relative}" PARENT_SCOPE)
    endfunction()
    dotenv_manifest_path(DOTENV_MANIFEST_SOURCE "${DOTENV_MODULE_INSTALL_DIR}/dotenv.cppm")
    dotenv_manifest_path(DOTENV_MANIFEST_INCLUDE "${DOTENV_HEADER_INSTALL_DIR}")
    string(TOLOWER "${DOTENV_LIBRARY_TYPE}" DOTENV_MANIFEST_LIBRARY_TYPE)
    configure_file(cmake/dotenv.modules.json.in
        "${CMAKE_CURRENT_BINARY_DIR}/dotenv.modules.json" @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/dotenv.modules.json"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT development)
endif()

configure_package_config_file(
    cmake/dotenvConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfig.cmake"
    INSTALL_DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}"
    PATH_VARS DOTENV_MANIFEST_INSTALL_PATH)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/dotenvConfigVersion.cmake"
    DESTINATION "${DOTENV_CMAKE_INSTALL_DIR}" COMPONENT development)
install(FILES LICENSE README.md docs/dotenv-syntax.md docs/modules.md docs/design.md
    DESTINATION "${DOTENV_DOC_INSTALL_DIR}" COMPONENT development)

include("${CMAKE_CURRENT_LIST_DIR}/DotenvPkgConfig.cmake")

if(DOTENV_TOP_LEVEL)
    include("${CMAKE_CURRENT_LIST_DIR}/DotenvPackaging.cmake")
endif()
