cmake_minimum_required(VERSION 3.18)
project(PackageTest LANGUAGES CXX)

find_package(dotenv CONFIG REQUIRED)

add_executable(example example.cpp)
target_compile_features(example PRIVATE cxx_std_20)
target_link_libraries(example PRIVATE dotenv::dotenv)
