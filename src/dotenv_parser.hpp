#pragma once

#include "dotenv.h"
#include "dotenv.hpp"

#include <functional>
#include <iosfwd>
#include <vector>

namespace dotenv::detail {

struct Binding {
    std::string key;
    std::optional<std::string> value;
    std::vector<std::size_t> literal_dollars;
};

struct ParsedFile {
    std::vector<Binding> bindings;
    dotenv_load_stats_t stats{};
};

using EnvironmentLookup =
    std::function<std::optional<std::string>(const std::string &)>;

bool valid_key(std::string_view key);
void write_assignment(std::ostream &output, std::string_view key,
                      std::string_view value);
ParsedFile read_bindings(const std::filesystem::path &path,
                         parse_limits limits);
configuration resolve_bindings(ParsedFile &file, parse_limits limits,
                               const EnvironmentLookup &environment = {},
                               bool process_first = false);

} // namespace dotenv::detail
