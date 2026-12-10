#include <optional>
#include <string>
#include <string_view>

#ifdef DOTENV_TEST_SAME_TU
#include <dotenv.hpp>
#endif

import dotenv;

void set_fixture_port();

int main() {
    static_assert(dotenv::config::has_modules);
    static_assert(!dotenv::config::version.empty());
    set_fixture_port();

    const dotenv::configuration config = dotenv::parse_values(
        "PORT=8080\nENABLE=true\nEXPANDED=${PORT}\n",
        dotenv::parse_limits{.max_key_length = 32});
    if (config.at("EXPANDED") != "8080" ||
        dotenv::value_or<int>("DOTENV_MODULE_PORT", 0) != 7345 ||
        dotenv::try_value<int>("DOTENV_MODULE_PORT") != 7345 ||
        dotenv::value_required<int>("DOTENV_MODULE_PORT") != 7345 ||
        dotenv::value_or("DOTENV_MODULE_MISSING", "fallback") != "fallback") {
        return 1;
    }

    using enum dotenv::overwrite;
    dotenv::set("DOTENV_MODULE_PORT", "1", preserve);
    if (dotenv::get("DOTENV_MODULE_PORT") != "7345") {
        return 2;
    }

    const auto [error, count] =
        dotenv::load_legacy("no-such-dotenv-module-test.env",
                            {.apply_to_process = dotenv::process_env_apply::no,
                             .backend = dotenv::parse_backend::traditional});
    if (error != dotenv::dotenv_error::file_not_found || count != 0) {
        return 3;
    }
    dotenv::set("DOTENV_MODULE_BOOL", "TrUe", replace);
    return dotenv::value_or<bool>("DOTENV_MODULE_BOOL", false) ? 0 : 4;
}
