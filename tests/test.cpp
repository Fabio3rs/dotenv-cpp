#include "dotenv.h"
#include "dotenv.hpp"
#include "process_environment.hpp"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <thread>

class DotenvTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // Create unique test directory per process to avoid conflicts
        auto pid = test_environment::pid();
        auto tid = std::hash<std::thread::id>{}(std::this_thread::get_id());
        test_dir =
            std::filesystem::temp_directory_path() /
            ("dotenv_test_" + std::to_string(pid) + "_" + std::to_string(tid));
        std::filesystem::create_directories(test_dir);

        // Set up environment variables for testing with unique names
        test_prefix = "DOTENV_TEST_" + std::to_string(pid) + "_" +
                      std::to_string(tid) + "_";
        dotenv::set(test_prefix + "INT", "123");
        dotenv::set(test_prefix + "FLOAT", "456.78");
        dotenv::set(test_prefix + "INVALID", "invalid");

        // Create file paths
        test_env_file = test_dir / "test.env";
        parser_test_file = test_dir / "parser_test.env";
    }

    void TearDown() override {
        // Clean up environment variables after testing
        dotenv::unset(test_prefix + "INT");
        dotenv::unset(test_prefix + "FLOAT");
        dotenv::unset(test_prefix + "INVALID");

        // Clean up any test-specific variables
        dotenv::unset("NEW_KEY");
        dotenv::unset("SAVE_KEY");
        dotenv::unset("STRING_KEY");
        dotenv::unset("OPTIONAL_INT");
        dotenv::unset("OPTIONAL_FLOAT");
        dotenv::unset("OPTIONAL_INVALID");
        dotenv::unset("OPTIONAL_EMPTY");
        dotenv::unset("REPLACE_TEST");
        dotenv::unset("NEW_REPLACE_TEST");
        dotenv::unset("UNSET_TEST");

        // Clean up test files
        std::error_code error_code;
        std::filesystem::remove_all(test_dir, error_code);
    }

    std::filesystem::path test_dir;
    std::filesystem::path test_env_file;
    std::filesystem::path parser_test_file;
    std::string test_prefix;
};

TEST_F(DotenvTest, GetInt) {
    int value = dotenv::value_required<int>(test_prefix + "INT");
    EXPECT_EQ(value, 123);
}

TEST_F(DotenvTest, GetFloat) {
    auto value = dotenv::value_required<float>(test_prefix + "FLOAT");
    EXPECT_FLOAT_EQ(value, 456.78F);
}

TEST_F(DotenvTest, GetWithDefault) {
    constexpr int default_value = 42;
    int value = dotenv::value_or<int>("NON_EXISTENT_KEY", default_value);
    EXPECT_EQ(value, default_value);
}

TEST_F(DotenvTest, GetInvalidWithFallback) {
    constexpr int fallback_value = 42;
    int value = dotenv::value_or<int>(test_prefix + "INVALID", fallback_value);
    EXPECT_EQ(value,
              fallback_value); // Should fallback to 42 for invalid conversion
}

TEST_F(DotenvTest, GetRequiredThrows) {
    EXPECT_THROW(dotenv::value_required<int>(test_prefix + "INVALID"),
                 std::invalid_argument);
    EXPECT_THROW(dotenv::value_required<int>("NON_EXISTENT_KEY"),
                 std::invalid_argument);
}

TEST_F(DotenvTest, ContainsKey) {
    EXPECT_TRUE(dotenv::contains(test_prefix + "INT"));
    EXPECT_FALSE(dotenv::contains("NON_EXISTENT_KEY"));
}

TEST_F(DotenvTest, SetAndGet) {
    dotenv::set("NEW_KEY", "789");
    std::string value = dotenv::value("NEW_KEY");
    EXPECT_EQ(value, "789");
}

TEST_F(DotenvTest, SaveAndLoad) {
    dotenv::set("SAVE_KEY", "save_value");
    dotenv::save_to_file(test_env_file.string());

    dotenv::set("SAVE_KEY", "");
    auto [error, count] = dotenv::load_legacy(test_env_file.string());
    EXPECT_EQ(error, dotenv::dotenv_error::success);

    std::string value = dotenv::value("SAVE_KEY");
    EXPECT_EQ(value, "save_value");
}

