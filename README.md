# dotenv-cpp

dotenv-cpp is a small library for configuring C and C++ applications from
`.env` files, inspired by [python-dotenv](https://github.com/theskumar/python-dotenv).
Its C++20 API supports owned, typed values and optional C++ named modules.
The C API and the conventional C++ library have no required third-party
library dependencies.

## Quick start

Create a `.env` file:

```dotenv
APP_NAME=MyApplication
PORT=8080
DEBUG=true
```

```cpp
#include <dotenv.hpp>
#include <iostream>

int main() {
    dotenv::load_dotenv();
    std::cout << dotenv::value_or<int>("PORT", 8080) << '\n';
}
```

Run the program from the directory containing `.env` or one of its
subdirectories. Pass a path to `load_dotenv("config.env")` to load a specific
file. A missing file returns `false`, so the application can use configuration
supplied by its process environment.

## User-local installation (Linux, no root required)

Use `~/.local` for a user-owned install of dotenv-cpp and, for scripts, the
[cxx_execute launcher](https://github.com/Fabio3rs/cxx_execute). Add this
snippet to `~/.bashrc` or adapt it to your shell. It preserves existing
entries and adds each missing directory once.

```bash
_dotenv_prepend_path() {
    local name=$1 entry=$2 current
    current=${!name-}
    case ":$current:" in
        *":$entry:"*) export "$name" ;;
        *) export "$name=$entry${current:+:$current}" ;;
    esac
}
_dotenv_prepend_path PATH "$HOME/.local/bin"
_dotenv_prepend_path CMAKE_PREFIX_PATH "$HOME/.local"
_dotenv_prepend_path PKG_CONFIG_PATH "$HOME/.local/share/pkgconfig"
_dotenv_prepend_path PKG_CONFIG_PATH "$HOME/.local/lib/pkgconfig"
unset -f _dotenv_prepend_path
```

- `PATH` finds executables such as `cxx_execute`.
- `CMAKE_PREFIX_PATH` lets CMake find installed packages.
- `PKG_CONFIG_PATH` lets pkg-config and cxx_execute find library flags and
  module metadata while retaining the standard search directories.

### Choose the toolchain

| Use | Requirements |
| --- | --- |
| C or C++ headers | A C and a C++20 compiler to build dotenv, and CMake 3.18+. A C application can use its C compiler with the matching C++ runtime. C++ consumers use C++20 or newer. |
| `import dotenv;` | A C++20 module-capable compiler with dependency scanning. Use Ninja and CMake 3.28.4+ for installed CMake module consumers. With Clang, install the matching `clang-scan-deps`. |
| `import std;` in the script below | C++23, Clang and its matching scanner, libc++ with `std.cppm`, its module manifest and `std::println`, and a cxx_execute build with standard-library and pkg-config module discovery. |

Build dotenv and its consumers with compatible compilers, standard libraries
and ABI settings. For the Clang/libc++ setup use libc++ on both sides and
ensure the matching runtime is available to the executable. Keep BMI
compiler versions, language modes and compilation options consistent.
[LLVMUP](https://github.com/Fabio3rs/llvmup) can provision and select the
toolchain. Any equivalent toolchain works.

### Build and install

The reference setup is Linux x86-64, Clang 23.1.2, libc++, Ninja and a static
dotenv build with modules enabled. Run from the dotenv-cpp checkout.

```bash
cmake -S . -B build/local -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$HOME/.local" \
    -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_CXX_COMPILER="$(command -v clang++)" \
    -DCMAKE_CXX_FLAGS="-stdlib=libc++" \
    -DDOTENV_BUILD_MODULES=ON

cmake --build build/local --parallel
cmake --install build/local
```

Use a fresh build directory when switching compiler, standard library or
library variant.

- **Headers only** — Set `-DDOTENV_BUILD_MODULES=OFF` (the default).
- **Shared library** — Set `-DDOTENV_BUILD_SHARED=ON`. Ensure the
  executable can load the library from the local prefix, for example with an
  application-specific runtime search path. Avoid mixing static and shared
  builds in the same prefix.
- **System compiler and standard library** — Omit the two
  `CMAKE_CXX_*` overrides and configure a fresh build with the desired
  `CC` and `CXX` on your system. Use the matching defaults in consumers.
- **Custom prefix** — Set `CMAKE_INSTALL_PREFIX` to your chosen directory and
  update `CMAKE_PREFIX_PATH` and the pkg-config directories accordingly.
  With GNUInstallDirs, use the actual directory containing `dotenv.pc`
  if it is under `lib64` or a multiarch directory. Relative install
  directories allow moving the installed tree as a unit.
- **CPack archives** — Build with `cmake --workflow --preset package` or
  `package-modules` (CMake 3.25+ for workflows, with the module toolchain
  requirements above). Extract the Linux TGZ into a user-owned
  prefix, for example `tar -xzf "$archive" --strip-components=1 -C "$HOME/.local"`
  after creating the destination. Set `archive` to the generated TGZ.
  On Linux with `dpkg-deb`, CPack also produces `libdotenv-dev`. For
  rootless DEB extraction, run `dpkg-deb -x "$deb" "$staging"` for each
  package, including the versioned runtime for a shared build. Use the
  staged install prefix containing `include` and `lib` (often
  `"$staging/usr"`) in your discovery paths. Extraction leaves the system
  package database untouched.

The repository includes a Conan 2 recipe and a Conan 1 recipe named
`conanfile_legacy.py`. Use C++20 or newer in your Conan profile. Set the
dotenv `shared` option to choose the shared variant.

### Verify the installation

```bash
pkg-config --modversion dotenv
pkg-config --variable=prefix dotenv
pkg-config --variable=pcfiledir dotenv
pkg-config --cflags --libs dotenv
pkg-config --static --libs dotenv
pkg-config --print-variables dotenv
```

For module builds, check the [module metadata variables](docs/modules.md#toolchains-and-installed-module-metadata)
and the launcher's resolution.

```bash
cxx_execute modules paths
cxx_execute modules capabilities
cxx_execute modules find dotenv
```

The reference dotenv 2.0.0 static install places headers in
`include/dotenv/`, `libdotenv.a`, `libdotenv-modules.a` and
`dotenv.modules.json` in `lib/`, the CMake package in `lib/cmake/dotenv/`,
and `dotenv.pc` in `lib/pkgconfig/`. The interface lives at
`share/dotenv/modules/dotenv.cppm` and documentation at `share/doc/dotenv/`.
The maintainer's discovery output identified the interface under this prefix,
`from: pkg-config dotenv`, with the installed header directory and
`-ldotenv`. Run the script below to verify compilation, linking and execution.

## CMake

```cmake
find_package(dotenv CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE dotenv::dotenv)
```

The shell's `CMAKE_PREFIX_PATH` covers the local install. For a custom
installation, pass `-DCMAKE_PREFIX_PATH=/path/to/install` when configuring
your application. The same target works with `add_subdirectory()` (including
Git submodules) and CMake's `FetchContent`. Conventional build and
package discovery work with CMake 3.18 or newer.

## pkg-config

```sh
pkg-config --modversion dotenv
c++ -std=c++20 main.cpp $(pkg-config --cflags --libs dotenv) -o my_app
```

If necessary, add the installation's `lib/pkgconfig` directory to
`PKG_CONFIG_PATH`. Some systems place it under a multiarch library directory.
A C compiler linking the static library needs the C++ runtime flags supplied
by `pkg-config --static --libs dotenv`.

## C++ modules

```cpp
#include <iostream>
import dotenv;

int main() {
    dotenv::load_dotenv();
    std::cout << dotenv::value_or<int>("PORT", 8080) << '\n';
}
```

```cmake
find_package(dotenv CONFIG REQUIRED COMPONENTS modules)
target_link_libraries(my_app PRIVATE dotenv::modules)
```

Installed consumption uses CMake 3.28.4 or newer, Ninja
and a module-capable compiler. Details for manual compilation, toolchains
and the module discovery manifest are in [Named modules](docs/modules.md).

## cxx_execute

For the reference Clang/libc++ setup, put this shared `.cxx.conf` beside
your scripts.

```toml
compiler = "clang++"
standard = "c++23"

modules = true
auto_link = true

cxxflags = ["-stdlib=libc++"]
ldflags = ["-stdlib=libc++"]
```

The libc++ flags select the standard library used for this build of dotenv.
With a different compatible toolchain, adjust the compiler and flags. Use
`standard = "c++20"` for a script that imports only the dotenv module and
uses standard headers.

Create `.env` in the directory from which you will run the app.

```dotenv
APP_NAME=My C++ application
PORT=4242
DEBUG=true
```

Save as `app.cpp`.

```cpp
#!/usr/bin/env -S cxx_execute

import std;
import dotenv;

int main() {
    dotenv::load_dotenv();

    const auto name = dotenv::value_or("APP_NAME", "Application");
    const auto port = dotenv::value_or<int>("PORT", 8080);
    const auto debug = dotenv::value_or<bool>("DEBUG", false);

    std::println("Application: {}", name);
    std::println("Port: {}", port);
    std::println("Debug: {}", debug);
}
```

```bash
chmod +x app.cpp
./app.cpp
```

With `APP_NAME`, `PORT` and `DEBUG` unset in the calling environment, the
output is:

```text
Application: My C++ application
Port: 4242
Debug: true
```

cxx_execute discovers and compiles the interface through pkg-config and
links the conventional dotenv library. The
[scripting examples](examples/cxx_execute/README.md) cover headers, isolated
reads, C++20 modules, CppRequests, and explicit discovery for diagnosis or
older executors.

## Typed configuration

```cpp
const int port = dotenv::value_or<int>("PORT", 8080);
const bool debug = dotenv::value_or<bool>("DEBUG", false);
const auto app_name = dotenv::try_value("APP_NAME");
const int required_port = dotenv::value_required<int>("PORT");
```

`try_value` returns an optional owned value. `value_or` also handles invalid
typed values by returning the fallback. `value_required` throws on missing or
invalid input. The C++23 headers additionally offer `value_expected` when
the compiler and standard library provide `std::expected`.

For isolated reads, use `dotenv::dotenv_values("config.env")`. It returns an
owned map and leaves the process environment and library store untouched.
`dotenv::parse_values(text)` parses text and resolves references without
consulting the process.

## Environment precedence

`load_dotenv()` preserves existing process variables, including variables with
empty values. To replace them explicitly, call
`dotenv::load_dotenv("config.env", true)`. For discovery from a different
directory, pass it to `dotenv::find_dotenv(start)`. The library synchronizes
its own environment operations. Coordinate external environment writes
with readers at the application level.

## Supported syntax

Files can contain `export`, comments, empty values, quoted and multiline
values, UTF-8, and LF or CRLF line endings. Use `${NAME}` or
`${NAME:-default}` for interpolation. See
[syntax and precedence](docs/dotenv-syntax.md) for quoting, declarations
without assignments, limits and differences from python-dotenv.

## C API

```c
#include <dotenv.h>
#include <stdio.h>

int main(void) {
    if (dotenv_load(".env", 0, 1) < 0) {
        return 1;
    }
    printf("%d\n", dotenv_get_int("PORT", 8080));
}
```

```sh
cc main.c $(pkg-config --cflags --static --libs dotenv) -o my_app
```

`dotenv_get_buffer` copies a value to caller-owned storage. See the
[public C header](include/dotenv.h) for lookup, load options, statistics and
error codes.

See [implementation and compatibility](docs/design.md) for API lifetimes,
Windows environment behavior and upgrade notes.

## Development and testing

`DOTENV_ENABLE_TESTS` defaults to `OFF`. A conventional installation needs
no GoogleTest. To enable tests in the build directory configured above, use
CTest 3.26 or newer for `--no-tests=error`.

```bash
cmake -S . -B build/local -DDOTENV_ENABLE_TESTS=ON
cmake --build build/local --parallel
ctest --test-dir build/local --output-on-failure --no-tests=error
```

An installed GoogleTest must match the selected compiler, C++ standard
library and ABI. If a compatible package is unavailable, the build can
compile the commit-pinned FetchContent dependency. To use a local checkout,
pass `-DFETCHCONTENT_SOURCE_DIR_GOOGLETEST=/path/to/googletest`, ideally at
the commit pinned in [CMakeLists.txt](CMakeLists.txt). This override selects
the local sources in place of the installed package. On older CTest, use
`ctest -N` from the build directory to confirm a nonzero test count before
running `ctest --output-on-failure`.

```sh
cmake --workflow --preset dev
cmake --workflow --preset modules
```

Workflows require CMake 3.25 or newer, with the higher module requirements
listed above. Tests exercise the library and external consumers against a
relocated installation. See the
[validated configurations](docs/modules.md#validated-configurations) for the
toolchains and consumer checks exercised on Linux. Run instrumented builds separately with
`-DDOTENV_ENABLE_SANITIZERS=ON`. The optional Google Benchmark suite uses
`-DDOTENV_ENABLE_BENCHMARKS=ON`. See the [benchmark methodology and results](docs/performance.md).

## Troubleshooting

```bash
type -a cxx_execute clang++ cmake
clang++ --version
cmake --version
llvmup status --explain  # if using LLVMUP
pkg-config --variable=pc_path pkg-config
pkg-config --modversion dotenv
pkg-config --variable=cxx_module_dotenv dotenv
cxx_execute modules find dotenv
```

- **Package missing or unexpected version** — Check `PKG_CONFIG_PATH` and
  `pkg-config --variable=pcfiledir dotenv` for the selected installation.
- **Module missing** — Check `has_modules` and reinstall with
  `DOTENV_BUILD_MODULES=ON` if needed.
- **Module found but compilation fails** — Check the selected compiler,
  language mode, and matching `clang-scan-deps`. For `import std;`, check
  the libc++ interface and manifest with `cxx_execute modules capabilities`.
  Installed CMake module consumers need CMake 3.28.4+ and Ninja.
- **Link or loader failure** — Check pkg-config's flags and match libc++
  versus libstdc++ across the build and the consumer. A static dotenv can
  still use a shared C++ runtime. If the loader selects an older libc++, set
  an application-specific runtime search path for the selected toolchain.
  For an isolated test run, you can use
  `env LD_LIBRARY_PATH=/path/to/toolchain/lib/<target> ctest ...`, using the
  directory that contains the matching `libc++.so.1`. A shared dotenv also
  needs its library directory available at runtime.
  For module linking, use one interface object as described in
  [Named modules](docs/modules.md).
- **Missing or unexpected values** — `load_dotenv()` searches the working
  directory and its parents. Pass a path explicitly when needed and check
  preexisting process variables. An invalid typed value yields the fallback
  from `value_or`. Use `try_value<T>` or `value_required<T>` to handle
  invalid inputs explicitly.
- **No tests were found** — Check the build directory and reconfigure with
  `DOTENV_ENABLE_TESTS=ON` before rebuilding and running CTest.

## License

[MIT](LICENSE)
