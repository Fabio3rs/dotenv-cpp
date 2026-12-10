#pragma once

#include <cstdlib>
#include <optional>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace test_environment {

inline unsigned long pid() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return static_cast<unsigned long>(::getpid());
#endif
}

inline int set(const char *name, const char *value) {
#ifdef _WIN32
    return SetEnvironmentVariableA(name, value) ? 0 : -1;
#else
    return value != nullptr ? ::setenv(name, value, 1) : ::unsetenv(name);
#endif
}

inline int unset(const char *name) {
    return set(name, nullptr);
}

inline std::optional<std::string> get(const char *name) {
#ifdef _WIN32
    char buffer[512];
    SetLastError(ERROR_SUCCESS);
    const auto length = GetEnvironmentVariableA(name, buffer, sizeof(buffer));
    if ((length == 0 && GetLastError() != ERROR_SUCCESS) ||
        length >= sizeof(buffer)) {
        return std::nullopt;
    }
    return std::string(buffer, length);
#else
    if (const char *value = std::getenv(name)) {
        return std::string(value);
    }
    return std::nullopt;
#endif
}

} // namespace test_environment
