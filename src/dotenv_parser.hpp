#pragma once

#include "dotenv.hpp"

namespace dotenv::detail {

struct ParsedFile {
    configuration values;
    int count = 0;
};

ParsedFile read_values(const std::filesystem::path &path);

} // namespace dotenv::detail
