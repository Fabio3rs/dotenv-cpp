#include "dotenv.hpp"
#include "dotenv.h"
#include "dotenv_types.h"
#include "dotenv_parser.hpp"
#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef DOTENV_SIMD_ENABLED
#include "dotenv_mmap.hpp"
#include "dotenv_simd.hpp"
#endif

// Forward declarations for internal/renamed functions to satisfy out-of-line
// definitions and internal callsites.
namespace dotenv {
auto load_raw(std::string_view path, int replace,
              bool apply_system_env) noexcept -> int;
auto load_traditional_raw(std::string_view path, int replace,
                          bool apply_system_env) noexcept -> int;
std::pair<dotenv::dotenv_error, int>
load_legacy(std::string_view path, const load_options &options) noexcept;
std::pair<dotenv::dotenv_error, int>
load_traditional_legacy(std::string_view path,
                        const load_options &options) noexcept;
std::pair<dotenv::dotenv_error, int>
load_simd_legacy(std::string_view path, const load_options &options) noexcept;
} // namespace dotenv

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {

#ifdef _WIN32
[[noreturn]] void throw_windows_environment_error(DWORD error) {
    throw std::system_error(static_cast<int>(error), std::system_category(),
                            "Cannot access process environment variable");
}

std::wstring utf8_to_utf16(std::string_view text) {
    if (text.empty()) {
        return {};
    }
    if (text.size() > static_cast<std::size_t>((std::numeric_limits<int>::max)())) {
        throw std::length_error("Environment name or value is too long");
    }
    const auto length = static_cast<int>(text.size());
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                         text.data(), length, nullptr, 0);
    if (size == 0) {
        throw_windows_environment_error(GetLastError());
    }
    std::wstring output(static_cast<std::size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                            length, output.data(), size) == 0) {
        throw_windows_environment_error(GetLastError());
    }
    return output;
}

std::string utf16_to_utf8(const std::wstring &text) {
    if (text.empty()) {
        return {};
    }
    const auto length = static_cast<int>(text.size());
    const int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                                         length, nullptr, 0, nullptr, nullptr);
    if (size == 0) {
        throw_windows_environment_error(GetLastError());
    }
    std::string output(static_cast<std::size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                            length, output.data(), size, nullptr, nullptr) == 0) {
        throw_windows_environment_error(GetLastError());
    }
    return output;
}
#endif

std::optional<std::string> process_value(const std::string &key) {
    if (key.empty() || key.find('\0') != std::string::npos) {
        return std::nullopt;
    }
#ifdef _WIN32
    const auto wide_key = utf8_to_utf16(key);
    std::wstring value;
    while (true) {
        SetLastError(ERROR_SUCCESS);
        const DWORD size = GetEnvironmentVariableW(
            wide_key.c_str(), value.data(), static_cast<DWORD>(value.size()));
        if (size == 0) {
            const auto error = GetLastError();
            if (error == ERROR_ENVVAR_NOT_FOUND) {
                return std::nullopt;
            }
            if (error != ERROR_SUCCESS) {
                throw_windows_environment_error(error);
            }
            return std::string{};
        }
        if (size < value.size()) {
            value.resize(size);
            return utf16_to_utf8(value);
        }
        value.resize(size);
    }
#else
    if (const char *value = std::getenv(key.c_str())) {
        return std::string(value);
    }
    return std::nullopt;
#endif
}

void write_process_value(const std::string &key, const std::string *value) {
#ifdef _WIN32
    auto entry = utf8_to_utf16(key);
    const auto wide_key = entry;
    entry += L'=';
    if (value != nullptr) {
        entry += utf8_to_utf16(*value);
    }
    if (_wputenv(entry.c_str()) != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Cannot update the C runtime environment");
    }
    // The CRT treats an empty assignment as removal. Keep the Win32
    // environment correct for both empty strings and actual removal.
    if (value == nullptr || value->empty()) {
        if (!SetEnvironmentVariableW(wide_key.c_str(),
                                     value == nullptr ? nullptr : L"") &&
            !(value == nullptr && GetLastError() == ERROR_ENVVAR_NOT_FOUND)) {
            throw_windows_environment_error(GetLastError());
        }
    }
#else
    const int result = value == nullptr ? unsetenv(key.c_str())
                                        : setenv(key.c_str(), value->c_str(), 1);
    if (result != 0) {
        throw std::system_error(errno, std::generic_category(),
                                "Cannot update process environment variable");
    }
#endif
}

} // namespace

