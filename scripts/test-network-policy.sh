#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."

serial=firmware/src/network/SerialConsole.cpp
network=firmware/src/network/WebServer.cpp

# UART is a read-only bench diagnostic; it must not become a bypass for web auth.
if grep -Eq '"(ssid|pass)( |")|ssid\.c_str|password|ConfigStore|store\.save' "$serial"; then
    echo "Console serial não pode provisionar nem imprimir SSID/segredos." >&2
    exit 1
fi
grep -q 'text == "scan"' "$serial"
grep -q 'text == "status"' "$serial"
for method in POST PUT PATCH DELETE; do
    grep -q "http_.method() == HTTP_$method" "$network"
done
grep -q 'mutatingMethod && request.origin.empty()' "$network"
# Comandos executam somente no despacho; o preflight do RAW_START não tem efeitos.
grep -q 'HttpResponse WebServer::preflight(const HttpRequest& request) const' "$network"

# Persistência de rede não registra credenciais.
for file in firmware/src/services/ConfigStore.cpp firmware/src/services/Esp32Preferences.cpp; do
    if grep -Eq 'Serial\.(print|printf)|ESP_LOG[[:alpha:]_]*|std::(cout|cerr)|[^n]printf\(' "$file"; then
        echo "Persistência de rede não pode registrar dados: $file" >&2
        exit 1
    fi
done

# Testes de host nunca vinculam drivers reais (simulação separada do hardware).
if grep -Eq 'Esp32|LittleFs|Arduino\.h|Preferences\.h' firmware/test/*.cpp firmware/test/sim/*.h scripts/test-host.sh | grep -v '^scripts/test-host.sh:#' ; then
    echo "Testes de host não podem incluir drivers/adaptadores ESP32." >&2
    exit 1
fi

# Application network code must not log request metadata or credentials.
if grep -Eq 'Serial\.(print|printf)|ESP_LOG[[:alpha:]_]*|std::(cout|cerr)|printf\(' "$network"; then
    echo "WebServer não pode registrar dados da requisição ou credenciais." >&2
    exit 1
fi

# Secrets are local-only; the template must not ship usable credentials.
grep -q 'Secrets.h' .gitignore
grep -q 'COFFEE_WEB_TOKEN ""' firmware/include/coffee/config/Secrets.example.h
grep -q 'COFFEE_AP_PASSWORD ""' firmware/include/coffee/config/Secrets.example.h
printf 'Política de acesso e segredos: OK\n'
