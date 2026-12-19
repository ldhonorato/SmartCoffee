#!/usr/bin/env sh
# Executa o firmware no computador com a planta simulada e a interface web real.
#   sh scripts/run-simulator.sh [porta] [aceleração]   (padrão: 8080, 10x)
# Abrir http://127.0.0.1:<porta>/ e usar o token impresso no terminal.
set -eu
cd "$(dirname "$0")/.."
bin="${TMPDIR:-/tmp}/smartcoffee-simulator"
"${CXX:-c++}" -std=c++11 -O1 -Wall -Wextra -Ifirmware/include -Ifirmware/test \
  firmware/tools/host_simulator.cpp \
  firmware/src/models/Types.cpp firmware/src/util/Json.cpp \
  firmware/src/services/RecipeCodec.cpp firmware/src/services/RecipeManager.cpp \
  firmware/src/control/FlowController.cpp firmware/src/control/SafetyController.cpp \
  firmware/src/control/TemperatureController.cpp firmware/src/core/BrewController.cpp \
  firmware/src/network/WifiManager.cpp firmware/src/network/WebServer.cpp \
  -o "$bin"
exec "$bin" "${1:-8080}" "${2:-10}" firmware/data
