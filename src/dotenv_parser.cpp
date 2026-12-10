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

std::size_t line_size(std::string_view text, bool has_cr) {
    const auto end = has_cr ? text.find_first_of(newline) : text.find('\n');
    return end == text.npos ? text.size() : end;
}

void skip_line_end(std::string_view &text) {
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
    auto &value = binding.value.emplace<std::string>();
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

enum class Record { binding, skipped, rejected };

Record parse_record(std::string_view &input, dotenv::detail::Binding &binding,
                    std::size_t max_line, std::size_t max_key,
                    std::size_t max_value, bool has_cr, int &lines_processed) {
    const auto first_line = line_size(input, has_cr);
    auto line = input.substr(0, first_line);
    const auto original = input;
    input.remove_prefix(first_line);
    skip_line_end(input);
    increment(lines_processed);
    bool line_too_long = first_line > max_line;

    consume_space(line);
    if (line.starts_with("export") && line.size() > 6 &&
        space.find(line[6]) != space.npos) {
        line.remove_prefix(6);
        consume_space(line);
    }
    if (line.empty() || line.starts_with('#')) {
        return line_too_long ? Record::rejected : Record::skipped;
    }

    std::string_view key;
    if (line.starts_with('\'')) {
        const auto end = line.find('\'', 1);
        if (end == line.npos) {
            return Record::rejected;
        }
        key = line.substr(1, end - 1);
        line.remove_prefix(end + 1);
    } else {
        key = line.substr(0, line.find_first_of("=# \t\v\f"));
        line.remove_prefix(key.size());
    }
    consume_space(line);

    if (line.starts_with('=')) {
        line.remove_prefix(1);
        consume_space(line);
        if (line.starts_with('"') || line.starts_with('\'')) {
            auto quoted = original.substr(
                static_cast<std::size_t>(line.data() - original.data()));
            bool value_too_long = false;
            if (!quoted_value(quoted, binding, max_value, value_too_long)) {
                return Record::rejected;
            }

            const auto tail_size = line_size(quoted, has_cr);
            line = quoted.substr(0, tail_size);
            quoted.remove_prefix(tail_size);
            skip_line_end(quoted);
            consume_space(line);
            if (!line.empty() && !line.starts_with('#')) {
                return Record::rejected;
            }

            if (quoted.size() < input.size()) {
                // Count and check the remaining physical lines of the binding.
                auto rest = input.substr(0, input.size() - quoted.size());
                while (!rest.empty()) {
                    const auto size = line_size(rest, has_cr);
                    line_too_long |= size > max_line;
                    increment(lines_processed);
                    rest.remove_prefix(size);
                    skip_line_end(rest);
                }
                input = quoted;
            }
            if (value_too_long) {
                return Record::rejected;
            }
        } else {
            for (auto hash = line.find('#'); hash != line.npos;
                 hash = line.find('#', hash + 1)) {
                if (hash != 0 && space.find(line[hash - 1]) != space.npos) {
                    line = line.substr(0, hash);
                    break;
                }
            }
            std::size_t end = line.size();
            while (end != 0 && space.find(line[end - 1]) != space.npos) {
                --end;
            }
            if (end > max_value) {
                return Record::rejected;
            }
            binding.value = line.substr(0, end);
        }
    } else if (!line.empty() && !line.starts_with('#')) {
        return Record::rejected;
    }
    if (line_too_long || key.size() > max_key ||
        !dotenv::detail::valid_key(key) ||
        binding.text().find('\0') != std::string_view::npos) {
        return Record::rejected;
    }
    binding.key = key;
    return Record::binding;
}

dotenv::detail::ParsedFile parse_text(std::string_view text,
                                      dotenv::parse_limits limits,
                                      bool keep_order = false) {
    dotenv::detail::ParsedFile result;
    const auto max_line = limit_or(limits.max_line_length, default_line_limit);
    const auto max_key = limit_or(limits.max_key_length, default_key_limit);
    const auto max_value =
        limit_or(limits.max_value_length, default_value_limit);
    if (text.starts_with("\xEF\xBB\xBF")) {
        text.remove_prefix(3);
    }
    const bool has_cr = text.find('\r') != text.npos;
    result.has_expansion = text.find("${") != text.npos;
    if (keep_order || result.has_expansion) {
        // Bound the initial allocation for inputs dominated by comments.
        result.bindings.reserve(std::min<std::size_t>(text.size() / 48, 4096));
    }
    while (!text.empty()) {
        dotenv::detail::Binding binding;
        const auto record =
            parse_record(text, binding, max_line, max_key, max_value, has_cr,
                         result.stats.lines_processed);
        if (record == Record::binding) {
            increment(binding.assigned() ? result.stats.variables_loaded
                                         : result.stats.variables_skipped);
            result.has_declarations |= !binding.assigned();
            if (keep_order || result.has_expansion) {
                result.bindings.push_back(std::move(binding));
            } else {
                result.values.insert_or_assign(std::move(binding.key),
                                               binding.take_value());
            }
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
    std::string_view text = binding.text();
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
                                   parse_limits limits, bool keep_order)
    -> ParsedFile {
    errno = 0;
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        const auto error = errno != 0
                               ? std::error_code(errno, std::generic_category())
                               : std::make_error_code(std::errc::io_error);
        throw std::system_error(error, "Cannot open dotenv file");
    }

    auto text = std::make_unique<std::string>();
    std::array<char, 8192> block;
    while (
        input.read(block.data(), static_cast<std::streamsize>(block.size()))) {
        text->append(block.data(), block.size());
    }
    if (input.bad() || !input.eof()) {
        throw std::system_error(std::make_error_code(std::errc::io_error),
                                "Cannot read dotenv input");
    }
    text->append(block.data(), static_cast<std::size_t>(input.gcount()));
    auto file = parse_text(*text, limits, keep_order);
    if (!file.bindings.empty()) {
        file.source = std::move(text);
    }
    return file;
}

auto dotenv::detail::resolve_bindings(ParsedFile &file, parse_limits limits,
                                      const EnvironmentLookup &environment,
                                      bool process_first) -> configuration {
    if (file.bindings.empty()) {
        return std::move(file.values);
    }
    configuration result;
    result.reserve(file.bindings.size());
    const auto max_value =
        limit_or(limits.max_value_length, default_value_limit);
    for (auto &binding : file.bindings) {
        if (file.has_expansion &&
            binding.text().find("${") != std::string_view::npos) {
            auto expanded =
                expand(binding, result, environment, process_first, max_value);
            if (!expanded) {
                --file.stats.variables_loaded;
                increment(file.stats.variables_rejected);
                continue;
            }
            result.insert_or_assign(std::move(binding.key),
                                    std::move(expanded));
        } else {
            result.insert_or_assign(std::move(binding.key),
                                    binding.take_value());
        }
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
