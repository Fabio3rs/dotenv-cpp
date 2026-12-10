#include "dotenv_parser.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <fstream>
#include <limits>

namespace {

constexpr std::size_t default_line_limit = 8192;
constexpr std::size_t default_key_limit = 256;
constexpr std::size_t default_value_limit = 4096;

std::size_t limit_or(std::size_t limit, std::size_t fallback) {
    return limit != 0 ? limit : fallback;
}

constexpr std::string_view space = " \t\v\f";
constexpr std::string_view newline = "\r\n";

void consume_space(std::string_view &text) {
    const auto next = text.find_first_not_of(space);
    text.remove_prefix(next == text.npos ? text.size() : next);
}

std::size_t line_size(std::string_view text) {
    const auto size = text.find_first_of(newline);
    return size == text.npos ? text.size() : size;
}

void consume_line(std::string_view &text) {
    text.remove_prefix(line_size(text));
    if (!text.empty()) {
        text.remove_prefix(text.starts_with("\r\n") ? 2 : 1);
    }
}

void increment(int &count) {
    if (count == std::numeric_limits<int>::max()) {
        throw std::length_error("Too many dotenv records");
    }
    ++count;
}

char decoded_escape(char c, char quote) {
    if (c == '\\' || c == quote) {
        return c;
    }
    if (quote == '\'') {
        return '\0';
    }
    switch (c) {
    case '\'':
        return '\'';
    case 'a':
        return '\a';
    case 'b':
        return '\b';
    case 'f':
        return '\f';
    case 'n':
        return '\n';
    case 'r':
        return '\r';
    case 't':
        return '\t';
    case 'v':
        return '\v';
    default:
        return '\0';
    }
}

bool quoted_value(std::string_view &text, dotenv::detail::Binding &binding,
                  std::size_t max_value, bool &too_long) {
    auto &value = *binding.value;
    const char quote = text.front();
    text.remove_prefix(1);
    while (!text.empty()) {
        char c = text.front();
        text.remove_prefix(1);
        if (c == quote) {
            return true;
        }
        if (c == '\\' && !text.empty()) {
            if (quote == '"' && text.starts_with('$')) {
                if (value.size() < max_value) {
                    binding.literal_dollars.push_back(value.size());
                }
                c = '$';
                text.remove_prefix(1);
            } else if (const char decoded =
                           decoded_escape(text.front(), quote)) {
                c = decoded;
                text.remove_prefix(1);
            }
        } else if (c == '\r') {
            if (text.starts_with('\n')) {
                text.remove_prefix(1);
            }
            c = '\n';
        }
        if (value.size() < max_value) {
            value.push_back(c);
        } else {
            too_long = true;
        }
    }
    return false;
}

enum class Record { binding, skipped, rejected, rejected_consumed };

Record parse_record(std::string_view &text, dotenv::detail::Binding &binding,
                    std::size_t max_key, std::size_t max_value) {
    consume_space(text);
    if (text.starts_with("export") && text.size() > 6 &&
        space.find(text[6]) != space.npos) {
        text.remove_prefix(6);
        consume_space(text);
    }
    if (text.empty() || text.starts_with('#') ||
        newline.find(text.front()) != newline.npos) {
        consume_line(text);
        return Record::skipped;
    }

    std::string_view key;
    if (text.starts_with('\'')) {
        const auto end = text.find_first_of("'\r\n", 1);
        if (end == text.npos || text[end] != '\'') {
            return Record::rejected;
        }
        key = text.substr(1, end - 1);
        text.remove_prefix(end + 1);
    } else {
        key = text.substr(0, text.find_first_of("=# \t\v\f\r\n"));
        text.remove_prefix(key.size());
    }
    bool too_long = false;
    consume_space(text);
    if (text.starts_with('=')) {
        text.remove_prefix(1);
        consume_space(text);
        binding.value.emplace();
        if (text.starts_with('"') || text.starts_with('\'')) {
            if (!quoted_value(text, binding, max_value, too_long)) {
                return Record::rejected;
            }
        } else {
            auto raw = text.substr(0, line_size(text));
            text.remove_prefix(raw.size());
            for (auto hash = raw.find('#'); hash != raw.npos;
                 hash = raw.find('#', hash + 1)) {
                if (hash != 0 && space.find(raw[hash - 1]) != space.npos) {
                    raw = raw.substr(0, hash);
                    break;
                }
            }
            const auto end = raw.find_last_not_of(space);
            raw = end == raw.npos ? std::string_view{} : raw.substr(0, end + 1);
            too_long = raw.size() > max_value;
            if (!too_long) {
                *binding.value = raw;
            }
        }
    }
    consume_space(text);
    if (!text.empty() && !text.starts_with('#') &&
        newline.find(text.front()) == newline.npos) {
        return Record::rejected;
    }
    consume_line(text);
    if (too_long || key.size() > max_key || !dotenv::detail::valid_key(key) ||
        (binding.value && binding.value->find('\0') != std::string::npos)) {
        return Record::rejected_consumed;
    }
    binding.key = key;
    return Record::binding;
}

dotenv::detail::ParsedFile parse_text(std::string_view text,
                                      dotenv::parse_limits limits) {
    dotenv::detail::ParsedFile result;
    const auto max_line = limit_or(limits.max_line_length, default_line_limit);
    const auto max_key = limit_or(limits.max_key_length, default_key_limit);
    const auto max_value =
        limit_or(limits.max_value_length, default_value_limit);
    if (text.starts_with("\xEF\xBB\xBF")) {
        text.remove_prefix(3);
    }
    while (!text.empty()) {
        auto remaining = text;
        dotenv::detail::Binding binding;
        auto record = parse_record(remaining, binding, max_key, max_value);
        if (record == Record::rejected) {
            // A malformed binding may have looked across subsequent lines.
            remaining = text;
            consume_line(remaining);
        }
        auto consumed = text.substr(0, text.size() - remaining.size());
        while (!consumed.empty()) {
            if (line_size(consumed) > max_line) {
                record = Record::rejected;
            }
            increment(result.stats.lines_processed);
            consume_line(consumed);
        }
        text = remaining;
        if (record == Record::binding) {
            result.bindings.push_back(std::move(binding));
        } else if (record == Record::skipped) {
            increment(result.stats.variables_skipped);
        } else {
            increment(result.stats.variables_rejected);
        }
    }
    return result;
}

std::optional<std::string> expand(const dotenv::detail::Binding &binding,
                                  const dotenv::configuration &prior,
                                  const dotenv::detail::EnvironmentLookup &env,
                                  bool process_first, std::size_t max_value) {
    std::string_view text = *binding.value;
    const auto input_size = text.size();
    std::string result;
    const auto append = [&](std::string_view part) {
        if (part.size() > max_value - result.size()) {
            return false;
        }
        result.append(part);
        return true;
    };
    while (!text.empty()) {
        const auto start = text.find("${");
        if (start == text.npos) {
            if (!append(text)) {
                return std::nullopt;
            }
            break;
        }
        if (!append(text.substr(0, start))) {
            return std::nullopt;
        }
        text.remove_prefix(start);
        if (std::binary_search(binding.literal_dollars.begin(),
                               binding.literal_dollars.end(),
                               input_size - text.size())) {
            if (!append(text.substr(0, 2))) {
                return std::nullopt;
            }
            text.remove_prefix(2);
            continue;
        }
        const auto separator = text.find_first_of(":}", 2);
        if (separator == text.npos) {
            return append(text) ? std::optional(std::move(result))
                                : std::nullopt;
        }
        const auto key = std::string(text.substr(2, separator - 2));
        auto end = separator;
        std::string_view fallback;
        if (text[separator] == ':') {
            if (text.substr(separator).starts_with(":-")) {
                end = text.find('}', separator + 2);
                if (end == text.npos) {
                    return append(text) ? std::optional(std::move(result))
                                        : std::nullopt;
                }
                fallback = text.substr(separator + 2, end - separator - 2);
            } else {
                if (!append(text.substr(0, 2))) {
                    return std::nullopt;
                }
                text.remove_prefix(2);
                continue;
            }
        }

        const auto local = prior.find(key);
        std::optional<std::string> external;
        if (env && (process_first || local == prior.end())) {
            external = env(key);
        }
        const std::string_view value =
            external ? std::string_view(*external)
            : local != prior.end()
                ? (local->second ? std::string_view(*local->second)
                                 : std::string_view{})
                : fallback;
        if (!append(value)) {
            return std::nullopt;
        }
        text.remove_prefix(end + 1);
    }
    return result;
}

} // namespace

