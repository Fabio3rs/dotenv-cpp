#include "dotenv.h"
#include "dotenv.hpp"
#include <benchmark/benchmark.h>
#include <filesystem>
#include <array>
#include <iterator>
#include <fstream>
#include <string>
#include <vector>

// Benchmark para operações de arquivo
class FileBenchmarkFixture : public benchmark::Fixture {
  public:
    void SetUp([[maybe_unused]] const ::benchmark::State &state) override {
        // Criar arquivos de teste de vários tamanhos
        test_files.clear();

        // Arquivo pequeno (10 variáveis)
        create_test_file("small_test.env", 10);
        test_files.emplace_back("small_test.env");

        // Arquivo médio (100 variáveis)
        create_test_file("medium_test.env", 100);
        test_files.emplace_back("medium_test.env");

        // Arquivo grande (1000 variáveis)
        create_test_file("large_test.env", 1000);
        test_files.emplace_back("large_test.env");
    }

    void TearDown([[maybe_unused]] const ::benchmark::State &state) override {
        // Limpar arquivos de teste
        for (const auto &file : test_files) {
            std::filesystem::remove(file);
        }
    }

  private:
    static void create_test_file(const std::string &filename, int num_vars) {
        std::ofstream file(filename);
        for (int i = 0; i < num_vars; ++i) {
            file << "TEST_VAR_" << i << "=value_" << i
                 << "_with_some_longer_content_"
                    "abcdefghijklmnopqrstuvwxyz0123456789\n";
            if (i % 10 == 0) {
                file << "# Comentário para testar parsing\n";
            }
            if (i % 20 == 0) {
                file << "QUOTED_VAR_" << i << "=\"quoted value with spaces "
                     << i << "\"\n";
            }
        }
    }

  protected:
    std::vector<std::string> test_files;
};

// Benchmark: dotenv::load() com arquivos de diferentes tamanhos
BENCHMARK_DEFINE_F(FileBenchmarkFixture, LoadSmallFile)
(benchmark::State &state) {
    for (auto _ : state) {
        bool result = dotenv::load("small_test.env", 1, false) != 0;
        benchmark::DoNotOptimize(result);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, LoadSmallFile)
    ->Unit(benchmark::kMicrosecond);

BENCHMARK_DEFINE_F(FileBenchmarkFixture, LoadMediumFile)
(benchmark::State &state) {
    for (auto _ : state) {
        bool result = dotenv::load("medium_test.env", 1, false) != 0;
        benchmark::DoNotOptimize(result);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, LoadMediumFile)
    ->Unit(benchmark::kMicrosecond);

BENCHMARK_DEFINE_F(FileBenchmarkFixture, LoadLargeFile)
(benchmark::State &state) {
    for (auto _ : state) {
        bool result = dotenv::load("large_test.env", 1, false) != 0;
        benchmark::DoNotOptimize(result);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, LoadLargeFile)
    ->Unit(benchmark::kMicrosecond);

// Benchmark: load + get sequence (simulando uso real)
BENCHMARK_DEFINE_F(FileBenchmarkFixture, LoadThenGet)(benchmark::State &state) {
    for (auto _ : state) {
        // Load file
        bool loaded = dotenv::load("medium_test.env", 1, false) != 0;
        benchmark::DoNotOptimize(loaded);

        // Get some values
        for (int i = 0; i < 10; ++i) {
            auto result = dotenv::get("TEST_VAR_" + std::to_string(i * 10));
            benchmark::DoNotOptimize(result);
        }
    }
    state.SetItemsProcessed(state.iterations() * 11); // 1 load + 10 gets
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, LoadThenGet)
    ->Unit(benchmark::kMicrosecond);

BENCHMARK_DEFINE_F(FileBenchmarkFixture, ParseMemory)(benchmark::State &state) {
    std::ifstream input(test_files.at(static_cast<std::size_t>(state.range(0))),
                        std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(input), {}};
    for (auto _ : state) {
        const auto config = dotenv::parse_values(text);
        benchmark::DoNotOptimize(config.size());
    }
    state.SetBytesProcessed(state.iterations() * static_cast<int64_t>(text.size()));
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, ParseMemory)
    ->Arg(0)->Arg(1)->Arg(2)->Unit(benchmark::kMicrosecond);

BENCHMARK_DEFINE_F(FileBenchmarkFixture, ReadFile)(benchmark::State &state) {
    const auto &path = test_files.at(static_cast<std::size_t>(state.range(0)));
    for (auto _ : state) {
        std::ifstream input(path, std::ios::binary);
        std::array<char, 8192> buffer;
        do {
            input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            benchmark::DoNotOptimize(buffer.data());
        } while (input);
    }
    state.SetBytesProcessed(
        state.iterations() * static_cast<int64_t>(std::filesystem::file_size(path)));
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, ReadFile)
    ->Arg(0)->Arg(1)->Arg(2)->Unit(benchmark::kMicrosecond);

BENCHMARK_DEFINE_F(FileBenchmarkFixture, ApplyProcessEnvironment)
(benchmark::State &state) {
    dotenv_clear(0);
    const auto &path = test_files.at(static_cast<std::size_t>(state.range(0)));
    const auto [error, count] = dotenv::load_legacy(
        path, {.apply_to_process = dotenv::process_env_apply::no});
    if (error != dotenv::dotenv_error::success) {
        state.SkipWithError("Cannot stage benchmark configuration");
        return;
    }
    for (auto _ : state) {
        dotenv::apply_internal_to_process_env();
    }
    state.SetItemsProcessed(state.iterations() * count);
    dotenv_clear(1);
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, ApplyProcessEnvironment)
    ->Arg(0)->Arg(1)->Arg(2)->Unit(benchmark::kMicrosecond);

#ifdef DOTENV_SIMD_ENABLED
BENCHMARK_DEFINE_F(FileBenchmarkFixture, MappedReadAndParse)
(benchmark::State &state) {
    const auto &path = test_files.at(static_cast<std::size_t>(state.range(0)));
    for (auto _ : state) {
        const auto config = dotenv::simd::load_simd_mmap(path);
        if (!config) {
            state.SkipWithError("Cannot map benchmark input");
            return;
        }
        benchmark::DoNotOptimize(config->size());
    }
    state.SetBytesProcessed(
        state.iterations() * static_cast<int64_t>(std::filesystem::file_size(path)));
}
BENCHMARK_REGISTER_F(FileBenchmarkFixture, MappedReadAndParse)
    ->Arg(0)->Arg(1)->Arg(2)->Unit(benchmark::kMicrosecond);
#endif