static int load_traditional_implementation(const std::filesystem::path &path,
                                           int replace, bool apply_system_env,
                                           dotenv::parse_limits limits = {},
                                           dotenv_load_stats_t *stats = nullptr)
    noexcept;

static std::filesystem::path path_from_utf8(std::string_view path) {
#ifdef _WIN32
    return std::filesystem::path(std::u8string(path.begin(), path.end()));
#else
    return std::filesystem::path(path);
#endif
}

static int load_utf8(std::string_view path, int replace, bool apply_system_env,
                     dotenv::parse_limits limits = {},
                     dotenv_load_stats_t *stats = nullptr) noexcept try {
    return load_traditional_implementation(path_from_utf8(path), replace,
                                           apply_system_env, limits, stats);
} catch (const std::bad_alloc &) {
    return DOTENV_ERROR_OUT_OF_MEMORY;
} catch (...) {
    return DOTENV_ERROR_INVALID_ARGUMENT;
}

namespace {

struct StoredValue {
    std::string data;
    std::optional<std::string> last_written;
    bool read_from_process = false;
};

std::unordered_map<std::string, StoredValue> envMap;
std::mutex envMapMutex;

// Call with envMapMutex held. Retain the staged value for explicit reapplication.
void apply_value(const std::string &key, StoredValue &value, bool replace) {
    if (!replace && process_value(key)) {
        value.read_from_process = true;
        return;
    }
    std::string written = value.data;
    write_process_value(key, &written);
    value.last_written = std::move(written);
    value.read_from_process = true;
}

} // namespace

extern "C" {
/* Core loading functions */
auto dotenv_load(const char *path, int replace, int apply_system_env) -> int {
    const char *file_path = (path != nullptr) ? path : ".env";
    return dotenv::load_raw(file_path, replace, apply_system_env != 0);
}

auto dotenv_load_ex(const char *path, const dotenv_load_options_t *options,
                    dotenv_load_stats_t *stats) -> dotenv_error_t {
    if (stats != nullptr) {
        *stats = {};
    }

    dotenv_load_options_t defaults;
    if (options == nullptr) {
        dotenv_get_default_options(&defaults);
        options = &defaults;
    }
    const int result = load_utf8(
        path != nullptr ? path : ".env", options->replace_existing,
        options->apply_to_system != 0,
        {options->max_line_length, options->max_key_length,
         options->max_value_length}, stats);
    return result < 0 ? static_cast<dotenv_error_t>(result) : DOTENV_SUCCESS;
}

auto dotenv_load_traditional(const char *path, int replace,
                             int apply_system_env) -> int {
    const char *file_path = (path != nullptr) ? path : ".env";
    return dotenv::load_traditional_raw(file_path, replace,
                                        apply_system_env != 0);
}

/* Variable access functions */
auto dotenv_get(const char *key, const char *default_value) -> const char * {
    if (key != nullptr) {
        try {
            if (auto value = dotenv::try_value(key)) {
                thread_local std::string snapshot;
                snapshot = std::move(*value);
                return snapshot.c_str();
            }
        } catch (...) {
            // The C API cannot propagate a C++ exception.
        }
    }
    return default_value != nullptr ? default_value : "";
}

auto dotenv_get_buffer(const char *key, char *buffer, size_t buffer_size)
    -> dotenv_error_t {
    if (key == nullptr || buffer == nullptr || buffer_size == 0) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }

    try {
        auto value = dotenv::try_value(key);
        if (!value) {
            buffer[0] = '\0';
            return DOTENV_SUCCESS;
        }
        if (value->size() >= buffer_size) {
            return DOTENV_ERROR_BUFFER_TOO_SMALL;
        }
        std::memcpy(buffer, value->c_str(), value->size() + 1);
        return DOTENV_SUCCESS;
    } catch (const std::bad_alloc &) {
        return DOTENV_ERROR_OUT_OF_MEMORY;
    } catch (...) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}

