#include <dotenv.hpp>

void set_fixture_port() {
    dotenv::set("DOTENV_MODULE_PORT", "7345", dotenv::overwrite::replace);
}
