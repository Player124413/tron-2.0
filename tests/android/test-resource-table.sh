#!/usr/bin/env bash
# Link the real generated web CRes table into a shared engine-like module,
# then exercise the same dlsym and DynRes lookup used by Android CShell.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
node "$root/engine/libs/DynRes/rc-parser.mjs" "$root/game/res/client/Lang/EN" "$root/game/shared/Lang/EN" "$root/game/res/client/ClientRes.rc"
c++ -std=c++17 -fPIC -I"$root/engine/libs/DynRes" -I"$root/game/res/client" -I"$root/game/shared/Lang/EN" -I"$root/game/res/client/Lang/EN" -c ClientRes.rc.cpp -o resources.o
c++ -std=c++17 -fPIC -I"$root/engine/libs/DynRes" -c "$root/game/res/client/main.cpp" -o resource_init.o
ar rcs libres.a resources.o resource_init.o
c++ -shared -Wl,--whole-archive libres.a -Wl,--no-whole-archive -o libmain.so
c++ -std=c++17 "$root/tests/android/resource_table.cpp" "$root/engine/libs/DynRes/dynres.cpp" -ldl -o resource-test
./resource-test "$tmp/libmain.so"
