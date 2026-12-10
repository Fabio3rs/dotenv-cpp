#include <dotenv.hpp>

int main() {
    static_assert(dotenv::config::version == DOTENV_VERSION);
    const auto [status, count] = dotenv::load_status("absent-consumer-test.env");
    if (status != DOTENV_ERROR_FILE_NOT_FOUND || count != 0) {
        return 3;
    }
    const auto parsed = dotenv::parse_values("PORT=8080\n");
    if (parsed.at("PORT") != "8080") {
        return 1;
    }
#if defined(DOTENV_TEST_EXPECTED)
    static_assert(DOTENV_HAS_STD_EXPECTED);
    const auto result = dotenv::value_expected("DOTENV_EXPECTED_MISSING");
    if (result || result.error() != dotenv::dotenv_error::key_not_found) {
        return 2;
    }
#endif
    return 0;
}
