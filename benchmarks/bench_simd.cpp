#include "dotenv.hpp"
#include <algorithm>
#include <benchmark/benchmark.h>
#include <string>

namespace {

std::string content(std::size_t size) {
    std::string input(size, 'x');
    for (std::size_t position = 31; position < size; position += 71) {
        input[position] = '\n';
    }
    return input;
}

void CountScalar(benchmark::State &state) {
    const auto input = content(static_cast<std::size_t>(state.range(0)));
    for (auto _ : state) {
        benchmark::DoNotOptimize(std::count(input.begin(), input.end(), '\n'));
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(CountScalar)->Arg(1024)->Arg(8192)->Arg(81920);

void CountDispatched(benchmark::State &state) {
    const auto input = content(static_cast<std::size_t>(state.range(0)));
    for (auto _ : state) {
        benchmark::DoNotOptimize(dotenv::simd::count_lines_avx2(input));
    }
    state.SetBytesProcessed(state.iterations() * state.range(0));
}
BENCHMARK(CountDispatched)->Arg(1024)->Arg(8192)->Arg(81920);

} // namespace
