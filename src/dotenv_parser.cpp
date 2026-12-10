#include "dotenv_parser.hpp"

#include <cerrno>
#include <fstream>
#include <istream>
#include <limits>
#include <sstream>

namespace {

// Função para remover espaços em branco no início e fim
static auto trim(std::string_view str) -> std::string_view {
    const auto start = str.find_first_not_of(" \t\r\n");
    if (start == std::string_view::npos) {
        return {};
    }
    const auto end = str.find_last_not_of(" \t\r\n");
    return str.substr(start, end - start + 1);
}

// Função para processar aspas e escape básico
static auto process_quoted_value(std::string_view value) -> std::string {
    auto trimmed = trim(value);

    // Se não tem aspas, retorna como está
    if (trimmed.size() < 2) {
        return std::string(trimmed);
    }

    // Verifica se está entre aspas simples ou duplas
    char quote_char = '\0';
    if ((trimmed.front() == '"' && trimmed.back() == '"') ||
        (trimmed.front() == '\'' && trimmed.back() == '\'')) {
        quote_char = trimmed.front();
        trimmed = trimmed.substr(1, trimmed.size() - 2); // Remove aspas
    }

    // Se não tinha aspas, retorna trimmed
    if (quote_char == '\0') {
        return std::string(trimmed);
    }

    // Processa escape básico apenas para aspas duplas
    std::string result;
    result.reserve(trimmed.size());

    for (size_t i = 0; i < trimmed.size(); ++i) {
        if (quote_char == '"' && trimmed[i] == '\\' && i + 1 < trimmed.size()) {
            char next = trimmed[i + 1];
            switch (next) {
            case 'n':
                result += '\n';
                break;
            case 't':
                result += '\t';
                break;
            case 'r':
                result += '\r';
                break;
            case '\\':
                result += '\\';
                break;
            case '"':
                result += '"';
                break;
            default:
                result += '\\';
                result += next;
                break;
            }
            ++i; // Pula o próximo caractere
        } else {
            result += trimmed[i];
        }
    }

    return result;
}

// Limites de segurança para evitar DoS
static constexpr size_t MAX_LINE_LENGTH = 8192;
static constexpr size_t MAX_KEY_LENGTH = 256;
static constexpr size_t MAX_VALUE_LENGTH = 4096;

// Validação de chave (deve ser um identificador válido)
static auto is_valid_key(std::string_view key) -> bool {
    if (key.empty() || key.size() > MAX_KEY_LENGTH) {
        return false;
    }

    const auto is_letter = [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    };
    if (!is_letter(key.front()) && key.front() != '_') {
        return false;
    }

    // Restante deve ser alfanumérico ou underscore
    for (size_t i = 1; i < key.size(); ++i) {
        const char c = key[i];
        if (!is_letter(c) && (c < '0' || c > '9') && c != '_') {
            return false;
        }
    }

    return true;
}

void parse_assignment(std::string_view line, dotenv::configuration &assignments,
                      int &count) {
    auto trimmed_line = trim(line);

    // Early returns para filtros
    if (trimmed_line.empty() || trimmed_line[0] == '#') {
        return;
    }

    if (trimmed_line.size() > MAX_LINE_LENGTH) {
        return;
    }

    // Buscar primeiro '=' - parsing simplificado e correto
    // Aspas só importam para o VALOR, não durante a busca do '='
    size_t eq_pos = trimmed_line.find('=');

    // Early return: sem separador '='
    if (eq_pos == std::string_view::npos) {
        return;
    }

    auto raw_key = trim(trimmed_line.substr(0, eq_pos));

    // Early return: chave inválida
    if (!is_valid_key(raw_key)) {
        return;
    }

    auto raw_value = trimmed_line.substr(eq_pos + 1);
    auto processed_value = process_quoted_value(raw_value);
    if (processed_value.find('\0') != std::string::npos) {
        return;
    }

    if (processed_value.size() > MAX_VALUE_LENGTH) {
        return;
    }

    assignments.insert_or_assign(std::string(raw_key),
                                 std::move(processed_value));
    ++count;
}

dotenv::detail::ParsedFile parse_stream(std::istream &input) {
    dotenv::detail::ParsedFile result;
    bool first_line = true;
    for (std::string line; std::getline(input, line);) {
        std::string_view text = line;
        if (first_line && text.starts_with("\xEF\xBB\xBF")) {
            text.remove_prefix(3);
        }
        first_line = false;
        if (text.size() <= MAX_LINE_LENGTH) {
            if (result.count == std::numeric_limits<int>::max()) {
                throw std::length_error("Too many dotenv assignments");
            }
            parse_assignment(text, result.values, result.count);
        }
    }
    if (input.bad() || !input.eof()) {
        throw std::system_error(std::make_error_code(std::errc::io_error),
                                "Cannot read dotenv input");
    }
    return result;
}

} // namespace

auto dotenv::detail::read_values(const std::filesystem::path &path)
    -> ParsedFile {
    errno = 0;
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) {
        const auto error = errno != 0
                               ? std::error_code(errno, std::generic_category())
                               : std::make_error_code(std::errc::io_error);
        throw std::system_error(error, "Cannot open dotenv file");
    }
    return parse_stream(input);
}

auto dotenv::parse_values(std::string_view text) -> configuration {
    std::istringstream input{std::string(text)};
    return parse_stream(input).values;
}

auto dotenv::dotenv_values(const std::filesystem::path &path) -> configuration {
    return detail::read_values(path).values;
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
