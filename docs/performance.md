# Performance measurements

The existing file-operation benchmarks compare the build-recovery baseline
(`5d18fb9`) with the current parser. Both libraries were built in Release
with Clang 23.1.2 and SIMD disabled. The benchmark driver used Google Benchmark
1.8.3 on Linux x86-64 (Ryzen 9 5900X). Runs were pinned to one logical CPU.
The table reports median CPU time over five repetitions on warm local files.
The fixtures have 10, 100, and 1,000 primary assignments, with comments and a
small number of additional quoted assignments. These tests load into the
internal store without writing to the process environment.

| Existing benchmark | Baseline | Current |
| --- | ---: | ---: |
| Load small file, about 0.9 KB | 5.06 µs | 5.33 µs |
| Load medium file, about 8.8 KB | 14.6 µs | 14.2 µs |
| Load large file, about 90 KB | 123 µs | 178 µs |
| Load medium file and read ten values | 16.6 µs | 14.6 µs |

The large fixture takes about 55 µs longer. The baseline parsed lines directly
into global storage. The current parser validates syntax and limits before
applying the ordered bindings, and supports multiline records and expansion.
For literal internal-only replacements it reuses the input buffer and stored
string capacity. The benchmark showed a larger regression before these changes.

The current benchmark suite also measures the phases individually. These
figures come from a separate run with the experimental utilities enabled.

| Phase | Small | Medium | Large |
| --- | ---: | ---: | ---: |
| Read into a buffer, no parsing | 3.95 µs | 4.72 µs | 13.1 µs |
| Parse and materialize owned values from memory | 0.87 µs | 9.50 µs | 134 µs |
| Apply already staged values to the process | 3.64 µs | 51.3 µs | 2,235 µs |
| Map and parse through the legacy utility | 9.65 µs | 22.5 µs | 195 µs |

Applying values measures writes to an already-populated environment in the
benchmark process. The baseline has no standalone memory parser to compare
against. The phase measurements use different entry points and do not add
up to the end-to-end load benchmark.

AVX2 improved delimiter counting in isolation on this CPU. The mapped utility
did not demonstrate an end-to-end win on these fixtures. The parser has no
automatic size threshold, and the experimental SIMD utilities are off by
default. When enabled, AVX2 instructions are isolated to a function called
after a runtime check. The scalar path passed on a QEMU Nehalem CPU with
AVX2 disabled.

## Reproduce

```sh
./run_benchmarks.sh --benchmark_filter='FileBenchmarkFixture/Load' \
  --benchmark_min_time=0.15s --benchmark_repetitions=5 \
  --benchmark_report_aggregates_only=true
DOTENV_ENABLE_SIMD=ON ./run_benchmarks.sh \
  --benchmark_filter='FileBenchmarkFixture|CountDispatched|CountScalar' \
  --benchmark_min_time=0.12s --benchmark_repetitions=5
```

The runner creates fixtures in a disposable working directory. The CMake
benchmark build uses an installed Google Benchmark when available, or its
pinned FetchContent checkout. The library itself has no Google Benchmark
dependency.
