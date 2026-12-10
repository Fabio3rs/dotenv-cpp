set(TEST_SOURCES
    test.cpp
    test_modern_api.cpp
)

# Add SIMD tests if enabled
if(DOTENV_BUILD_SIMD)
    list(APPEND TEST_SOURCES test_simd.cpp)
endif()

# Add standalone test executables for demonstration
add_executable(test_expected test_expected.cpp)
target_link_libraries(test_expected dotenv_lib)
target_compile_features(test_expected PRIVATE cxx_std_20)

add_executable(test_expected_advanced test_expected_advanced.cpp)
target_link_libraries(test_expected_advanced dotenv_lib)
target_compile_features(test_expected_advanced PRIVATE cxx_std_20)

add_executable(test_process_env test_process_env.cpp)
target_link_libraries(test_process_env dotenv_lib)
target_compile_features(test_process_env PRIVATE cxx_std_20)

# Main test suite with gtest
add_executable(dotenv_tests ${TEST_SOURCES})
target_link_libraries(dotenv_tests dotenv::dotenv GTest::gtest_main)
target_compile_features(dotenv_tests PRIVATE cxx_std_${DOTENV_DETECTED_CXX_STANDARD})

foreach(target test_expected test_expected_advanced)
    target_compile_features(${target} PRIVATE cxx_std_${DOTENV_DETECTED_CXX_STANDARD})
endforeach()
if(WIN32 AND DOTENV_BUILD_SHARED)
    foreach(target dotenv_tests test_expected test_expected_advanced test_process_env)
        set_property(TARGET ${target} PROPERTY
            RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
    endforeach()
endif()
target_compile_definitions(dotenv_tests PRIVATE
    "DOTENV_TEST_FIXTURE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/fixtures\"")
gtest_discover_tests(dotenv_tests)
add_test(NAME dotenv_process_environment
    COMMAND test_process_env "${CMAKE_CURRENT_SOURCE_DIR}/test.env")

if(DOTENV_BUILD_MODULES)
    add_executable(dotenv_module_test
        consumers/module_main.cpp consumers/header_api.cpp)
    target_link_libraries(dotenv_module_test PRIVATE dotenv::modules)
    set_target_properties(dotenv_module_test PROPERTIES
        CXX_SCAN_FOR_MODULES ON CXX_EXTENSIONS OFF)
    add_test(NAME dotenv_module_test COMMAND dotenv_module_test)
endif()

if(DOTENV_INSTALL AND NOT DOTENV_ENABLE_SANITIZERS AND NOT CMAKE_CROSSCOMPILING
   AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}"
   AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}"
   AND NOT IS_ABSOLUTE "${CMAKE_INSTALL_DATADIR}"
   AND (NOT DOTENV_BUILD_MODULES OR CMAKE_VERSION VERSION_GREATER_EQUAL 3.28.4))
    add_test(NAME dotenv_installed_consumers
        COMMAND "${CMAKE_COMMAND}"
            "-DBUILD=${PROJECT_BINARY_DIR}"
            "-DSOURCE=${PROJECT_SOURCE_DIR}"
            "-DLIBDIR=${CMAKE_INSTALL_LIBDIR}"
            "-DVERSION=${PROJECT_VERSION}"
            "-DSHARED=${DOTENV_BUILD_SHARED}"
            "-DMODULES=${DOTENV_BUILD_MODULES}"
            "-DEXPECTED=${DOTENV_HAS_CPP23_EXPECTED}"
            "-DCTEST=${CMAKE_CTEST_COMMAND}"
            "-DGENERATOR=${CMAKE_GENERATOR}"
            "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}"
            "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
            "-DCONFIG=$<CONFIG>"
            "-DCC=${CMAKE_C_COMPILER}"
            "-DCXX=${CMAKE_CXX_COMPILER}"
            "-DC_FLAGS=${CMAKE_C_FLAGS}"
            "-DCXX_FLAGS=${CMAKE_CXX_FLAGS}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/consumers/verify-install.cmake")
    set_tests_properties(dotenv_installed_consumers PROPERTIES TIMEOUT 120)
endif()
