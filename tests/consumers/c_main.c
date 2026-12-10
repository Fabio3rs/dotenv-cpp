#include <dotenv.h>
#include <string.h>

int main(void) {
    int major, minor, patch;
    if (strcmp(dotenv_get_version(&major, &minor, &patch), DOTENV_VERSION) ||
        major != DOTENV_VERSION_MAJOR || minor != DOTENV_VERSION_MINOR ||
        patch != DOTENV_VERSION_PATCH) {
        return 1;
    }
    if (dotenv_set("DOTENV_C_PORT", "8080", 1) != DOTENV_SUCCESS) {
        return 2;
    }
    return dotenv_get_int("DOTENV_C_PORT", -1) == 8080 ? 0 : 3;
}
