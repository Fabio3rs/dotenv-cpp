#pragma once

#include "dotenv_config.h"
#include "dotenv_errors.h"
#include "dotenv_types.h"
#include <charconv>
#include <cmath>
#include <filesystem>
#include <locale>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <utility>

// Detect optional header adapters in the consumer's language mode.
#include <version>
#if defined(__cpp_lib_expected) && __cpp_lib_expected >= 202202L
#include <expected>
#define DOTENV_HAS_STD_EXPECTED 1
#else
#define DOTENV_HAS_STD_EXPECTED 0
#endif
#ifndef DOTENV_HAS_EXPECTED
#define DOTENV_HAS_EXPECTED DOTENV_HAS_STD_EXPECTED
#endif

// Include SIMD header if available
#ifdef DOTENV_SIMD_ENABLED
#include "dotenv_simd.hpp"
#endif

namespace dotenv {

namespace config {
inline constexpr std::string_view version = DOTENV_VERSION;
inline constexpr int version_major = DOTENV_VERSION_MAJOR;
inline constexpr int version_minor = DOTENV_VERSION_MINOR;
inline constexpr int version_patch = DOTENV_VERSION_PATCH;
inline constexpr bool shared = DOTENV_BUILD_SHARED;
inline constexpr bool has_modules = DOTENV_BUILD_MODULES;
inline constexpr bool has_simd = DOTENV_BUILD_SIMD;
} // namespace config

/// Owned bindings. A declaration without an assignment maps to std::nullopt.
using configuration = std::unordered_map<std::string, std::optional<std::string>>;

/// Parse assignments without reading or changing global state.
configuration parse_values(std::string_view text, parse_limits limits = {});

/// Read assignments without changing the process environment or stored values.
configuration dotenv_values(const std::filesystem::path &path = ".env",
                            parse_limits limits = {});

/// Search from start (the current working directory by default) up to the root.
/// Returns an empty path if the filename is absent.
std::filesystem::path find_dotenv(const std::filesystem::path &start = {},
                                  const std::filesystem::path &filename = ".env");

/// Load an explicit path, or search upwards from the working directory.
/// Preserves existing process variables by default. Returns false for a missing
/// file or a file without assignments. Other errors are reported by exception.
bool load_dotenv(const std::filesystem::path &path = {}, bool replace = false);

inline void errc_to_exception(std::errc error_code, std::string_view) {
    switch (error_code) {
    case std::errc::invalid_argument:
        throw std::invalid_argument("Invalid environment variable value");
    case std::errc::result_out_of_range:
        throw std::out_of_range("Environment variable value out of range");
    default:
        throw std::system_error(std::make_error_code(error_code),
                                "Cannot convert environment variable value");
    }
}

// ==== Process Environment Application ====

/**
 * @brief Apply internally stored variables to process environment
 * @param overwrite_policy Policy for existing variables
 * @note Modern interface for applying loaded variables to process environment
 */
void apply_internal_to_process_env(
    overwrite overwrite_policy = overwrite::replace);

// Legacy compatibility wrapper
[[deprecated("Use apply_internal_to_process_env(overwrite) instead")]]
inline void write_system_env_from_env_map(int replace = 1) {
    apply_internal_to_process_env((replace != 0) ? overwrite::replace
                                                 : overwrite::preserve);
}

// ==== Core C++20 API (Primary Interface) ====
// When C++23 std::expected is available we expose the modern APIs below.
// To avoid functions that differ only by return type, the legacy pair-returning
// overloads are only declared when std::expected is NOT available.
// Legacy C++20 pair-returning APIs (renamed). These provide the older
// std::pair-based interface and are intended for code that hasn't migrated
// to the C++23 std::expected APIs; names end with `_legacy` to avoid
// overloads that differ only by return type.
/**
 * @brief Legacy pair-returning load API (renamed)
 */
std::pair<dotenv_error, int>
load_legacy(std::string_view path = ".env",
            const load_options &options = {}) noexcept;

/**
 * @brief Legacy pair-returning load_traditional API (renamed)
 */
std::pair<dotenv_error, int>
load_traditional_legacy(std::string_view path = ".env",
                        const load_options &options = {}) noexcept;

#ifdef DOTENV_SIMD_ENABLED
/**
 * @brief Legacy pair-returning SIMD API (renamed)
 */
std::pair<dotenv_error, int>
load_simd_legacy(std::string_view path = ".env",
                 const load_options &options = {}) noexcept;
#endif

// Note: modern std::expected-based APIs are declared in the 'Modern Load'
// section below (names: load, load_traditional, load_simd). The legacy
// pair-returning APIs are available as *_legacy names.

/**
 * @brief Apply internal environment variables to the current process
 * environment
 * @param overwrite_policy Variable overwrite policy for existing process
 * variables
 * @note This function applies all internally stored variables to the process
 * environment via setenv()
 * @note Use this when you've loaded variables with apply=process_env_apply::no
 * and want to apply them later
 * @note When preserving an existing process value, lookups read the process
 * value while the original staged data remains available for a later apply.
 * @throws std::system_error if a process environment write fails
 */

// ==== Modern Load API (Primary Interface) ====

#if DOTENV_HAS_STD_EXPECTED
namespace detail {
inline std::expected<int, dotenv_error>
expected_load(std::pair<dotenv_error, int> result) noexcept {
    if (result.first != dotenv_error::success) {
        return std::unexpected(result.first);
    }
    return result.second;
}
} // namespace detail

/**
 * @brief Load environment variables from file with modern type-safe API
 * (C++23+)
 * @param path Path to the .env file
 * @param options Load configuration with type-safe enum options
 * @return std::expected<int, dotenv_error> where value is variables loaded
 * count, or error
 * @note This is the preferred modern interface with type-safe configuration
 * @note Requires C++23 and std::expected support
 */
inline std::expected<int, dotenv_error>
load(std::string_view path, const load_options &options = {}) noexcept {
    return detail::expected_load(load_legacy(path, options));
}

/** @brief Expected-based traditional backend adapter. */
inline std::expected<int, dotenv_error>
load_traditional(std::string_view path, const load_options &options = {}) noexcept {
    return detail::expected_load(load_traditional_legacy(path, options));
}

#ifdef DOTENV_SIMD_ENABLED
inline std::expected<int, dotenv_error>
load_simd(std::string_view path, const load_options &options = {}) noexcept {
    return detail::expected_load(load_simd_legacy(path, options));
}
#endif
#endif // DOTENV_HAS_STD_EXPECTED

/**
 * @brief Load environment variables with detailed status information
 * @param path Path to the .env file (default: ".env")
 * @param options Load configuration options
 * @return std::pair<dotenv_error_t, int> where first is status code and second
 * is variables loaded count
 * @note On success, returns {DOTENV_SUCCESS, count}. On error, returns
 * {error_code, 0}
 */
std::pair<dotenv_error_t, int>
load_status(std::string_view path = ".env",
            const load_options &options = {}) noexcept;

// C++23 std::expected API - Modern error handling
// NOTE: modern std::expected-based APIs are declared elsewhere above/below
// under the DOTENV_HAS_EXPECTED guard. Avoid duplicating prototypes here.

// ==== Legacy/Compatibility API ====

/**
 * @brief Load environment variables (legacy int/bool interface)
 * @deprecated Use load(path, load_options{.overwrite_policy=...,
 * .apply_to_process=...}) instead
 */
[[deprecated("Use load(path, load_options{.overwrite_policy=..., "
             ".apply_to_process=...}) instead")]]
int load(std::string_view path, int replace, bool apply_system_env) noexcept;

/**
 * @brief Force traditional implementation (legacy interface)
 * @deprecated Use load_traditional(path, load_options{...}) instead
 */
[[deprecated("Use load_traditional(path, load_options{...}) instead")]]
int load_traditional(std::string_view path, int replace,
                     bool apply_system_env) noexcept;

/**
 * @brief Load with status (legacy interface)
 * @deprecated Use modern load() with std::expected instead
 */
[[deprecated("Use modern load() with std::expected instead")]]
std::pair<dotenv_error_t, int> load_with_status(std::string_view path,
                                                int replace,
                                                bool apply_system_env) noexcept;

/**
 * @brief Load traditional with status (legacy interface)
 * @deprecated Use modern load_traditional() with std::expected instead
 */
[[deprecated("Use modern load_traditional() with std::expected instead")]]
std::pair<dotenv_error_t, int>
load_traditional_with_status(std::string_view path, int replace,
                             bool apply_system_env) noexcept;

/**
 * @brief Set variable (legacy bool interface)
 * @deprecated Use set(key, value, overwrite) instead
 */
[[deprecated("Use set(key, value, overwrite) instead")]]
void set(std::string_view key, std::string_view value, bool replace);

/**
 * @brief Force traditional implementation (no SIMD, for benchmarking)
 * @param path Path to .env file
 * @param options Load configuration options (backend will be forced to
 * traditional)
 * @return Number of variables loaded, or -1 on error
 * @note This function bypasses SIMD auto-detection and uses traditional file
 * parsing
 */
// Note: SIMD-specific prototypes are declared above when DOTENV_SIMD_ENABLED is
// set and when DOTENV_HAS_EXPECTED is true (inside the Modern Load API guard).
// No additional prototypes are required here.

// ==== Variable Access API (Consistent Naming) ====

/**
 * @brief Get environment variable value with fallback
 * @param key Variable name to retrieve
 * @param default_value Value to return if key not found
 * @return Variable value as string_view or default_value
 * @note A found value refers to a thread-local copy valid until the next
 * successful get() on the same thread or thread exit. The fallback is
 * borrowed from the caller. Use value() for an owned result.
 * Calls do not synchronize changes made directly to the process environment.
 */
std::string_view get(std::string_view key, std::string_view default_value = "");

/**
 * @brief Get environment variable value as owned string
 * @param key Variable name to retrieve
 * @param default_value Default value if variable not found
 * @return Variable value as std::string or default_value
 */
std::string value(std::string_view key, std::string_view default_value = "");

/**
 * @brief Get environment variable with fallback (never throws)
 * @param key Variable name to retrieve
 * @param fallback_value Default value if variable not found
 * @return Variable value as std::string or fallback_value
 * @note Consistent with numeric value_or<T>() family
 */
std::string value_or(std::string_view key, std::string_view fallback_value);

/**
 * @brief Try to get environment variable value
 * @param key Variable name to retrieve
 * @return std::optional<std::string> containing value or std::nullopt if not
 * found
 * @note Optional-based access for conditional configuration
 */
std::optional<std::string> try_value(std::string_view key);

/**
 * @brief Check if environment variable exists
 * @param key Variable name to check
 * @return True if variable exists, false otherwise
 * @note Preferred name following standard library conventions
 */
bool contains(std::string_view key);

/**
 * @brief Set environment variable with type-safe overwrite policy
 * @param key Variable name
 * @param value Variable value
 * @param overwrite_policy Policy for existing variables (maps to setenv
 * overwrite parameter)
 */
void set(std::string_view key, std::string_view value,
         overwrite overwrite_policy = overwrite::replace);

/**
 * @brief Remove environment variable
 * @param key Variable name to remove
 */
void unset(std::string_view key);

/**
 * @brief Save current environment variables to file
 * @param path Path to save the .env file
 * @note Only saves internally managed variables (loaded from .env files) for
 * security
 */
void save_to_file(std::string_view path);

// ==== Numeric Type Conversion Templates ====
// Numeric conversions consume the entire value without surrounding whitespace.
// Integers use base ten and floating-point values use a decimal point regardless
// of locale. Boolean words are ASCII case-insensitive.

namespace detail {
inline bool ascii_equal_folded(std::string_view text, std::string_view lower) {
    if (text.size() != lower.size()) {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const char folded = c >= 'A' && c <= 'Z'
                                ? static_cast<char>(c + ('a' - 'A'))
                                : c;
        if (folded != lower[i]) {
            return false;
        }
    }
    return true;
}

template <class T>
std::errc parse_arithmetic(std::string_view text, T &out) {
    if (text.empty()) {
        return std::errc::invalid_argument;
    }
    if constexpr (std::is_same_v<T, bool>) {
        if (text == "1" || ascii_equal_folded(text, "true") ||
            ascii_equal_folded(text, "yes") || ascii_equal_folded(text, "on")) {
            out = true;
            return {};
        }
        if (text == "0" || ascii_equal_folded(text, "false") ||
            ascii_equal_folded(text, "no") || ascii_equal_folded(text, "off")) {
            out = false;
            return {};
        }
        return std::errc::invalid_argument;
    } else {
        if (text.front() == '+') {
            text.remove_prefix(1);
            if (text.empty() || text.front() == '-') {
                return std::errc::invalid_argument;
            }
        }

        T parsed{};
        const char *end = text.data() + text.size();
        if constexpr (requires { std::from_chars(text.data(), end, parsed); }) {
            const auto [ptr, error] = std::from_chars(text.data(), end, parsed);
            if (ptr != end) {
                return std::errc::invalid_argument;
            }
            if (error != std::errc{}) {
                return error;
            }
        } else if constexpr (std::is_floating_point_v<T>) {
            // Some standard libraries provide only integral from_chars.
            std::istringstream input{std::string(text)};
            input.imbue(std::locale::classic());
            if (!(input >> std::noskipws >> parsed) || !input.eof()) {
                return std::errc::invalid_argument;
            }
            const auto mantissa = text.substr(0, text.find_first_of("eE"));
            if (parsed == T{} && mantissa.find_first_of("123456789") !=
                                      std::string_view::npos) {
                return std::errc::result_out_of_range;
            }
        } else {
            return std::errc::invalid_argument;
        }
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(parsed)) {
                return std::errc::invalid_argument;
            }
        }
        out = parsed;
        return {};
    }
}
} // namespace detail

