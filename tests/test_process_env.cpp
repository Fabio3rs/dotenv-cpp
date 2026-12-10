#include "dotenv.hpp"
#include "process_environment.hpp"

int main(int argc, char **argv) {
    if (argc != 2) {
        return 1;
    }
    constexpr auto key = "TEST_VAR";
    if (test_environment::get(key) && test_environment::unset(key) != 0) {
        return 2;
    }
    const auto [error, count] = dotenv::load_legacy(
        argv[1], {.apply_to_process = dotenv::process_env_apply::no});
    if (error != dotenv::dotenv_error::success || count < 1 ||
        !dotenv::contains(key) || test_environment::get(key)) {
        return 3;
    }
    const auto staged = dotenv::value(key);
    dotenv::apply_internal_to_process_env(dotenv::overwrite::replace);
    if (test_environment::get(key) != staged) {
        return 4;
    }
    if (test_environment::set(key, "external") != 0) {
        return 5;
    }
    dotenv::apply_internal_to_process_env(dotenv::overwrite::preserve);
    return dotenv::value(key) == "external" ? 0 : 6;
}
