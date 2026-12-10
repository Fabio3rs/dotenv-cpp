# Running dotenv scripts with cxx_execute

With dotenv installed and discoverable by pkg-config, run these commands in
this directory. The examples use the local `config.env`.

```sh
cxx_execute --cxxflag=-std=c++20 --package=dotenv header.cpp config.env
cxx_execute --cxxflag=-std=c++20 --package=dotenv isolated.cpp config.env
```

For a package built with `DOTENV_BUILD_MODULES=ON`:

```sh
cxx_execute --cxxflag=-std=c++20 --modules --package=dotenv \
  --source="$(pkg-config --variable=cxx_module_dotenv dotenv)" module.cpp config.env
cxx_execute --cxxflag=-std=c++20 --modules --auto-link module.cpp config.env
```

The tested cxx_execute 0.1.0 build discovers third-party module interfaces
through the pkg-config variables and manifest. Earlier executor builds can
use the explicit `--source` command. The conventional header auto-link mode,
`cxx_execute --cxxflag=-std=c++20 --auto-link header.cpp config.env`, discovers
the package through dpkg ownership when `libdotenv-dev` is installed in a Debian
or Ubuntu system.

`module_std.cpp` uses `import std` and `std::println`. Build and install dotenv
with Clang and `-DCMAKE_CXX_FLAGS=-stdlib=libc++`, then run it with a Clang and
libc++ toolchain that provides the standard-library module:

```sh
cxx_execute --compiler clang++ --cxxflag=-std=c++23 --cxxflag=-stdlib=libc++ \
  --modules --auto-link module_std.cpp config.env
```

Each script can also be passed to the interpreter from its shebang. When no
path argument is passed, the loading examples search from the process's working
directory. Pass a path when launching from a different directory. Existing
process variables take precedence over the fixture.

With module-enabled installations of both dotenv and CppRequests,
`cxx_execute --cxxflag=-std=c++20 --modules --auto-link cpprequests.cpp config.env`
uses `APP_NAME` to construct a CppRequests user-agent option. It prints the
option without issuing a network request.