template <class T>
inline bool parse_arithmetic_from_string(std::string_view text, T &out) noexcept {
    try {
        return detail::parse_arithmetic(text, out) == std::errc{};
    } catch (...) {
        return false;
    }
}

/** @brief Read and convert an optional environment variable. */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline std::optional<T> try_value(std::string_view key) noexcept {
    try {
        const auto text = try_value(key);
        T result{};
        if (text && detail::parse_arithmetic(*text, result) == std::errc{}) {
            return result;
        }
    } catch (...) {
        // Preserve the no-throw optional API.
    }
    return std::nullopt;
}

/**
 * @brief Get environment variable value with fallback (never throws)
 * @param key Variable name to retrieve
 * @param fallback_value Default value if variable not found or conversion fails
 * @return Variable value as T or fallback_value
 * @note This function provides noexcept guarantee and never throws exceptions
 * @note Consistent with string value_or() function
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline T value_or(std::string_view key, T fallback_value) noexcept {
    return try_value<T>(key).value_or(fallback_value);
}

/**
 * @brief Get required environment variable value (throws on missing/invalid)
 * @param key Variable name to retrieve
 * @return Variable value as T
 * @throws std::invalid_argument if the variable is missing or malformed
 * @throws std::out_of_range if the conversion reports a range error
 * @note Use this when the variable is mandatory for application logic
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline T value_required(std::string_view key) {
    const auto text = try_value(key);
    if (!text) {
        throw std::invalid_argument("Required environment variable not found");
    }

    T result{};
    const auto error = detail::parse_arithmetic(*text, result);
    if (error == std::errc::result_out_of_range) {
        throw std::out_of_range("Environment variable value out of range");
    }
    if (error != std::errc{}) {
        throw std::invalid_argument("Invalid environment variable value");
    }
    return result;
}

// ==== C++23 Enhanced Get API ====

#if DOTENV_HAS_STD_EXPECTED
/**
 * @brief Get required environment variable value with std::expected (C++23+)
 * @param key Variable name to retrieve
 * @return std::expected<std::string, dotenv_error> containing value or error
 * @note Enhanced C++23 API with modern error handling
 */
