#include "dotenv_simd.hpp"

#include "dotenv.hpp"
#include "dotenv_mmap.hpp"
#include <algorithm>
#include <bit>
#include <immintrin.h>

namespace dotenv::simd {

bool is_avx2_available() noexcept {
    return __builtin_cpu_supports("avx2");
}

namespace {

__attribute__((target("avx2")))
std::size_t count_avx2(std::string_view content, char delimiter) noexcept {
    const auto needle = _mm256_set1_epi8(delimiter);
    std::size_t count = 0;
    while (content.size() >= AVX2_VECTOR_SIZE) {
        const auto chunk = _mm256_loadu_si256(
            reinterpret_cast<const __m256i *>(content.data()));
        const auto mask = static_cast<unsigned>(
            _mm256_movemask_epi8(_mm256_cmpeq_epi8(chunk, needle)));
        count += static_cast<std::size_t>(std::popcount(mask));
        content.remove_prefix(AVX2_VECTOR_SIZE);
    }
    return count + static_cast<std::size_t>(
                       std::count(content.begin(), content.end(), delimiter));
}

} // namespace

std::size_t count_lines_avx2(std::string_view content, char delimiter) noexcept {
    if (content.size() >= AVX2_VECTOR_SIZE && is_avx2_available()) {
        return count_avx2(content, delimiter);
    }
    return static_cast<std::size_t>(
        std::count(content.begin(), content.end(), delimiter));
}

auto load_simd_mmap(const std::string &filename)
    -> std::optional<std::unordered_map<std::string, std::string>> try {
    mapped_file file;
    if (!file.map(filename)) {
        return std::nullopt;
    }

    auto bindings = parse_values(file.view());
    std::unordered_map<std::string, std::string> result;
    result.reserve(bindings.size());
    for (auto &[key, value] : bindings) {
        if (value) {
            result.emplace(key, std::move(*value));
        }
    }
    return result;
} catch (const std::exception &) {
    return std::nullopt;
}

} // namespace dotenv::simd