TEST_F(DotenvTest, GetString) {
    dotenv::set("STRING_KEY", "string_value");

    // Teste value() com valor existente
    std::string value = dotenv::value("STRING_KEY");
    EXPECT_EQ(value, "string_value");

    // Teste value() com valor inexistente e default
    std::string default_value = dotenv::value("NONEXISTENT_KEY", "default");
    EXPECT_EQ(default_value, "default");

    // Teste value() com valor inexistente sem default
    std::string empty_value = dotenv::value("NONEXISTENT_KEY2");
    EXPECT_EQ(empty_value, "");
}

TEST_F(DotenvTest, ParserRobust) {
    // Criar arquivo .env de teste com várias features
    std::ofstream env_file(parser_test_file);
    env_file << "# Este é um comentário\n";
    env_file << "\n"; // Linha vazia
    env_file << "SIMPLE_KEY=simple_value\n";
    env_file << "KEY_WITH_SPACES = value_with_spaces \n";
    env_file << "QUOTED_DOUBLE=\"quoted value with spaces\"\n";
    env_file << "QUOTED_SINGLE='single quoted value'\n";
    env_file << "ESCAPED_CHARS=\"line1\\nline2\\ttab\"\n";
    env_file << "VALUE_WITH_EQUALS=key=value=format\n";
    env_file << "   TRIM_KEY   =   trim_value   \n";
    env_file << "# Outro comentário\n";
    env_file << "EMPTY_VALUE=\n";
    env_file << "QUOTED_EMPTY=\"\"\n";
    env_file.close();

    // Carregar o arquivo
    auto [error, count] = dotenv::load_legacy(parser_test_file.string());
    EXPECT_EQ(error, dotenv::dotenv_error::success);
    EXPECT_GT(count, 0);

    // Testar valores carregados
    EXPECT_EQ(dotenv::value("SIMPLE_KEY"), "simple_value");
    EXPECT_EQ(dotenv::value("KEY_WITH_SPACES"), "value_with_spaces");
    EXPECT_EQ(dotenv::value("QUOTED_DOUBLE"), "quoted value with spaces");
    EXPECT_EQ(dotenv::value("QUOTED_SINGLE"), "single quoted value");
    EXPECT_EQ(dotenv::value("ESCAPED_CHARS"), "line1\nline2\ttab");
    EXPECT_EQ(dotenv::value("VALUE_WITH_EQUALS"), "key=value=format");
    EXPECT_EQ(dotenv::value("TRIM_KEY"), "trim_value");
    EXPECT_EQ(dotenv::value("EMPTY_VALUE"), "");
    EXPECT_EQ(dotenv::value("QUOTED_EMPTY"), "");

    // Clean up variables loaded from file
    dotenv::unset("SIMPLE_KEY");
    dotenv::unset("KEY_WITH_SPACES");
    dotenv::unset("QUOTED_DOUBLE");
    dotenv::unset("QUOTED_SINGLE");
    dotenv::unset("ESCAPED_CHARS");
    dotenv::unset("VALUE_WITH_EQUALS");
    dotenv::unset("TRIM_KEY");
    dotenv::unset("EMPTY_VALUE");
    dotenv::unset("QUOTED_EMPTY");
}

TEST_F(DotenvTest, OptionalAPI) {
    // Testar try_value com valores existentes
    dotenv::set("OPTIONAL_INT", "42");
    dotenv::set("OPTIONAL_FLOAT", "3.14");
    dotenv::set("OPTIONAL_INVALID", "not_a_number");
    dotenv::set("OPTIONAL_EMPTY", "");

    // Teste try_value com sucesso
    auto int_result = dotenv::try_value<int>("OPTIONAL_INT");
    ASSERT_TRUE(int_result.has_value());
    EXPECT_EQ(int_result.value(), 42);

    auto float_result = dotenv::try_value<float>("OPTIONAL_FLOAT");
    ASSERT_TRUE(float_result.has_value());
    EXPECT_FLOAT_EQ(float_result.value(), 3.14F);

    // Teste try_value com parsing inválido
    auto invalid_result = dotenv::try_value<int>("OPTIONAL_INVALID");
    EXPECT_FALSE(invalid_result.has_value());

    // Teste try_value com chave inexistente
    auto missing_result = dotenv::try_value<int>("NONEXISTENT_KEY");
    EXPECT_FALSE(missing_result.has_value());

    // Teste try_value para strings
    auto string_result = dotenv::try_value("OPTIONAL_INT");
    ASSERT_TRUE(string_result.has_value());
    EXPECT_EQ(string_result.value(), "42");

    // Teste try_value com valor vazio (deve retornar valor vazio, não nullopt)
    auto empty_result = dotenv::try_value("OPTIONAL_EMPTY");
    ASSERT_TRUE(empty_result.has_value());
    EXPECT_EQ(empty_result.value(), "");

    // Teste try_value com chave inexistente
    auto missing_string = dotenv::try_value("NONEXISTENT_KEY");
    EXPECT_FALSE(missing_string.has_value());
}

