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

"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic -Ifirmware/include firmware/test/web_test.cpp firmware/src/network/WebServer.cpp firmware/src/network/WifiManager.cpp -o "$binary"
"$binary"

# Os arquivos são empacotados pelo alvo LittleFS do PlatformIO; este smoke test
# confirma que todos os assets esperados existem e são referenciados pela página.
for asset in index.html app.js style.css; do
    test -s "firmware/data/$asset"
done
grep -q 'href="/style.css"' firmware/data/index.html
grep -q 'src="/app.js"' firmware/data/index.html
grep -q '/api/v1/network/status' firmware/data/app.js
grep -q '/api/v1/network/scan' firmware/data/app.js
grep -q '/api/v1/network/config' firmware/data/app.js
printf 'Assets LittleFS: OK\n'

# Testes funcionais da interface usando DOM/fetch simulados (Node.js, sem rede).
node --test scripts/test-web-ui.mjs

sh scripts/test-network-policy.sh
