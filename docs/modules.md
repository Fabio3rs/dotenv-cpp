# The dotenv named module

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
compiler (GCC 14+, Clang 16+, or MSVC 19.34+). Installed CMake module
consumption requires Ninja and CMake 3.28.4 or newer. CMake 3.28.0–3.28.3
have limitations with transitive usage requirements and multiple consumers
of imported module interfaces. Visual Studio's generator can build the
in-tree interface with installation disabled. Use Ninja to install or import
the interface with MSVC.

Keep the language standard, extension mode, compiler and standard library
consistent across a BMI and its importers. For CMake, set
`CMAKE_CXX_EXTENSIONS` before `find_package`. The optional C++23
`std::expected` header adapters remain available with a suitable standard
library.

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

For a manual Clang build, compile both the BMI and its interface object:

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
interface object.

The C API remains available through `<dotenv.h>`. Conventional package
consumption requires CMake 3.18 and works with or without module metadata.