TEST_F(DotenvTest, CrossPlatformConsistency) {
    // Limpar variável que pode existir de outros testes
    test_environment::unset("REPLACE_TEST");
    test_environment::unset("NEW_REPLACE_TEST");

    // Testar semântica consistente de replace entre POSIX e Windows

    // Definir uma variável inicial
    dotenv::set("REPLACE_TEST", "initial_value");
    EXPECT_EQ(dotenv::value("REPLACE_TEST"), "initial_value");

    // Tentar substituir com replace=true (deve sobrescrever)
    dotenv::set("REPLACE_TEST", "replaced_value", dotenv::overwrite::replace);
    EXPECT_EQ(dotenv::value("REPLACE_TEST"), "replaced_value");

    // Tentar definir com replace=false (não deve sobrescrever)
    dotenv::set("REPLACE_TEST", "should_not_replace",
                dotenv::overwrite::preserve);
    EXPECT_EQ(dotenv::value("REPLACE_TEST"), "replaced_value");

    // Testar com chave nova e replace=false (deve definir)
    dotenv::set("NEW_REPLACE_TEST", "new_value", dotenv::overwrite::preserve);
    EXPECT_EQ(dotenv::value("NEW_REPLACE_TEST"), "new_value");
}

TEST_F(DotenvTest, UnsetOperation) {
    // Definir uma variável
    dotenv::set("UNSET_TEST", "test_value");
    EXPECT_TRUE(dotenv::contains("UNSET_TEST"));
    EXPECT_EQ(dotenv::value("UNSET_TEST"), "test_value");

    // Remover a variável
    dotenv::unset("UNSET_TEST");
    EXPECT_FALSE(dotenv::contains("UNSET_TEST"));

    // Verificar que retorna valor padrão após unset
    EXPECT_EQ(dotenv::value("UNSET_TEST", "default"), "default");
}

TEST_F(DotenvTest, BorrowedValuesSurviveMutationOnAnotherThread) {
    const auto key = test_prefix + "INT";
    const std::string original(256, 'a');
    dotenv::set(key, original, dotenv::overwrite::replace);
    const auto view = dotenv::get(key);
    const auto *pointer = dotenv_get(key.c_str(), nullptr);

    std::thread writer([&] {
        dotenv::set(key, "new", dotenv::overwrite::replace);
    });
    writer.join();

    EXPECT_EQ(view, original);
    EXPECT_STREQ(pointer, original.c_str());

    char buffer[4] = {};
    EXPECT_EQ(dotenv_get_buffer(key.c_str(), buffer, sizeof(buffer)),
              DOTENV_SUCCESS);
    EXPECT_STREQ(buffer, "new");
    EXPECT_EQ(dotenv_get_buffer(key.c_str(), buffer, 3),
              DOTENV_ERROR_BUFFER_TOO_SMALL);
}

