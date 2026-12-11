#!/usr/bin/env -S cxx_execute

import std;
import dotenv;

int main(int argc, char **argv) {
    if (argc > 1) {
        dotenv::load_dotenv(argv[1]);
    } else {
        dotenv::load_dotenv();
    }

    const auto name = dotenv::value_or("APP_NAME", "Application");
    const auto port = dotenv::value_or<int>("PORT", 8080);
    const auto debug = dotenv::value_or<bool>("DEBUG", false);

    std::println("Application: {}", name);
    std::println("Port: {}", port);
    std::println("Debug: {}", debug);
}
