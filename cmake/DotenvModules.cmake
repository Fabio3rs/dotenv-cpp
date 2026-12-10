if(CMAKE_VERSION VERSION_LESS 3.28)
    message(FATAL_ERROR "DOTENV_BUILD_MODULES requires CMake 3.28 or newer")
endif()
if(NOT CMAKE_GENERATOR MATCHES "^Ninja( Multi-Config)?$|^Visual Studio 17 2022$")
    message(FATAL_ERROR "DOTENV_BUILD_MODULES requires Ninja or Visual Studio 2022")
endif()
if(DOTENV_INSTALL AND CMAKE_GENERATOR MATCHES "^Visual Studio")
    message(FATAL_ERROR "Installing dotenv modules with MSVC requires the Ninja generator")
endif()
if(NOT ((CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND
         CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 14) OR
        (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND
         CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 16) OR
        (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND MSVC_VERSION GREATER_EQUAL 1934)))
    message(FATAL_ERROR "Dotenv modules require GCC 14+, Clang 16+, or MSVC 19.34+")
endif()

add_library(dotenv_modules STATIC)
add_library(dotenv::modules ALIAS dotenv_modules)
target_sources(dotenv_modules PUBLIC
    FILE_SET cxx_modules TYPE CXX_MODULES
    BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/modules"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/modules/dotenv.cppm")
target_compile_features(dotenv_modules PUBLIC cxx_std_20)
target_link_libraries(dotenv_modules PUBLIC dotenv::dotenv)
set_target_properties(dotenv_modules PROPERTIES
    EXPORT_NAME modules
    OUTPUT_NAME dotenv-modules
    POSITION_INDEPENDENT_CODE ON
    CXX_SCAN_FOR_MODULES ON)
if(NOT DEFINED CMAKE_CXX_EXTENSIONS)
    set_property(TARGET dotenv_modules PROPERTY CXX_EXTENSIONS OFF)
endif()
