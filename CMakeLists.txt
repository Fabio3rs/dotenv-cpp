cmake_minimum_required(VERSION 3.18)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" DOTENV_VERSION LIMIT_COUNT 1)
project(dotenv VERSION "${DOTENV_VERSION}" LANGUAGES C CXX
    DESCRIPTION "Configuration from .env files for C and C++"
    HOMEPAGE_URL "https://github.com/Fabio3rs/dotenv-cpp")

set(DOTENV_TOP_LEVEL OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(DOTENV_TOP_LEVEL ON)
endif()

option(DOTENV_BUILD_SHARED "Build the shared dotenv library" OFF)
option(DOTENV_BUILD_MODULES "Build the dotenv C++20 named module" OFF)
option(DOTENV_INSTALL "Install the library and consumption metadata" ${DOTENV_TOP_LEVEL})
option(DOTENV_ENABLE_TESTS "Build and register tests" OFF)
option(DOTENV_ENABLE_CPP23_TESTS "Exercise the optional C++23 adapters in tests" ON)
option(DOTENV_BUILD_EXAMPLES "Build example programs" OFF)
option(DOTENV_BUILD_EXE "Build the demonstration executable" OFF)
option(DOTENV_ENABLE_BENCHMARKS "Build Google Benchmark benchmarks" OFF)
option(DOTENV_ENABLE_SANITIZERS "Instrument the library and its in-tree consumers" OFF)
option(DOTENV_ENABLE_WERROR "Treat library warnings as errors" OFF)
option(DOTENV_ENABLE_SIMD "Build experimental x86 AVX2 utilities" OFF)
option(DOTENV_FORCE_CPP23 "Require C++23 expected support for development targets" OFF)

include(GNUInstallDirs)
find_package(Threads REQUIRED)

set(DOTENV_LIBRARY_TYPE STATIC)
if(DOTENV_BUILD_SHARED)
    set(DOTENV_LIBRARY_TYPE SHARED)
endif()
set(DOTENV_BUILD_SIMD OFF)
if(DOTENV_ENABLE_SIMD)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$"
       OR CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"
       OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|i[3-6]86)$")
        message(FATAL_ERROR "DOTENV_ENABLE_SIMD requires GCC or Clang on x86")
    endif()
    set(DOTENV_BUILD_SIMD ON)
endif()