TEST_F(DotenvTest, TypedGettersValidateTheWholeValue) {
    const auto key = test_prefix + "INT";
    const auto replace = [&](std::string_view value) {
        dotenv::set(key, value, dotenv::overwrite::replace);
    };

    replace("+42");
    EXPECT_EQ(dotenv::value_required<int>(key), 42);
    EXPECT_EQ(dotenv_get_int(key.c_str(), -1), 42);
    replace("42private");
    EXPECT_EQ(dotenv_get_int(key.c_str(), -1), -1);
    EXPECT_FALSE(dotenv::try_value<int>(key));
    try {
        (void)dotenv::value_required<int>(key);
        ADD_FAILURE() << "Expected an invalid value error";
    } catch (const std::invalid_argument &error) {
        EXPECT_EQ(std::string_view(error.what()).find("42private"),
                  std::string_view::npos);
    }

    replace("999999999999999999999999999999");
    EXPECT_EQ(dotenv_get_long(key.c_str(), -1), -1);
    EXPECT_THROW((void)dotenv::value_required<int>(key), std::out_of_range);

    replace("1.25");
    EXPECT_EQ(dotenv::value_or<double>(key, -1.0), 1.25);
    EXPECT_EQ(dotenv_get_double(key.c_str(), -1.0), 1.25);
    for (const auto invalid : {"1,25", "1.25tail", "1e9999", "1e-9999", "inf"}) {
        replace(invalid);
        EXPECT_EQ(dotenv_get_double(key.c_str(), -1.0), -1.0);
        EXPECT_FALSE(dotenv::try_value<double>(key));
    }

    replace("YeS");
    EXPECT_TRUE(dotenv::value_or<bool>(key, false));
    EXPECT_EQ(dotenv_get_bool(key.c_str(), -1), 1);
    replace("oFf");
    EXPECT_FALSE(dotenv::value_or<bool>(key, true));
    EXPECT_EQ(dotenv_get_bool(key.c_str(), -1), 0);

    replace("");
    ASSERT_TRUE(dotenv::try_value(key));
    EXPECT_TRUE(dotenv::try_value(key)->empty());
    EXPECT_EQ(dotenv_get_bool(key.c_str(), -1), -1);
#if DOTENV_HAS_STD_EXPECTED
    ASSERT_FALSE(dotenv::value_expected<bool>(key));
    EXPECT_EQ(dotenv::value_expected<bool>(key).error(),
              dotenv::dotenv_error::invalid_format);
#endif
    dotenv::unset(key);
    EXPECT_FALSE(dotenv::try_value(key));
#if DOTENV_HAS_STD_EXPECTED
    ASSERT_FALSE(dotenv::value_expected<bool>(key));
    EXPECT_EQ(dotenv::value_expected<bool>(key).error(),
              dotenv::dotenv_error::key_not_found);
#endif
}

TEST_F(DotenvTest, EnumerationCallbackCanUpdateStoredValues) {
    const auto key = test_prefix + "INT";
    const auto callback = [](const char *name, const char *value, void *data) {
        if (name != *static_cast<const std::string *>(data)) {
            return 0;
        }
        EXPECT_EQ(dotenv_set(name, "updated", 1), DOTENV_SUCCESS);
        EXPECT_STREQ(value, "123");
        EXPECT_EQ(dotenv::value(name), "updated");
        return 0;
    };

    auto target = key;
    EXPECT_GT(dotenv_enumerate(callback, &target), 0);
    EXPECT_EQ(dotenv::value(key), "updated");
    EXPECT_EQ(dotenv_enumerate(
                  [](const char *, const char *, void *) { return 1; }, nullptr),
              0);
}

TEST_F(DotenvTest, ProcessLoadPreservesExistingValuesAndOnlyAppliesFileKeys) {
    const auto existing = test_prefix + "INT";
    const auto staged = test_prefix + "FLOAT";
    const auto new_key = test_prefix + "INVALID";
    dotenv::unset(new_key);
    ASSERT_EQ(test_environment::set(existing.c_str(), ""), 0);
    {
        std::ofstream file(test_env_file);
        file << existing << "=from-file\n";
        file << new_key << "=first\n" << new_key << "=last\n";
    }

    auto [error, count] = dotenv::load_legacy(
        test_env_file.string(),
        {.overwrite_policy = dotenv::overwrite::preserve});
    ASSERT_EQ(error, dotenv::dotenv_error::success);
    EXPECT_EQ(count, 3);
    EXPECT_EQ(dotenv::try_value(existing), std::optional<std::string>(""));
    EXPECT_STREQ(dotenv_get(existing.c_str(), "missing"), "");
    EXPECT_EQ(test_environment::get(existing.c_str()), "");
    EXPECT_EQ(dotenv::value(new_key), "last");
    EXPECT_EQ(test_environment::get(new_key.c_str()), "last");
    EXPECT_EQ(test_environment::get(staged.c_str()), std::nullopt);

    ASSERT_EQ(test_environment::set(new_key.c_str(), "external"), 0);
    EXPECT_EQ(dotenv::value(new_key), "external");
    EXPECT_EQ(dotenv::get(new_key), "external");

    EXPECT_EQ(dotenv_clear(1), DOTENV_SUCCESS);
    EXPECT_EQ(test_environment::get(existing.c_str()), "");
    EXPECT_EQ(test_environment::get(new_key.c_str()), "external");
    EXPECT_EQ(test_environment::unset(existing.c_str()), 0);
    EXPECT_EQ(test_environment::unset(new_key.c_str()), 0);
}

