#!/bin/sh
set -eu

source_dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
build_dir=${DOTENV_BENCHMARK_BUILD_DIR:-"$source_dir/build/benchmark"}

cmake -S "$source_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release \
    -DDOTENV_ENABLE_BENCHMARKS=ON -DDOTENV_ENABLE_TESTS=OFF \
    -DDOTENV_ENABLE_SANITIZERS=OFF -DDOTENV_ENABLE_SIMD="${DOTENV_ENABLE_SIMD:-OFF}"
cmake --build "$build_dir" --parallel
build_dir=$(cd "$build_dir" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
"$build_dir/benchmarks/dotenv_benchmarks" "$@"