set(DOTENV_GENERATED_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(DOTENV_HEADER_INSTALL_DIR "${CMAKE_INSTALL_INCLUDEDIR}/dotenv")
configure_file(cmake/dotenv_config.h.in "${DOTENV_GENERATED_INCLUDE_DIR}/dotenv_config.h" @ONLY)

add_library(dotenv_lib ${DOTENV_LIBRARY_TYPE}
    src/dotenv.cpp
    src/dotenv_parser.cpp
    src/dotenv_mmap.cpp)
add_library(dotenv::dotenv ALIAS dotenv_lib)
add_library(dotenv::dotenv_lib ALIAS dotenv_lib)
target_compile_features(dotenv_lib PUBLIC cxx_std_20)
if(NOT DEFINED CMAKE_POSITION_INDEPENDENT_CODE OR DOTENV_BUILD_SHARED)
    set_target_properties(dotenv_lib PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
set_target_properties(dotenv_lib PROPERTIES
    EXPORT_NAME dotenv
    OUTPUT_NAME dotenv
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    WINDOWS_EXPORT_ALL_SYMBOLS ON
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
    CXX_SCAN_FOR_MODULES OFF)
target_include_directories(dotenv_lib PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<BUILD_INTERFACE:${DOTENV_GENERATED_INCLUDE_DIR}>"
    "$<INSTALL_INTERFACE:${DOTENV_HEADER_INSTALL_DIR}>")
target_link_libraries(dotenv_lib PRIVATE Threads::Threads)
if(DOTENV_BUILD_SIMD)
    target_sources(dotenv_lib PRIVATE src/dotenv_simd.cpp)
endif()

# Static consumers using only a C linker also need the C++ runtime.
set(DOTENV_CXX_RUNTIME_LIBS ${CMAKE_CXX_IMPLICIT_LINK_LIBRARIES})
if(CMAKE_C_IMPLICIT_LINK_LIBRARIES)
    list(REMOVE_ITEM DOTENV_CXX_RUNTIME_LIBS ${CMAKE_C_IMPLICIT_LINK_LIBRARIES})
endif()
if(DOTENV_CXX_RUNTIME_LIBS)
    list(REMOVE_DUPLICATES DOTENV_CXX_RUNTIME_LIBS)
    if(NOT DOTENV_BUILD_SHARED)
        target_link_libraries(dotenv_lib INTERFACE
            "$<$<LINK_LANGUAGE:C>:${DOTENV_CXX_RUNTIME_LIBS}>")
    endif()
endif()

if(MSVC)
    target_compile_options(dotenv_lib PRIVATE /W4)
    if(DOTENV_ENABLE_WERROR)
        target_compile_options(dotenv_lib PRIVATE /WX)
    endif()
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(dotenv_lib PRIVATE -Wall -Wextra -Wpedantic)
    if(DOTENV_ENABLE_WERROR)
        target_compile_options(dotenv_lib PRIVATE -Werror)
    endif()
endif()
target_compile_options(dotenv_lib PRIVATE ${DOTENV_COMPILER_FLAGS})
target_link_options(dotenv_lib PRIVATE ${DOTENV_LINKER_FLAGS})

if(DOTENV_ENABLE_SANITIZERS)
    if(MSVC OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "Dotenv ASan/UBSan instrumentation requires GCC or Clang")
    endif()
    target_compile_options(dotenv_lib PUBLIC
        "$<BUILD_INTERFACE:-fsanitize=address,undefined;-fno-omit-frame-pointer>")
    target_link_options(dotenv_lib PUBLIC -fsanitize=address,undefined)
endif()

if(DOTENV_BUILD_MODULES)
    include(cmake/DotenvModules.cmake)
endif()

set(DOTENV_DETECTED_CXX_STANDARD 20)
if(DOTENV_FORCE_CPP23 OR DOTENV_BUILD_EXAMPLES OR
   (DOTENV_ENABLE_TESTS AND DOTENV_ENABLE_CPP23_TESTS))
    include(cmake/DotenvFeatureDetection.cmake)
    dotenv_detect_cpp23_features()
    if(DOTENV_HAS_CPP23_EXPECTED)
        set(DOTENV_DETECTED_CXX_STANDARD 23)
    elseif(DOTENV_FORCE_CPP23)
        message(FATAL_ERROR "DOTENV_FORCE_CPP23 requires std::expected")
    endif()
endif()

if(DOTENV_ENABLE_TESTS OR DOTENV_ENABLE_BENCHMARKS)
    include(FetchContent)
endif()
if(DOTENV_ENABLE_TESTS)
    enable_testing()
    if(NOT FETCHCONTENT_SOURCE_DIR_GOOGLETEST)
        find_package(GTest CONFIG QUIET)
    endif()
    if(NOT TARGET GTest::gtest_main)
        set(gtest_force_shared_crt ON CACHE BOOL "Use the shared MSVC runtime for GoogleTest")
        set(BUILD_GMOCK OFF CACHE BOOL "Build GoogleMock")
        set(INSTALL_GTEST OFF CACHE BOOL "Install GoogleTest")
        FetchContent_Declare(googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG f8d7d77c06936315286eb55f8de22cd23c188571) # v1.14.0
        FetchContent_MakeAvailable(googletest)
    endif()
    include(GoogleTest)
    add_subdirectory(tests)
endif()
if(DOTENV_ENABLE_BENCHMARKS)
    find_package(benchmark CONFIG QUIET)
    if(NOT TARGET benchmark::benchmark)
        set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "Build Google Benchmark tests")
        set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "Install Google Benchmark")
        FetchContent_Declare(benchmark
            GIT_REPOSITORY https://github.com/google/benchmark.git
            GIT_TAG 344117638c8ff7e239044fd0fa7085839fc03021) # v1.8.3
        FetchContent_MakeAvailable(benchmark)
        # Benchmark 1.8.3 treats warnings as errors. Clang 23 diagnoses
        # its use of __COUNTER__ when compiling the dependency as C++11.
        if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND
           CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 23)
            target_compile_options(benchmark PRIVATE -Wno-c2y-extensions)
            target_compile_options(benchmark_main PRIVATE -Wno-c2y-extensions)
        endif()
    endif()
    add_subdirectory(benchmarks)
endif()
if(DOTENV_BUILD_EXE)
    add_executable(dotenvexe src/main.cpp)
    target_link_libraries(dotenvexe PRIVATE dotenv::dotenv)
endif()
if(DOTENV_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
if(DOTENV_INSTALL)
    include(cmake/DotenvInstall.cmake)
endif()