TEST_F(DotenvTest, ReplaceUpdatesTheProcessAndClearRemovesAppliedValues) {
    const auto key = test_prefix + "INT";
    ASSERT_EQ(test_environment::set(key.c_str(), "original"), 0);
    {
        std::ofstream file(test_env_file);
        file << key << "=replacement\n";
    }

    ASSERT_EQ(dotenv::load_legacy(test_env_file.string()).first,
              dotenv::dotenv_error::success);
    EXPECT_EQ(dotenv::value(key), "replacement");
    EXPECT_EQ(test_environment::get(key.c_str()), "replacement");
    EXPECT_EQ(dotenv_clear(1), DOTENV_SUCCESS);
    EXPECT_EQ(test_environment::get(key.c_str()), std::nullopt);
    EXPECT_FALSE(dotenv::contains(key));
}

TEST_F(DotenvTest, IsolatedParsingAndDiscovery) {
    const auto key = test_prefix + "INT";
    const auto new_key = test_prefix + "FILE_ONLY";
    const auto dir = test_dir / "config dir";
    const auto child = dir / "app" / "nested";
    const auto file_path = dir / ".env";
    std::filesystem::create_directories(child);

    const std::string text = "\xEF\xBB\xBF" + key + "=file\r\n" +
                             new_key + "=present";
    {
        std::ofstream file(file_path, std::ios::binary);
        file << text;
    }

    EXPECT_EQ(dotenv::find_dotenv(child), file_path);
    EXPECT_TRUE(dotenv::find_dotenv(child, "missing.env").empty());
    const auto parsed = dotenv::parse_values(text);
    EXPECT_EQ(parsed.at(key), "file");
    EXPECT_EQ(parsed.at(new_key), "present");
    EXPECT_EQ(dotenv::dotenv_values(file_path), parsed);
    EXPECT_EQ(dotenv::value(key), "123");
    EXPECT_FALSE(dotenv::contains(new_key));
    EXPECT_EQ(test_environment::get(key.c_str()), std::nullopt);

    EXPECT_FALSE(dotenv::load_dotenv(dir / "missing.env"));
    ASSERT_EQ(test_environment::set(key.c_str(), "existing"), 0);
    ASSERT_TRUE(dotenv::load_dotenv(file_path));
    EXPECT_EQ(dotenv::value(key), "existing");
    EXPECT_EQ(test_environment::get(new_key.c_str()), "present");
    ASSERT_TRUE(dotenv::load_dotenv(file_path, true));
    EXPECT_EQ(test_environment::get(key.c_str()), "file");
    EXPECT_EQ(dotenv_clear(1), DOTENV_SUCCESS);
}

TEST_F(DotenvTest, PythonDotenvSyntaxFixture) {
    const auto fixture = std::filesystem::path(__FILE__).parent_path() /
                         "fixtures" / "python-dotenv.env";
    std::ifstream input(fixture, std::ios::binary);
    ASSERT_TRUE(input);
    std::ostringstream text;
    text << input.rdbuf();
    const auto parsed = dotenv::parse_values(text.str());
    const dotenv::configuration expected{
        {"BASE", "omega"},
        {"HASH", "alpha#kept"},
        {"QUOTED_KEY", "it's \\ fine"},
        {"DOUBLE", "tab\tnewline\nquote\" backslash\\ unknown\\q"},
        {"MULTILINE", "first\nsecond"},
        {"EMPTY", ""},
        {"BARE", std::nullopt},
        {"FALLBACK", "fallback"},
        {"EMPTY_REF", ""},
        {"BARE_REF", ""},
        {"UNSET_REF", ""},
        {"BARE_DOLLAR", "$BASE"},
        {"EXPANDED", "alpha/suffix"},
        {"AFTER", "omega"},
        {"SHELL", "$(do-not-run)"},
    };
    EXPECT_EQ(parsed, expected);
}