auto dotenv_has(const char *key) -> int {
    if (key == nullptr) {
        return 0;
    }
    try {
        return dotenv::contains(key) ? 1 : 0;
    } catch (...) {
        return 0;
    }
}

auto dotenv_get_int(const char *key, int default_value) -> int {
    return key != nullptr ? dotenv::value_or<int>(key, default_value)
                          : default_value;
}

auto dotenv_get_long(const char *key, long default_value) -> long {
    return key != nullptr ? dotenv::value_or<long>(key, default_value)
                          : default_value;
}

auto dotenv_get_double(const char *key, double default_value) -> double {
    return key != nullptr ? dotenv::value_or<double>(key, default_value)
                          : default_value;
}

auto dotenv_get_bool(const char *key, int default_value) -> int {
    if (key != nullptr) {
        if (const auto found = dotenv::try_value<bool>(key)) {
            return *found ? 1 : 0;
        }
    }
    return default_value;
}

/* Variable modification functions */
auto dotenv_set(const char *key, const char *value, int replace)
    -> dotenv_error_t {
    if ((key == nullptr) || (value == nullptr)) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }

    try {
        dotenv::set(key, value,
                    (replace != 0) ? dotenv::overwrite::replace
                                   : dotenv::overwrite::preserve);
        return DOTENV_SUCCESS;
    } catch (const std::exception &) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}

auto dotenv_unset(const char *key) -> dotenv_error_t {
    if (key == nullptr) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }

    try {
        dotenv::unset(key);
        return DOTENV_SUCCESS;
    } catch (const std::exception &) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}

/* File operations */
auto dotenv_save(const char *path) -> dotenv_error_t {
    const char *file_path = (path != nullptr) ? path : ".env";

    try {
        dotenv::save_to_file(file_path);
        return DOTENV_SUCCESS;
    } catch (const std::exception &) {
        return DOTENV_ERROR_PERMISSION_DENIED;
    }
}

/* Utility functions */
void dotenv_get_default_options(dotenv_load_options_t *options) {
    if (options == nullptr) {
        return;
    }

    options->replace_existing = 1;
    options->apply_to_system = 1;
    options->max_line_length = 0;  // Use library default
    options->max_key_length = 0;   // Use library default
    options->max_value_length = 0; // Use library default
}

auto dotenv_get_error_message(dotenv_error_t error_code) -> const char * {
    switch (error_code) {
    case DOTENV_SUCCESS:
        return "Success";
    case DOTENV_ERROR_FILE_NOT_FOUND:
        return "File not found";
    case DOTENV_ERROR_PERMISSION_DENIED:
        return "Permission denied";
    case DOTENV_ERROR_INVALID_FORMAT:
        return "Invalid file format";
    case DOTENV_ERROR_OUT_OF_MEMORY:
        return "Out of memory";
    case DOTENV_ERROR_INVALID_ARGUMENT:
        return "Invalid argument";
    case DOTENV_ERROR_BUFFER_TOO_SMALL:
        return "Buffer too small";
    default:
        return "Unknown error";
    }
}

auto dotenv_get_version(int *major, int *minor, int *patch) -> const char * {
    static const char *version = DOTENV_VERSION;

    if (major != nullptr) {
        *major = DOTENV_VERSION_MAJOR;
    }
    if (minor != nullptr) {
        *minor = DOTENV_VERSION_MINOR;
    }
    if (patch != nullptr) {
        *patch = DOTENV_VERSION_PATCH;
    }

    return version;
}

/* Advanced functions */
auto dotenv_enumerate(dotenv_iterator_t iterator, void *user_data) -> int {
    if (iterator == nullptr) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }

    try {
        std::vector<std::pair<std::string, std::string>> snapshot;
        {
            std::lock_guard<std::mutex> lock(envMapMutex);
            snapshot.reserve(envMap.size());
            for (const auto &[key, value] : envMap) {
                snapshot.emplace_back(key, value.data);
            }
        }

        int count = 0;
        for (const auto &[key, value] : snapshot) {
            if (iterator(key.c_str(), value.c_str(), user_data) != 0) {
                break;
            }
            ++count;
        }
        return count;
    } catch (const std::bad_alloc &) {
        return DOTENV_ERROR_OUT_OF_MEMORY;
    } catch (...) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}