inline std::expected<std::string, dotenv_error>
value_expected(std::string_view key) {
    if (auto found = try_value(key)) {
        return std::move(*found);
    }
    return std::unexpected(dotenv_error::key_not_found);
}

/**
 * @brief Get required numeric value with std::expected (C++23+)
 * @param key Variable name to retrieve
 * @return std::expected<T, dotenv_error> containing value or error
 * @note Enhanced C++23 API with type-safe error handling
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline std::expected<T, dotenv_error> value_expected(std::string_view key) {
    const auto text = try_value(key);
    if (!text) {
        return std::unexpected(dotenv_error::key_not_found);
    }

    T result{};
    const auto error = detail::parse_arithmetic(*text, result);
    if (error == std::errc::result_out_of_range) {
        return std::unexpected(dotenv_error::invalid_argument);
    }
    if (error != std::errc{}) {
        return std::unexpected(dotenv_error::invalid_format);
    }
    return result;
}
#endif // DOTENV_HAS_STD_EXPECTED

// ==== Legacy API Compatibility (Minimal Deprecated Aliases) ====

/**
 * @deprecated Use contains() instead - follows standard library naming
 */
[[deprecated("Use contains() instead - follows standard library naming")]]
inline bool has(std::string_view key) {
    return contains(key);
}

