if(DOTENV_ENABLE_SANITIZERS)
    message(STATUS "Dotenv CPack generators are disabled for sanitizer builds")
    return()
endif()

set(DOTENV_PACKAGE_CONTACT "dotenv-cpp maintainers <maintainers@dotenv-cpp.invalid>"
    CACHE STRING "Maintainer recorded in generated packages")

set(CPACK_PACKAGE_NAME dotenv)
set(CPACK_PACKAGE_VENDOR dotenv-cpp)
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "${PROJECT_HOMEPAGE_URL}")
set(CPACK_PACKAGE_CONTACT "${DOTENV_PACKAGE_CONTACT}")
set(CPACK_RESOURCE_FILE_LICENSE "${PROJECT_SOURCE_DIR}/LICENSE")
set(CPACK_RESOURCE_FILE_README "${PROJECT_SOURCE_DIR}/README.md")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_VERBATIM_VARIABLES ON)
set(CPACK_SOURCE_GENERATOR "")

string(TOLOWER "${DOTENV_LIBRARY_TYPE}" _dotenv_package_variant)
if(DOTENV_BUILD_MODULES)
    string(APPEND _dotenv_package_variant "-modules")
endif()
set(CPACK_PACKAGE_FILE_NAME
    "dotenv-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}-${_dotenv_package_variant}")

if(NOT DEFINED CPACK_GENERATOR)
    if(WIN32)
        set(CPACK_GENERATOR ZIP)
    else()
        set(CPACK_GENERATOR TGZ)
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            find_program(DOTENV_DPKG_DEB dpkg-deb)
            mark_as_advanced(DOTENV_DPKG_DEB)
            if(DOTENV_DPKG_DEB)
                list(APPEND CPACK_GENERATOR DEB)
            endif()
        endif()
    endif()
endif()

set(CPACK_DEBIAN_PACKAGE_NAME libdotenv-dev)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION libdevel)
set(CPACK_DEBIAN_PACKAGE_PRIORITY optional)

# Only the shared build needs a separate runtime component.
if(DOTENV_BUILD_SHARED)
    set(CPACK_DEB_COMPONENT_INSTALL ON)
    set(CPACK_COMPONENTS_ALL runtime development)
    set(CPACK_COMPONENT_DEVELOPMENT_DEPENDS runtime)
    set(CPACK_DEBIAN_ENABLE_COMPONENT_DEPENDS ON)
    set(CPACK_DEBIAN_DEVELOPMENT_PACKAGE_NAME libdotenv-dev)
    set(CPACK_DEBIAN_RUNTIME_PACKAGE_NAME "libdotenv${PROJECT_VERSION_MAJOR}")
    set(CPACK_DEBIAN_RUNTIME_PACKAGE_SECTION libs)
    set(CPACK_DEBIAN_RUNTIME_PACKAGE_SHLIBDEPS ON)
    install(FILES LICENSE
        DESTINATION "${CMAKE_INSTALL_DATADIR}/doc/libdotenv${PROJECT_VERSION_MAJOR}"
        COMPONENT runtime)
endif()

include(CPack)