TEST_F(DotenvTest, ExpansionUsesTheRequestedPrecedence) {
    const auto source = test_prefix + "INT";
    const auto derived = test_prefix + "FLOAT";
    const auto bare = test_prefix + "BARE";
    ASSERT_EQ(test_environment::set(source.c_str(), ""), 0);
    {
        std::ofstream file(test_env_file);
        file << source << "=file\n"
             << derived << "=${" << source << ":-fallback}\n"
             << bare << '\n';
    }

    const auto isolated = dotenv::dotenv_values(test_env_file);
    EXPECT_EQ(isolated.at(derived), "file");
    EXPECT_EQ(isolated.at(bare), std::nullopt);
    EXPECT_EQ(dotenv::value(derived), "456.78");

    dotenv::unset(derived);
    ASSERT_TRUE(dotenv::load_dotenv(test_env_file));
    EXPECT_EQ(dotenv::try_value(derived), std::optional<std::string>(""));
    EXPECT_FALSE(dotenv::contains(bare));
    ASSERT_TRUE(dotenv::load_dotenv(test_env_file, true));
    EXPECT_EQ(dotenv::value(derived), "file");
    EXPECT_EQ(dotenv_clear(1), DOTENV_SUCCESS);
}

TEST_F(DotenvTest, LimitsAndStatisticsApplyToTheCExtendedLoader) {
    constexpr auto text =
        "# header\r\n"
        "OKAY=ab\r\n"
        "KEY=ab\r\n"
        "KEY=\xC3\xA9\r\n"
        "KEY=abcde\r\n"
        "BAD KEY=abc\r\n"
        "BARE\r\n"
        "ML=\"x\r\ny\"\r\n"
        "TOO_LONG_LINE=1\r\n"
        "X=${KEY}-xx";
    {
        std::ofstream file(test_env_file, std::ios::binary);
        file << text;
    }
    dotenv_load_options_t options{};
    dotenv_get_default_options(&options);
    options.apply_to_system = 0;
    options.max_line_length = 12;
    options.max_key_length = 3;
    options.max_value_length = 4;
    dotenv_load_stats_t stats{};
    ASSERT_EQ(dotenv_load_ex(test_env_file.string().c_str(), &options, &stats),
              DOTENV_SUCCESS);
    EXPECT_EQ(stats.lines_processed, 11);
    EXPECT_EQ(stats.variables_loaded, 3);
    EXPECT_EQ(stats.variables_skipped, 1);
    EXPECT_EQ(stats.variables_rejected, 6);
    EXPECT_EQ(dotenv::value("KEY"), "\xC3\xA9");
    EXPECT_EQ(dotenv::value("ML"), "x\ny");
    EXPECT_FALSE(dotenv::contains("X"));
    EXPECT_EQ(dotenv_clear(0), DOTENV_SUCCESS);
}

TEST_F(DotenvTest, SerializedValuesRoundTripWithoutInterpolation) {
    const auto key = test_prefix + "INT";
    const std::string value = "  \"quoted\" 'single' # comment\\\n\t\r"
                              "${UNDEFINED:-expanded} and \\${LITERAL} ";
    dotenv::set(key, value, dotenv::overwrite::replace);
    dotenv::save_to_file(test_env_file.string());
    const auto snapshot = dotenv::dotenv_values(test_env_file);
    EXPECT_EQ(snapshot.at(key), value);
}

TEST_F(DotenvTest, UnicodePathsAndKeysAndExpansionLimits) {
    const auto path = test_dir / std::filesystem::path(u8"configuração local.env");
    {
        std::ofstream file(path, std::ios::binary);
        file << "chave-\xC3\xA9=valor\n"
             << "BAD\xC0\xA1=invalid\n"
             << "A=123456789\n"
             << "B=${A}x\n";
    }
    const auto parsed = dotenv::dotenv_values(path, {.max_value_length = 9});
    EXPECT_EQ(parsed.at("chave-\xC3\xA9"), "valor");
    EXPECT_FALSE(parsed.contains("BAD\xC0\xA1"));
    EXPECT_EQ(parsed.at("A"), "123456789");
    EXPECT_FALSE(parsed.contains("B"));
    EXPECT_TRUE(dotenv::parse_values("").empty());
    EXPECT_TRUE(dotenv::parse_values("\xEF\xBB\xBF").empty());
}

TEST_F(DotenvTest, OversizedMultilineBindingDoesNotExposeInteriorAssignments) {
    const auto parsed = dotenv::parse_values(
        "OVERLONG=\"start\nIN=interior\nend\"\nOK=yes\n",
        {.max_line_length = 12, .max_key_length = 2});
    EXPECT_FALSE(parsed.contains("OVERLONG"));
    EXPECT_FALSE(parsed.contains("IN"));
    EXPECT_EQ(parsed.at("OK"), "yes");
}