auto dotenv_clear(int clear_system) -> dotenv_error_t {
    try {
        std::lock_guard<std::mutex> lock(envMapMutex);
        auto status = DOTENV_SUCCESS;
        for (auto it = envMap.begin(); it != envMap.end();) {
            const auto &[key, value] = *it;
            if (clear_system != 0 && value.last_written &&
                process_value(key) == value.last_written) {
                try {
                    write_process_value(key, nullptr);
                } catch (const std::system_error &) {
                    status = DOTENV_ERROR_PERMISSION_DENIED;
                    ++it;
                    continue;
                }
            }
            it = envMap.erase(it);
        }
        return status;
    } catch (const std::bad_alloc &) {
        return DOTENV_ERROR_OUT_OF_MEMORY;
    } catch (...) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}
}

void dotenv::apply_internal_to_process_env(overwrite overwrite_policy) {
    std::lock_guard<std::mutex> lock(envMapMutex);
    for (auto &[key, value] : envMap) {
        apply_value(key, value, overwrite_policy == overwrite::replace);
    }
}

auto dotenv::load_raw(std::string_view path, int replace,
                      bool apply_system_env) noexcept -> int {
    return load_traditional_raw(path, replace, apply_system_env);
}

auto dotenv::load_traditional_raw(std::string_view path, int replace,
                                  bool apply_system_env) noexcept -> int {
    return load_utf8(path, replace, apply_system_env);
}

auto dotenv::load_status(std::string_view path, const load_options &options)
    noexcept -> std::pair<dotenv_error_t, int> {
    const int result = load_utf8(
        path, options.overwrite_policy == overwrite::replace,
        options.apply_to_process == process_env_apply::yes, options.limits);
    if (result < 0) {
        return {static_cast<dotenv_error_t>(result), 0};
    }
    return {DOTENV_SUCCESS, result};
}

auto dotenv::load_with_status(std::string_view path, int replace,
                              bool apply_system_env) noexcept
    -> std::pair<dotenv_error_t, int> {
    int result = load_raw(path, replace, apply_system_env);

    if (result < 0) {
        // Convert negative error codes to enum
        switch (result) {
        case -1:
            return {DOTENV_ERROR_FILE_NOT_FOUND, 0};
        case -2:
            return {DOTENV_ERROR_PERMISSION_DENIED, 0};
        case -3:
            return {DOTENV_ERROR_INVALID_FORMAT, 0};
        case -4:
            return {DOTENV_ERROR_OUT_OF_MEMORY, 0};
        case -5:
            return {DOTENV_ERROR_INVALID_ARGUMENT, 0};
        default:
            return {DOTENV_ERROR_INVALID_FORMAT, 0};
        }
    }

    return {DOTENV_SUCCESS, result};
}

auto dotenv::load_traditional_with_status(std::string_view path, int replace,
                                          bool apply_system_env) noexcept
    -> std::pair<dotenv_error_t, int> {
    int result = load_traditional_raw(path, replace, apply_system_env);

    if (result < 0) {
        // Convert negative error codes to enum
        switch (result) {
        case -1:
            return {DOTENV_ERROR_FILE_NOT_FOUND, 0};
        case -2:
            return {DOTENV_ERROR_PERMISSION_DENIED, 0};
        case -3:
            return {DOTENV_ERROR_INVALID_FORMAT, 0};
        case -4:
            return {DOTENV_ERROR_OUT_OF_MEMORY, 0};
        case -5:
            return {DOTENV_ERROR_INVALID_ARGUMENT, 0};
        default:
            return {DOTENV_ERROR_INVALID_FORMAT, 0};
        }
    }

    return {DOTENV_SUCCESS, result};
}

