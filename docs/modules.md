# The dotenv named module

For a rootless Linux build, follow the
[user-local installation guide](../README.md#user-local-installation-linux-no-root-required).
Build the interface with `-DDOTENV_BUILD_MODULES=ON`. It uses only C++20 and
shares its implementation with `<dotenv.hpp>`. The installed target
`dotenv::modules` links the interface object and `dotenv::dotenv`.

```cmake
cmake_minimum_required(VERSION 3.28.4)
project(app LANGUAGES CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(dotenv CONFIG REQUIRED COMPONENTS modules)
add_executable(app main.cpp)
set_property(TARGET app PROPERTY CXX_SCAN_FOR_MODULES ON)
target_link_libraries(app PRIVATE dotenv::modules)
```

```cpp
#include <iostream>
import dotenv;

int main() {
    dotenv::load_dotenv();
    std::cout << dotenv::value_or<int>("PORT", 8080) << '\n';
}
```

Include standard headers for any standard types and free functions you use
directly. The module exports dotenv declarations and the constants in
`dotenv::config`. Translation units can use either the module or
`<dotenv.hpp>` in the same program. Clang also supports including the header
before importing the module in one translation unit.

## Toolchains and installed module metadata

Building the interface requires CMake 3.28 or newer and a module-capable
compiler (GCC 14+, Clang 16+, or MSVC 19.34+). Use the matching
`clang-scan-deps` with Clang. Installed CMake module
consumption requires Ninja and CMake 3.28.4 or newer. CMake 3.28.0–3.28.3
have limitations with transitive usage requirements and multiple consumers
of imported module interfaces. Visual Studio's generator can build the
in-tree interface with installation disabled. Use Ninja to install or import
the interface with MSVC.

Keep the language standard, extension mode, compiler and standard library
consistent across a BMI and its importers. For CMake, set
`CMAKE_CXX_EXTENSIONS` before `find_package`. The optional C++23
`std::expected` header adapters remain available with a suitable standard
library. For the C++23 scripting example, `import std;` also requires a
Clang/libc++ toolchain that ships `std.cppm` and its standard-library module
manifest. The dotenv module itself uses C++20.

Module builds install `dotenv.cppm`, the CMake module target and
`dotenv.modules.json`. The interface paths in the manifest are relative to the
manifest for a relative install layout. Packages provide source and metadata
so each consumer can build its own BMI. Query the package with:

```sh
pkg-config --variable=has_modules dotenv
pkg-config --variable=cxx_modules dotenv
pkg-config --variable=cxx_module_dir dotenv
pkg-config --variable=cxx_module_dotenv dotenv
pkg-config --variable=cxx_modules_manifest dotenv
```

For a user-owned prefix, put the directory containing `dotenv.pc` on
`PKG_CONFIG_PATH` and the install prefix on `CMAKE_PREFIX_PATH`. cxx_execute
uses the installed pkg-config metadata and manifest to find the module
source, interface flags and library. See the
[shared script configuration](../examples/cxx_execute/README.md) and verify
resolution with `cxx_execute modules find dotenv`.

For a manual Clang build, compile both the BMI and its interface object.
The command below shows the compiler's default standard library. For the
reference libc++ build, add `-stdlib=libc++` to each Clang invocation.

```sh
iface=$(pkg-config --variable=cxx_module_dotenv dotenv)
clang++ -std=c++20 $(pkg-config --cflags dotenv) --precompile "$iface" -o dotenv.pcm
clang++ -std=c++20 -c dotenv.pcm -o dotenv_module.o
clang++ -std=c++20 -fmodule-file=dotenv=dotenv.pcm main.cpp dotenv_module.o \
  $(pkg-config --libs dotenv) -o app
```

Link exactly one interface object. Use `dotenv::modules` through CMake or link
the manually compiled object with the conventional `libdotenv` through
`pkg-config`. The CMake archive `libdotenv-modules.a` already contains an
interface object. When cxx_execute compiles the discovered interface, link
only the conventional library supplied by pkg-config. Adding
`libdotenv-modules.a` is unnecessary and can introduce duplicate
definitions if its interface object is also pulled into the link.

The C API remains available through `<dotenv.h>`. Conventional package
consumption requires CMake 3.18 and works with or without module metadata.

## Validated configurations

These runs used dotenv 2.0.0 on Linux x86-64 with CMake 3.30.1 and Ninja,
isolated install prefixes, and the commit-pinned GoogleTest sources for
the test-enabled builds.

| Build | Results |
| --- | --- |
| Clang 23.1.2 with libc++, static, modules enabled | 43 CTest tests passed. Installed consumers exercised C and C++ through CMake and pkg-config, C++20 imports alongside header translation units, and Clang's header-before-import case. |
| GCC 14.2 with libstdc++, static, modules enabled | 43 CTest tests passed, including the relocated CMake consumer using `import dotenv;` in C++20 alongside a header translation unit. |
| GCC 13.3 with libstdc++, shared, modules disabled | 42 CTest tests passed, including relocated C and C++ consumers. A C++ header consumer also ran against the extracted CPack TGZ and the two extracted shared DEBs. |

A separate conventional GCC 13.3 build with CMake 3.18.4 passed 39 tests,
including the relocated consumers and the explicit test-count check.

The Clang CTest run used a command-scoped runtime search path for the
toolchain's libc++. The host loader initially selected an older system
libc++ and errored on an undefined symbol. cxx_execute 0.1.0 ran the C++23
app by shebang from a fresh directory after the install prefix was moved.
It resolved `dotenv` from `dotenv.pc`, linked `-ldotenv`, printed the expected
fixture values, and reported `Binary cache: HIT` on the second invocation.
The installed CMake and pkg-config metadata and the module manifest
contained no references to the build directory, source checkout or old
prefix. The CppRequests example also ran with a compatible module-enabled
CppRequests installation.
