#!/usr/bin/env bash
set -euo pipefail

if (( $# != 1 )); then
    echo "Usage: $0 /path/to/installed/lib/pkgconfig" >&2
    exit 2
fi

examples="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../../examples/cxx_execute" && pwd)"
export PKG_CONFIG_PATH="$(cd -- "$1" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_CACHE_HOME="$work/cache"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME"
unset APP_NAME PORT DEBUG
cd -- "$work"
cp -- "$examples"/{.cxx.conf,app.cpp,module.cpp,config.env} .
cp -- config.env .env
chmod +x app.cpp module.cpp

pcdir="$(pkg-config --variable=pcfiledir dotenv)"
test "$pcdir" = "$PKG_CONFIG_PATH"
test "$(pkg-config --variable=has_modules dotenv)" = yes
cxx_execute modules find dotenv > discovery.log
cat discovery.log
grep -F 'from: pkg-config dotenv' discovery.log
grep -F -- '-ldotenv' discovery.log
if grep -F -- '-ldotenv-modules' discovery.log; then
    echo "Module discovery should link the conventional library" >&2
    exit 1
fi

expected=$'Application: My C++ application\nPort: 4242\nDebug: true'
test "$(./app.cpp)" = "$expected"
cxx_execute --verbose ./app.cpp > cached.out 2> cached.log
test "$(cat cached.out)" = "$expected"
grep -F 'Binary cache: HIT' cached.log
test "$(PORT=invalid ./module.cpp)" = 'Port: 8080'
test "$(PORT=1234 ./module.cpp)" = 'Port: 1234'
mkdir nested
test "$(cd nested && ../app.cpp)" = "$expected"
