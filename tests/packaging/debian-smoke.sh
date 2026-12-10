#!/bin/sh
set -eu

if [ ! -f /.dockerenv ] && [ ! -f /run/.containerenv ]; then
    echo "Run this test inside a disposable container." >&2
    exit 2
fi

packages=$(cd "${1:?Pass the directory containing the Debian packages}" && pwd)
examples=${2:-}
script_dir=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"

set -- "$packages"/libdotenv-dev_*.deb
test "$#" -eq 1
development=$1
runtime=
for deb in "$packages"/libdotenv[0-9]*_*.deb; do
    if [ -f "$deb" ]; then
        test -z "$runtime"
        runtime=$(dpkg-deb --field "$deb" Package)
        set -- "$deb" "$development"
    fi
done
dpkg -i "$@"
dpkg-query -S /usr/include/dotenv/dotenv.hpp | grep '^libdotenv-dev:'
pkg-config --exists dotenv
test "$(pkg-config --modversion dotenv)" = "$(dpkg-deb --field "$development" Version)"
pkg-config --cflags dotenv
pkg-config --libs dotenv
pkg-config --static --libs dotenv

# Flag splitting is intentional: pkg-config emits separate compiler arguments.
"${CC:-cc}" "$script_dir/../consumers/c_main.c" \
    $(pkg-config --cflags --static --libs dotenv) -o c_consumer
./c_consumer
"${CXX:-c++}" -std=c++20 "$script_dir/../consumers/header_main.cpp" \
    $(pkg-config --cflags --libs dotenv) -o header_consumer
./header_consumer

if [ -n "$examples" ]; then
    cp "$examples"/header.cpp "$examples"/module.cpp "$examples"/config.env .
    export XDG_CACHE_HOME="$work/cache" XDG_CONFIG_HOME="$work/config"
    unset PORT DEBUG
    compiler=${CXX:-c++}
    expected=$(printf 'Port: 7345\nDebug: true')
    test "$(cxx_execute --compiler "$compiler" --cxxflag=-std=c++20 --auto-link \
        header.cpp config.env)" = "$expected"
    if [ "$(pkg-config --variable=has_modules dotenv)" = yes ]; then
        interface=$(pkg-config --variable=cxx_module_dotenv dotenv)
        test -f "$interface"
        test "$(cxx_execute --compiler "$compiler" --cxxflag=-std=c++20 --modules \
            --package=dotenv --source="$interface" module.cpp config.env)" = 'Port: 7345'
        test "$(cxx_execute --compiler "$compiler" --cxxflag=-std=c++20 --modules \
            --auto-link module.cpp config.env)" = 'Port: 7345'
        cxx_execute --compiler "$compiler" --cxxflag=-std=c++20 --modules \
            --auto-link --verbose module.cpp config.env > reuse.log 2>&1
        grep 'Binary cache: HIT' reuse.log
    fi
fi

dpkg -r libdotenv-dev
if [ -n "$runtime" ]; then
    dpkg -r "$runtime"
fi
test ! -e /usr/include/dotenv/dotenv.hpp
if pkg-config --exists dotenv; then
    echo "dotenv is still discoverable after removing the packages." >&2
    exit 1
fi
