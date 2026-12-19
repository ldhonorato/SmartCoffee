#!/usr/bin/env sh
# Testes de host (sem ESP32). Nenhum arquivo Esp32*/LittleFs* é compilado aqui:
# os testes de domínio usam somente doubles (firmware/test/sim).
set -eu
cd "$(dirname "$0")/.."
binary=$(mktemp "${TMPDIR:-/tmp}/coffeemaker-test.XXXXXX")
trap 'rm -f "$binary"' EXIT HUP INT TERM
CXXFLAGS="-std=c++11 -Wall -Wextra -Werror -pedantic ${EXTRA_CXXFLAGS:-}"
INC="-Ifirmware/include -Ifirmware/test"

DOMAIN="firmware/src/models/Types.cpp firmware/src/util/Json.cpp
 firmware/src/services/ConfigStore.cpp firmware/src/services/RecipeCodec.cpp firmware/src/services/RecipeManager.cpp
 firmware/src/drivers/Sensors.cpp firmware/src/drivers/Actuators.cpp
 firmware/src/control/FlowController.cpp firmware/src/control/SafetyController.cpp firmware/src/control/TemperatureController.cpp
 firmware/src/core/BrewController.cpp firmware/src/ui/LocalInterface.cpp"
NETWORK="firmware/src/network/WifiManager.cpp firmware/src/network/WebServer.cpp"

build_and_run() {
    test_source=$1
    shift
    # shellcheck disable=SC2086
    "${CXX:-c++}" $CXXFLAGS $INC "$test_source" "$@" -o "$binary"
    "$binary"
}

# shellcheck disable=SC2086
build_and_run firmware/test/scaffold_test.cpp $DOMAIN $NETWORK
printf 'Contratos da base: OK\n'
build_and_run firmware/test/wifi_test.cpp firmware/src/network/WifiManager.cpp
# shellcheck disable=SC2086
build_and_run firmware/test/web_test.cpp $DOMAIN $NETWORK
# shellcheck disable=SC2086
build_and_run firmware/test/domain_test.cpp $DOMAIN firmware/src/network/WifiManager.cpp
# shellcheck disable=SC2086
build_and_run firmware/test/brew_test.cpp $DOMAIN
# shellcheck disable=SC2086
build_and_run firmware/test/api_test.cpp $DOMAIN $NETWORK

# Os arquivos são empacotados pelo alvo LittleFS do PlatformIO; este smoke test
# confirma que todos os assets esperados existem e são referenciados pela página.
for asset in index.html app.js recipes.js brew.js style.css; do
    test -s "firmware/data/$asset"
    grep -q "\"/$asset\"" firmware/src/network/WebServer.cpp
done
grep -q 'href="/style.css"' firmware/data/index.html
grep -q 'src="/app.js"' firmware/data/index.html
grep -q 'src="/recipes.js"' firmware/data/index.html
grep -q 'src="/brew.js"' firmware/data/index.html
grep -q '/api/v1/network/status' firmware/data/app.js
grep -q '/api/v1/network/scan' firmware/data/app.js
grep -q '/api/v1/network/config' firmware/data/app.js
grep -q '/api/v1/recipes' firmware/data/recipes.js
grep -q '/api/v1/status' firmware/data/brew.js
printf 'Assets LittleFS: OK\n'

# Testes funcionais da interface usando DOM/fetch simulados (Node.js, sem rede).
node --test scripts/test-web-ui.mjs scripts/test-web-panel.mjs

sh scripts/test-network-policy.sh