// Implementação tradicional extraída para reutilização
static int load_traditional_implementation(const std::filesystem::path &path,
                                           int replace, bool apply_system_env,
                                           dotenv::parse_limits limits,
                                           dotenv_load_stats_t *stats) noexcept {
    try {
        const bool replace_internal = replace != 0 && !apply_system_env;
        auto file = dotenv::detail::read_bindings(path, limits, replace_internal);
        std::lock_guard<std::mutex> lock(envMapMutex);
        if (replace_internal && !file.has_expansion && !file.has_declarations) {
            // Ordered replacement has the same final state as merging a
            // temporary map when every record assigns a literal value.
            if (stats != nullptr) {
                *stats = file.stats;
            }
            for (auto &binding : file.bindings) {
                const auto existing = envMap.find(binding.key);
                if (existing == envMap.end()) {
                    envMap.emplace(std::move(binding.key),
                                   StoredValue{std::string(binding.text()), std::nullopt});
                } else {
                    existing->second.data.assign(binding.text());
                    existing->second.read_from_process = false;
                }
            }
            return file.stats.variables_loaded;
        }
        auto assignments = dotenv::detail::resolve_bindings(
            file, limits, process_value, replace == 0);
        if (stats != nullptr) {
            *stats = file.stats;
        }
        for (auto &[key, data] : assignments) {
            if (!data) {
                continue;
            }
            auto existing = envMap.find(key);
            if (apply_system_env && !replace && process_value(key)) {
                if (existing != envMap.end()) {
                    existing->second.read_from_process = true;
                }
                continue;
            }

            if (existing == envMap.end()) {
                existing = envMap.try_emplace(key).first;
                try {
                    existing->second.data = std::move(*data);
                    if (apply_system_env) {
                        apply_value(key, existing->second, replace != 0);
                    }
                } catch (...) {
                    envMap.erase(existing);
                    throw;
                }
            } else if (replace != 0 ||
                       (apply_system_env && existing->second.read_from_process)) {
                StoredValue replacement{std::move(*data),
                                        existing->second.last_written};
                if (apply_system_env) {
                    apply_value(key, replacement, true);
                }
                existing->second = std::move(replacement);
            } else if (apply_system_env) {
                apply_value(key, existing->second, false);
            }
        }
        return file.stats.variables_loaded;
    } catch (const std::bad_alloc &) {
        return DOTENV_ERROR_OUT_OF_MEMORY;
    } catch (const std::system_error &error) {
        if (error.code() == std::errc::no_such_file_or_directory ||
            error.code() == std::errc::not_a_directory) {
            return DOTENV_ERROR_FILE_NOT_FOUND;
        }
        if (error.code() == std::errc::io_error) {
            return DOTENV_ERROR_INVALID_FORMAT;
        }
        return DOTENV_ERROR_PERMISSION_DENIED;
    } catch (...) {
        return DOTENV_ERROR_INVALID_ARGUMENT;
    }
}

auto dotenv::dotenv_values(const std::filesystem::path &path,
                           parse_limits limits) -> configuration {
    auto file = detail::read_bindings(path, limits);
    std::lock_guard<std::mutex> lock(envMapMutex);
    return detail::resolve_bindings(file, limits, process_value);
}

bool dotenv::load_dotenv(const std::filesystem::path &path, bool replace) {
    const auto file = path.empty() ? find_dotenv() : path;
    if (file.empty()) {
        return false;
    }
    const int count = load_traditional_implementation(file, replace ? 1 : 0, true);
    if (count == DOTENV_ERROR_FILE_NOT_FOUND) {
        return false;
    }
    if (count < 0) {
        throw std::runtime_error(
            dotenv_get_error_message(static_cast<dotenv_error_t>(count)));
    }
    return count > 0;
}

auto dotenv::get(std::string_view key, std::string_view default_value)
    -> std::string_view {
    if (auto value = try_value(key)) {
        thread_local std::string snapshot;
        snapshot = std::move(*value);
        return snapshot;
    }
    return default_value;
}

// ===== CORE C++20 API IMPLEMENTATIONS =====

// Helper function to convert legacy int error codes to dotenv_error
static auto convert_error_code(int error_code) noexcept
    -> dotenv::dotenv_error {
    switch (error_code) {
    case 0: // Success
        return dotenv::dotenv_error::success;
    case -1:
        return dotenv::dotenv_error::file_not_found;
    case -2:
        return dotenv::dotenv_error::permission_denied;
    case -3:
        return dotenv::dotenv_error::invalid_format;
    case -4:
        return dotenv::dotenv_error::out_of_memory;
    case -5:
        return dotenv::dotenv_error::invalid_argument;
    default:
        return dotenv::dotenv_error::invalid_format;
    }
}

