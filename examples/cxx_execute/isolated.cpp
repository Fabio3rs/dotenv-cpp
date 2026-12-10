#!/usr/bin/env -S cxx_execute --package=dotenv

#include <dotenv.hpp>
#include <iostream>

int main(int argc, char **argv) {
    const auto values = dotenv::dotenv_values(argc > 1 ? argv[1] : "config.env");
    if (const auto name = values.find("APP_NAME");
        name != values.end() && name->second) {
        std::cout << *name->second << '\n';
        return 0;
    }
    return 1;
}
