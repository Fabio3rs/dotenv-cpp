#!/usr/bin/env -S cxx_execute --modules --auto-link

import std;
import dotenv;

int main(int argc, char **argv) {
    if (argc > 1) {
        dotenv::load_dotenv(argv[1]);
    } else {
        dotenv::load_dotenv();
    }
    std::println("Port: {}", dotenv::value_or<int>("PORT", 8080));
}
