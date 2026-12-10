#pragma once

#include "dotenv.h"
#include "dotenv.hpp"

#include <functional>
#include <iosfwd>
#include <memory>
#include <variant>
#include <vector>

namespace dotenv::detail {

struct Binding {
    std::string key;
    std::variant<std::monostate, std::string_view, std::string> value;
    std::vector<std::size_t> literal_dollars;

    bool assigned() const {
        return !std::holds_alternative<std::monostate>(value);
    }

    std::string_view text() const {
        if (const auto *owned = std::get_if<std::string>(&value)) {
            return *owned;
        }
        if (const auto *borrowed = std::get_if<std::string_view>(&value)) {
            return *borrowed;
        }
        return {};
    }

    std::optional<std::string> take_value() {
        if (auto *owned = std::get_if<std::string>(&value)) {
            return std::move(*owned);
        }
        if (const auto *borrowed = std::get_if<std::string_view>(&value)) {
            return std::string(*borrowed);
        }
        return std::nullopt;
    }
};

struct ParsedFile {
    // The input buffer owns the unquoted values referenced by ordered bindings.
    std::unique_ptr<std::string> source;
    configuration values;
    std::vector<Binding> bindings;
    dotenv_load_stats_t stats{};
    bool has_expansion = false;
    bool has_declarations = false;
};

using EnvironmentLookup =
    std::function<std::optional<std::string>(const std::string &)>;

bool valid_key(std::string_view key);
void write_assignment(std::ostream &output, std::string_view key,
                      std::string_view value);
ParsedFile read_bindings(const std::filesystem::path &path, parse_limits limits,
                         bool keep_order = false);
configuration resolve_bindings(ParsedFile &file, parse_limits limits,
                               const EnvironmentLookup &environment = {},
                               bool process_first = false);

} // namespace dotenv::detail
