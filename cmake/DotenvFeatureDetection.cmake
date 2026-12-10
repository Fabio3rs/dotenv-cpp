# DotenvFeatureDetection.cmake
# Modern feature detection for dotenv library

include(CheckCXXSourceCompiles)
include(CheckCXXCompilerFlag)

# Function to detect C++23 std::expected support
function(dotenv_detect_cpp23_features)
    # Simplified test that focuses on the essential features
    set(CPP23_TEST_CODE "
        #include <expected>
        #include <string>

        int main() {
            // Test std::expected basic functionality
            std::expected<int, std::string> result = 42;
            if (result.has_value() && *result == 42) {
                // Test std::unexpected
                std::expected<int, std::string> error = std::unexpected(\"error\");
                if (!error.has_value()) {
                    return 0;
                }
            }
            return 1;
        }
    ")

    # Save current flags to restore later
    set(OLD_CXX_FLAGS ${CMAKE_CXX_FLAGS})
    set(OLD_CXX_STANDARD ${CMAKE_CXX_STANDARD})

    # Set C++23 flags explicitly for the test
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++23")
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)

    check_cxx_source_compiles("${CPP23_TEST_CODE}" DOTENV_HAS_CPP23_EXPECTED)

    # Restore original flags
    set(CMAKE_CXX_FLAGS ${OLD_CXX_FLAGS})
    set(CMAKE_CXX_STANDARD ${OLD_CXX_STANDARD})

    if(DOTENV_HAS_CPP23_EXPECTED)
        set(DOTENV_DETECTED_CXX_STANDARD 23 PARENT_SCOPE)
        set(DOTENV_HAS_EXPECTED TRUE PARENT_SCOPE)
        message(STATUS "✅ C++23 std::expected support detected")
    else()
        set(DOTENV_DETECTED_CXX_STANDARD 20 PARENT_SCOPE)
        set(DOTENV_HAS_EXPECTED FALSE PARENT_SCOPE)
        message(STATUS "⚠️  C++23 std::expected not available, falling back to C++20")
    endif()
endfunction()

# Function to detect AVX2 support for SIMD
function(dotenv_detect_avx2_support)
    set(AVX2_TEST_CODE "
        #include <immintrin.h>
        int main() {
            __m256i vec = _mm256_set1_epi8('a');
            __m256i result = _mm256_cmpeq_epi8(vec, vec);
            return _mm256_movemask_epi8(result) == -1 ? 0 : 1;
        }
    ")

    check_cxx_compiler_flag("-mavx2" COMPILER_SUPPORTS_AVX2_FLAG)

    if(COMPILER_SUPPORTS_AVX2_FLAG)
        # Save current compile options
        set(OLD_COMPILE_OPTIONS ${CMAKE_CXX_FLAGS})
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -mavx2")

        check_cxx_source_compiles("${AVX2_TEST_CODE}" DOTENV_HAS_AVX2_RUNTIME)

        # Restore compile options
        set(CMAKE_CXX_FLAGS ${OLD_COMPILE_OPTIONS})

        if(DOTENV_HAS_AVX2_RUNTIME)
            set(DOTENV_AVX2_SUPPORTED TRUE PARENT_SCOPE)
            message(STATUS "✅ AVX2 SIMD support detected")
        else()
            set(DOTENV_AVX2_SUPPORTED FALSE PARENT_SCOPE)
            message(STATUS "⚠️  AVX2 SIMD runtime check failed")
        endif()
    else()
        set(DOTENV_AVX2_SUPPORTED FALSE PARENT_SCOPE)
        message(STATUS "⚠️  AVX2 compiler flag not supported")
    endif()
endfunction()

# Function to get compiler capabilities summary
function(dotenv_print_capabilities)
    message(STATUS "=== Dotenv Compiler Capabilities ===")
    message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
    message(STATUS "C++ Standard: ${DOTENV_DETECTED_CXX_STANDARD}")
    message(STATUS "std::expected: ${DOTENV_HAS_EXPECTED}")

    if(DEFINED DOTENV_AVX2_SUPPORTED)
        message(STATUS "AVX2 SIMD: ${DOTENV_AVX2_SUPPORTED}")
    else()
        message(STATUS "AVX2 SIMD: Not tested (SIMD disabled)")
    endif()

    message(STATUS "===================================")
endfunction()