/**
 * @deprecated Use value_or<T>() instead for consistent naming
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
[[deprecated("Use value_or<T>() instead for consistent naming")]]
inline T get_or(std::string_view key, T fallback_value) noexcept {
    return value_or(key, fallback_value);
}

/**
 * @deprecated Use value_required<T>() instead for consistent naming
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
[[deprecated("Use value_required<T>() instead for consistent naming")]]
inline T get_required(std::string_view key) {
    return value_required<T>(key);
}

/**
 * @deprecated Use try_value<T>() instead for consistent naming
 */
template <class T, typename = std::enable_if_t<std::is_arithmetic_v<T>>>
[[deprecated("Use try_value<T>() instead for consistent naming")]]
inline std::optional<T> try_get(std::string_view key) noexcept {
    return try_value<T>(key);
}

/**
 * @deprecated Use save_to_file() for explicit destination clarity
 */
[[deprecated("Use save_to_file() for explicit destination clarity")]]
inline void save(std::string_view path) {
    save_to_file(path);
}

/**
 * @deprecated Use set() with overwrite enum for type safety
 */
[[deprecated("Use set() with overwrite enum for type safety")]]
inline void set(std::string_view key, std::string_view value, bool replace) {
    set(key, value, replace ? overwrite::replace : overwrite::preserve);
}

} // namespace dotenv
