#include <dotenv.hpp>

int main() {
    const auto config = dotenv::parse_values("PORT=8080");
    if (config.at("PORT") != "8080") {
        return 1;
    }
    dotenv::set("DOTENV_CONAN_PORT", *config.at("PORT"));
    return dotenv::value_or<int>("DOTENV_CONAN_PORT", 0) == 8080 ? 0 : 1;
}
