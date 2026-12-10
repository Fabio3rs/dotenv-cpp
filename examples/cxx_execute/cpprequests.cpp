#!/usr/bin/env -S cxx_execute --modules --auto-link

#include <filesystem>
#include <iostream>
#include <string>

import cpprequests;
import dotenv;

int main(int argc, char **argv) {
    dotenv::load_dotenv(argc > 1 ? std::filesystem::path(argv[1])
                                : std::filesystem::path{});
    const RequestArgs::UserAgent agent(
        dotenv::value_or("APP_NAME", "DotenvScript"));
    std::cout << "User-Agent: " << agent.value << '\n';
}
