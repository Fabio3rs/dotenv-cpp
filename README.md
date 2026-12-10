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

## Installation

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
cmake --install build --prefix "$PWD/install"
```

The default library is static. Configure with `-DDOTENV_BUILD_SHARED=ON` for
a shared library or `-DDOTENV_BUILD_MODULES=ON` to ship the named module.
Use `cmake --workflow --preset package` or `package-modules` to build
distribution archives. On Linux with `dpkg-deb`, CPack also produces
`libdotenv-dev`. The shared Debian build additionally produces a versioned
runtime package.

The repository includes a Conan 2 recipe and a Conan 1 recipe named
`conanfile_legacy.py`. Use C++20 or newer in your Conan profile. Set the
dotenv `shared` option to choose the shared variant.

## CMake

```cmake
find_package(dotenv CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE dotenv::dotenv)
```

For a custom installation, configure your application with
`-DCMAKE_PREFIX_PATH=/path/to/install`. The same target works with
`add_subdirectory()` and CMake's `FetchContent`. Conventional build and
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

Use `find_package(dotenv CONFIG REQUIRED COMPONENTS modules)` and link
`dotenv::modules`. Installed consumption uses CMake 3.28.4 or newer, Ninja
and a module-capable compiler. Details for manual compilation, toolchains
and the module discovery manifest are in [Named modules](docs/modules.md).

## cxx_execute

A script can use the same C++20 example with the following first line:

```cpp
#!/usr/bin/env -S cxx_execute --modules --auto-link
```

The tested cxx_execute 0.1.0 build locates the module using installed
pkg-config metadata. For a header script, use
`cxx_execute --package=dotenv script.cpp`. The
[scripting examples](examples/cxx_execute/README.md) include explicit module
discovery, isolated reading and a C++23 example using `import std`.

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

```sh
cmake --workflow --preset dev
cmake --workflow --preset modules
```

Workflows require CMake 3.25 or newer, with the higher module requirements
listed above. Tests exercise the library and external consumers against a
relocated installation. Run instrumented builds separately with
`-DDOTENV_ENABLE_SANITIZERS=ON`. The optional Google Benchmark suite uses
`-DDOTENV_ENABLE_BENCHMARKS=ON`. See the [benchmark methodology and results](docs/performance.md).

## License

[MIT](LICENSE)