bool dotenv::detail::valid_key(std::string_view key) {
    if (key.empty()) {
        return false;
    }
    for (auto it = key.begin(); it != key.end();) {
        const auto lead = static_cast<unsigned char>(*it++);
        if (lead < 0x80) {
            if (!(lead >= 'A' && lead <= 'Z') &&
                !(lead >= 'a' && lead <= 'z') &&
                !(lead >= '0' && lead <= '9') && lead != '_' && lead != '.' &&
                lead != '-') {
                return false;
            }
            continue;
        }
        const int followers = lead >= 0xc2 && lead <= 0xdf   ? 1
                              : lead >= 0xe0 && lead <= 0xef ? 2
                              : lead >= 0xf0 && lead <= 0xf4 ? 3
                                                             : 0;
        if (followers == 0 || key.end() - it < followers) {
            return false;
        }
        const auto second = static_cast<unsigned char>(*it);
        if ((lead == 0xe0 && second < 0xa0) ||
            (lead == 0xed && second > 0x9f) ||
            (lead == 0xf0 && second < 0x90) ||
            (lead == 0xf4 && second > 0x8f)) {
            return false;
        }
        for (int i = 0; i < followers; ++i) {
            const auto next = static_cast<unsigned char>(*it++);
            if (next < 0x80 || next > 0xbf) {
                return false;
            }
        }
    }
    return true;
}

