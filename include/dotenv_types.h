#pragma once

#include <cstddef>

namespace dotenv {

/**
 * @brief Modern error enumeration for std::expected and std::pair returns
 * @note Type-safe replacement for legacy dotenv_error_t with clearer naming
 * @note Follows enum class best practices (Core Guidelines Enum.3/5)
 */
enum class dotenv_error {
    success = 0,       ///< Operation completed successfully
    file_not_found,    ///< .env file does not exist or cannot be accessed
    permission_denied, ///< Insufficient permissions to read file
    invalid_format,    ///< Malformed .env file syntax
    out_of_memory,     ///< Memory allocation failure during parsing
    invalid_argument,  ///< Invalid function argument provided
    key_not_found      ///< Requested environment variable key not found
};

/**
 * @brief Variable overwrite policy for setenv operations
 * @note Aligns with setenv(3) terminology: "if overwrite is nonzero..."
 */
enum class overwrite {
    preserve, ///< Don't overwrite existing variables (setenv overwrite=0)
    replace   ///< Overwrite existing variables (setenv overwrite=1)
};

/**
 * @brief Process environment application policy
 * @note Controls whether variables are applied to process environment via
 * setenv()
 */
enum class process_env_apply {
    no, ///< Keep variables internal only (accessible via dotenv::get)
    yes ///< Apply to process environment (setenv + internal storage)
};

/**
 * @brief Parse backend selection for load operations
 * @note Controls which parsing implementation to use
 */
enum class parse_backend {
    auto_detect, ///< Automatically choose best backend (size-based heuristics)
    traditional, ///< Force traditional sequential parsing
    simd         ///< Force SIMD-optimized parsing (if available)
};

/**
 * @brief Error handling policy for value retrieval
 * @note Replaces ThrowPolicy/NoThrowPolicy tag types
 */
enum class error_policy {
    throw_,  ///< Throw exception on conversion/missing value errors
    no_throw ///< Return default value on errors (noexcept guarantee)
};

/// Byte limits. A zero field selects the library default.
struct parse_limits {
    std::size_t max_line_length = 0;
    std::size_t max_key_length = 0;
    std::size_t max_value_length = 0;
};

/**
 * @brief Comprehensive load options structure
 * @note When applying to the process, preserve gives existing process
 * variables priority, including empty values. Internal-only loads apply the
 * overwrite policy to internal values. The last assignment in a file wins
 * before the overwrite policy is applied.
 */
struct load_options {
    overwrite overwrite_policy =
        overwrite::replace; ///< Variable overwrite policy
    process_env_apply apply_to_process =
        process_env_apply::yes; ///< Process environment policy
    parse_backend backend = parse_backend::auto_detect; ///< Backend selection

    parse_limits limits{};
};

} // namespace dotenv
