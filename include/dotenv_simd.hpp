#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

/// SIMD-accelerated dotenv operations using AVX2 when available
namespace dotenv::simd {

constexpr inline size_t AVX2_VECTOR_SIZE = 32; // 256 bits / 8 bits per byte
constexpr inline size_t AVX2_ALIGNMENT = 32;

/**
 * @brief Check if AVX2 is available at runtime
 * @return true if AVX2 instructions are supported
 */
[[nodiscard]] bool is_avx2_available() noexcept;

/**
 * @brief Count newlines in content using SIMD acceleration
 * @param content Content to scan
 * @param delimiter Line delimiter character
 * @return Number of lines found
 */
[[nodiscard]] auto count_lines_avx2(std::string_view content,
                                    char delimiter = '\n') noexcept -> size_t;

/**
 * @brief Visit each delimited line without allocating line storage.
 * @note The callback receives zero-based line numbers. A trailing delimiter
 * does not introduce an additional empty line.
 */
template <typename Callback>
[[nodiscard]] std::size_t process_lines_avx2(std::string_view content,
                                             char delimiter,
                                             Callback &&callback) {
    std::size_t line = 0;
    while (!content.empty()) {
        const auto end = content.find(delimiter);
        callback(line++, content.substr(0, end));
        if (end == content.npos) {
            break;
        }
        content.remove_prefix(end + 1);
    }
    return line;
}

/**
 * @brief Parse a memory-mapped file using the same syntax as parse_values().
 * @note Bare declarations are omitted from this legacy string map.
 */
[[nodiscard]] std::optional<std::unordered_map<std::string, std::string>>
load_simd_mmap(const std::string &filename);

} // namespace dotenv::simd