// Primary C++20 load API (renamed to legacy pair-returning)
auto dotenv::load_legacy(std::string_view path,
                         const load_options &options) noexcept
    -> std::pair<dotenv::dotenv_error, int> {
    try {
        int replace_flag =
            (options.overwrite_policy == overwrite::replace) ? 1 : 0;
        bool apply_to_env =
            (options.apply_to_process == process_env_apply::yes);

        const int result = load_utf8(path, replace_flag, apply_to_env,
                                     options.limits);
        if (result < 0) {
            return {convert_error_code(result), 0};
        }

        return {dotenv::dotenv_error::success, result};
    } catch (const std::exception &) {
        return {dotenv::dotenv_error::out_of_memory, 0};
    }
}

// Traditional backend (C++20 API)
auto dotenv::load_traditional_legacy(std::string_view path,
                                     const load_options &options) noexcept
    -> std::pair<dotenv::dotenv_error, int> {
    return load_legacy(path, options);
}

#ifdef DOTENV_SIMD_ENABLED
// SIMD backend (legacy pair-returning)
auto dotenv::load_simd_legacy(std::string_view path,
                              const load_options &options) noexcept
    -> std::pair<dotenv::dotenv_error, int> {
    return load_traditional_legacy(path, options);
}
#endif



// Deprecated C-style int wrappers (forward to raw implementations)
int dotenv::load(std::string_view path, int replace,
                 bool apply_system_env) noexcept {
    return load_raw(path, replace, apply_system_env);
}

int dotenv::load_traditional(std::string_view path, int replace,
                             bool apply_system_env) noexcept {
    return load_traditional_raw(path, replace, apply_system_env);
}

// ===== VARIABLE ACCESS API IMPLEMENTATIONS =====

auto dotenv::value(std::string_view key, std::string_view default_value)
    -> std::string {
    if (auto found = try_value(key)) {
        return std::move(*found);
    }
    return std::string(default_value);
}

auto dotenv::value_or(std::string_view key, std::string_view fallback_value)
    -> std::string {
    return value(key, fallback_value);
}

auto dotenv::try_value(std::string_view key)
    -> std::optional<std::string> {
    std::lock_guard<std::mutex> lock(envMapMutex);

    std::string key_str(key);
    auto it = envMap.find(key_str);

    if (it != envMap.end() && !it->second.read_from_process) {
        return it->second.data;
    }

    return process_value(key_str);
}

auto dotenv::contains(std::string_view key) -> bool {
    std::lock_guard<std::mutex> lock(envMapMutex);

    std::string key_str(key);
    auto it = envMap.find(key_str);

    if (it != envMap.end() && !it->second.read_from_process) {
        return true;
    }

    return process_value(key_str).has_value();
}

void dotenv::save_to_file(std::string_view path) {
    std::vector<std::pair<std::string, std::string>> snapshot;
    {
        std::lock_guard<std::mutex> lock(envMapMutex);
        snapshot.reserve(envMap.size());
        for (const auto &[key, value] : envMap) {
            snapshot.emplace_back(key, value.data);
        }
    }

    std::ofstream output(path_from_utf8(path), std::ios::binary);
    if (!output) {
        throw std::runtime_error("Cannot open dotenv output file");
    }
    for (const auto &[key, value] : snapshot) {
        detail::write_assignment(output, key, value);
    }
    output.close();
    if (!output) {
        throw std::runtime_error("Cannot write dotenv output file");
    }
}



// ===== LEGACY API COMPATIBILITY WRAPPERS =====
// Note: The load() and load_traditional() functions with int/bool parameters
// are already implemented above in the main implementation section

void dotenv::set(std::string_view key, std::string_view value,
                 overwrite overwrite_policy) {
    if (!detail::valid_key(key) || value.find('\0') != std::string_view::npos) {
        throw std::invalid_argument("Invalid environment variable key or value");
    }
    std::lock_guard<std::mutex> lock(envMapMutex);
    auto existing = envMap.find(std::string(key));
    if (existing == envMap.end()) {
        envMap.emplace(key, StoredValue{std::string(value), std::nullopt});
    } else if (overwrite_policy == overwrite::replace) {
        existing->second.data = value;
        existing->second.read_from_process = false;
    }
}

void dotenv::unset(std::string_view key) {
    std::lock_guard<std::mutex> lock(envMapMutex);
    envMap.erase(std::string(key));
}
