#pragma once
#include <string>
#include "coffee/models/Types.h"

namespace coffee {

// Fronteira com a NVS. Implementações: Esp32Preferences (Preferences, namespace
// próprio da rede) e MemoryNvs (testes). Nenhum método registra valores.
class NvsBackend {
public:
    virtual ~NvsBackend() {}
    // Ok, NotFound (chave ausente) ou Failed (NVS indisponível/erro de leitura).
    virtual Result getString(const char* key, std::string& out) = 0;
    virtual Result putString(const char* key, const std::string& value) = 0;
    // Ok também quando a chave já não existe.
    virtual Result remove(const char* key) = 0;
};

// Persistência das credenciais STA (RF01 / issue #10).
// Esquema v1 no namespace "coffee-net": ver, ssid, pass, crc (CRC-32 de
// "v1\0ssid\0pass"). A gravação remove o crc antes e o escreve por último:
// uma escrita interrompida é detectada como corrompida, nunca como válida.
// O namespace é exclusivo da rede; receitas ficam no LittleFS e não são afetadas.
class ConfigStore {
public:
    static const char* const kNamespace;
    explicit ConfigStore(NvsBackend& nvs) : nvs_(nvs) {}

    // Ok: configuração válida em out. NotFound: nenhuma rede salva (boot limpo).
    // Failed: NVS indisponível, corrompida ou com versão desconhecida.
    Result load(NetworkConfig& out);
    // Invalid: SSID 1..32 bytes; senha vazia (rede aberta) ou 8..63 bytes.
    Result save(const NetworkConfig& config);
    // Apaga somente as chaves de rede (reset físico/"padrão de fábrica" da rede).
    Result resetNetwork();
    // Rede inicial de Secrets.h: usada uma única vez por aparelho. A marca
    // sobrevive ao resetNetwork, para o reset físico não reconectar sozinho.
    bool initialNetworkUsed();
    Result markInitialNetworkUsed();

    static bool validNetworkConfig(const NetworkConfig& config);

private:
    NvsBackend& nvs_;
};

} // namespace coffee
