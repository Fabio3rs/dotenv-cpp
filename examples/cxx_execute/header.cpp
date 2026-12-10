#!/usr/bin/env -S cxx_execute --package=dotenv

#include <dotenv.hpp>
#include <iostream>

int main(int argc, char **argv) {
    if (argc > 1) {
        dotenv::load_dotenv(argv[1]);
    } else {
        dotenv::load_dotenv();
    }
    std::cout << "Port: " << dotenv::value_or<int>("PORT", 8080) << '\n'
              << "Debug: " << std::boolalpha << dotenv::value_or<bool>("DEBUG", false)
              << '\n';
}
