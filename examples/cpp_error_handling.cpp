#include <dotenv.h>
#include <dotenv.hpp>
#include <iostream>

int main(int argc, char **argv) {
    const auto [status, count] = dotenv::load_status(
        argc > 1 ? argv[1] : ".env",
        {.overwrite_policy = dotenv::overwrite::preserve});
    if (status == DOTENV_ERROR_FILE_NOT_FOUND) {
        std::cout << "No configuration file found\n";
        return 0;
    }
    if (status != DOTENV_SUCCESS) {
        std::cerr << dotenv_get_error_message(status) << '\n';
        return 1;
    }
    std::cout << "Assignments read: " << count << '\n';
}
