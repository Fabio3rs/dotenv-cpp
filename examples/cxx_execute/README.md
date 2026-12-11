# Running dotenv scripts with cxx_execute

Install dotenv with modules and configure the user-local search paths as
described in the [installation guide](../../README.md#user-local-installation-linux-no-root-required).
The checked-in [`.cxx.conf`](.cxx.conf) selects C++23, Clang and libc++ and
enables module discovery and auto-linking for scripts in this directory.
Use a dotenv build with a compatible standard library and ABI.

## Run the C++23 app

From this directory, pass the checked-in fixture explicitly.

```sh
./app.cpp config.env
```

To try the two-file example in a fresh directory, copy `app.cpp` and
`.cxx.conf` there, and copy `config.env` as `.env`. From that directory,
run `chmod +x app.cpp` and `./app.cpp`. With `APP_NAME`, `PORT` and `DEBUG`
unset in the calling environment, either command prints:

```text
Application: My C++ application
Port: 4242
Debug: true
```

`load_dotenv()` searches the process working directory and its parents for
`.env`. An explicit argument selects that file, with relative paths
resolved from the working directory. For example, run
`/path/to/app.cpp /path/to/config.env` from another directory.
Existing environment variables take precedence, including empty values.

## Progress through the examples

- The [C++ quick start](../../README.md#quick-start) shows basic loading.
  [Typed configuration](../../README.md#typed-configuration) shows optional
  lookups, conversion, fallbacks and required values.
- `./header.cpp config.env` uses C++ headers for typed lookups. Try
  `PORT=invalid ./header.cpp config.env` to see the fallback `8080`.
  [The C API example](../../README.md#c-api) uses the same library via C.
- `./isolated.cpp config.env` prints the file's `APP_NAME` from an owned
  map, leaving the process environment and library store untouched.
- `./module.cpp config.env` uses `import dotenv;` with standard headers
  and works in C++20. Set `standard = "c++20"` in `.cxx.conf` if you are
  using only this module example.
- `./app.cpp config.env` imports both `std` and `dotenv`. It uses
  `std::println` and requires the C++23 toolchain described above.
- `./cpprequests.cpp config.env` imports both `cpprequests` and `dotenv`.
  Install a compatible module-enabled
  [CppRequests](https://github.com/Fabio3rs/cpprequests) package discoverable
  by pkg-config. The script builds and prints a user-agent option without
  making a network request. Other installed modules can use the same
  discovery mechanism when their packages expose module metadata.

## Explicit discovery and headers

cxx_execute can discover installed modules through pkg-config without a
registration step. Run `cxx_execute modules find dotenv` from this directory
to see the chosen source and link metadata. To diagnose a failure or resolve
an ambiguous module, choose the package explicitly. An executor with
support for explicit module sources can also use the second command below
when automatic discovery is unavailable.

```sh
cxx_execute --package=dotenv module.cpp config.env
cxx_execute --modules --package=dotenv \
  --source="$(pkg-config --variable=cxx_module_dotenv dotenv)" module.cpp config.env
```

The examples assume the compiler, standard and flags in `.cxx.conf`.
With an executor that lacks directory configuration, supply the equivalent
options on the command line, for example
`--compiler clang++ --cxxflag=-std=c++20 --cxxflag=-stdlib=libc++ --ldflag=-stdlib=libc++`
for the C++20 module example with libc++. See
[Named modules](../../docs/modules.md) for manual compilation.

The header examples have per-script configuration with `packages = ["dotenv"]`
(the equivalent of `--package=dotenv`). Header auto-link can discover
`libdotenv-dev` through dpkg ownership on Debian-family systems. Source
installs and packages extracted into a user prefix have no dpkg ownership
records. Use the explicit package option for those header consumers.

## Verify an installed package

Run [the external smoke test](../../tests/consumers/cxx-execute-smoke.sh)
with the installed pkg-config directory. It uses a fresh working directory
and cache, verifies discovery and shebang execution, and checks for a
binary cache hit on the second invocation.

```sh
bash tests/consumers/cxx-execute-smoke.sh "$HOME/.local/lib/pkgconfig"
```

Run the command from the repository root. To test relocatability, install
into a temporary prefix, move the entire prefix and pass the new
`lib/pkgconfig` directory to the test.
