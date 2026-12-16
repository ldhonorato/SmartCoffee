#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
binary=$(mktemp "${TMPDIR:-/tmp}/coffeemaker-test.XXXXXX")
trap 'rm -f "$binary"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic -Ifirmware/include firmware/test/scaffold_test.cpp -o "$binary"
"$binary"
printf 'Contratos da base inerte: OK\n'
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic -Ifirmware/include firmware/test/wifi_test.cpp firmware/src/network/WifiManager.cpp -o "$binary"
"$binary"
