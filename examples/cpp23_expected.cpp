#include <dotenv.hpp>
#include <iostream>

#if !DOTENV_HAS_STD_EXPECTED
#error This example requires C++23 std::expected
#endif

int main(int argc, char **argv) {
    const auto loaded = dotenv::load(
        argc > 1 ? argv[1] : ".env",
        {.overwrite_policy = dotenv::overwrite::preserve});
    if (!loaded && loaded.error() != dotenv::dotenv_error::file_not_found) {
        std::cerr << "Could not load dotenv configuration\n";
        return 1;
    }
    const auto port = dotenv::value_expected<int>("PORT");
    if (!port && port.error() != dotenv::dotenv_error::key_not_found) {
        std::cerr << "PORT must be an integer\n";
        return 2;
    }
    std::cout << "Port: " << port.value_or(8080) << '\n';
}