void dotenv::detail::write_assignment(std::ostream &output,
                                      std::string_view key,
                                      std::string_view value) {
    output << key << "=\"";
    for (std::size_t i = 0; i < value.size(); ++i) {
        const char c = value[i];
        switch (c) {
        case '\n':
            output << "\\n";
            break;
        case '\r':
            output << "\\r";
            break;
        case '\t':
            output << "\\t";
            break;
        default:
            if (c == '\\' || c == '"' ||
                (c == '$' && i + 1 < value.size() && value[i + 1] == '{')) {
                output.put('\\');
            }
            output.put(c);
            break;
        }
    }
    output << "\"\n";
}

auto dotenv::detail::read_bindings(const std::filesystem::path &path,
                                   parse_limits limits) -> ParsedFile {
    errno = 0;
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        const auto error = errno != 0
                               ? std::error_code(errno, std::generic_category())
                               : std::make_error_code(std::errc::io_error);
        throw std::system_error(error, "Cannot open dotenv file");
    }

    std::string text;
    std::array<char, 8192> block;
    while (
        input.read(block.data(), static_cast<std::streamsize>(block.size()))) {
        text.append(block.data(), block.size());
    }
    if (input.bad() || !input.eof()) {
        throw std::system_error(std::make_error_code(std::errc::io_error),
                                "Cannot read dotenv input");
    }
    text.append(block.data(), static_cast<std::size_t>(input.gcount()));
    return parse_text(text, limits);
}

auto dotenv::detail::resolve_bindings(ParsedFile &file, parse_limits limits,
                                      const EnvironmentLookup &environment,
                                      bool process_first) -> configuration {
    configuration result;
    result.reserve(file.bindings.size());
    const auto max_value =
        limit_or(limits.max_value_length, default_value_limit);
    for (auto &binding : file.bindings) {
        auto &key = binding.key;
        auto &value = binding.value;
        if (value) {
            if (value->find("${") != std::string::npos) {
                auto expanded = expand(binding, result, environment,
                                       process_first, max_value);
                if (!expanded) {
                    increment(file.stats.variables_rejected);
                    continue;
                }
                value = std::move(expanded);
            }
            increment(file.stats.variables_loaded);
        } else {
            increment(file.stats.variables_skipped);
        }
        result.insert_or_assign(std::move(key), std::move(value));
    }
    return result;
}

auto dotenv::parse_values(std::string_view text, parse_limits limits)
    -> configuration {
    auto file = parse_text(text, limits);
    return detail::resolve_bindings(file, limits);
}

auto dotenv::find_dotenv(const std::filesystem::path &start,
                         const std::filesystem::path &filename)
    -> std::filesystem::path {
    if (filename.empty() || filename.has_parent_path() ||
        filename.has_root_path()) {
        throw std::invalid_argument("Expected a dotenv filename");
    }
    auto directory = start.empty() ? std::filesystem::current_path()
                                   : std::filesystem::absolute(start);
    directory = directory.lexically_normal();
    while (true) {
        auto candidate = directory / filename;
        std::error_code error;
        if (std::filesystem::is_regular_file(candidate, error)) {
            return candidate;
        }
        if (error && error != std::errc::no_such_file_or_directory &&
            error != std::errc::not_a_directory) {
            throw std::system_error(error, "Cannot inspect dotenv candidate");
        }
        const auto parent = directory.parent_path();
        if (parent == directory || parent.empty()) {
            return {};
        }
        directory = parent;
    }
}
