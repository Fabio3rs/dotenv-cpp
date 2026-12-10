add_executable(dotenv_benchmarks
    bench_main.cpp
    bench_core_operations.cpp
    bench_file_operations.cpp
    bench_thread_safety.cpp)
if(DOTENV_BUILD_SIMD)
    target_sources(dotenv_benchmarks PRIVATE bench_simd.cpp)
endif()

target_link_libraries(dotenv_benchmarks PRIVATE dotenv::dotenv benchmark::benchmark)
target_compile_features(dotenv_benchmarks PRIVATE cxx_std_20)
set_target_properties(dotenv_benchmarks PROPERTIES CXX_EXTENSIONS OFF)
target_compile_options(dotenv_benchmarks PRIVATE ${DOTENV_COMPILER_FLAGS})
target_link_options(dotenv_benchmarks PRIVATE ${DOTENV_LINKER_FLAGS})
