#pragma once
#include "coffee/network/WifiDriver.h"

namespace coffee {
enum class StaState { Idle, Waiting, Connecting, Connected };
enum class WifiError { None, NotFound, AuthFailed, Timeout, Lost, Driver };

struct WifiTimings {
    uint32_t connectTimeoutMs = 15000;
    uint32_t scanTimeoutMs = 10000;
    uint32_t retryMinMs = 5000;
    uint32_t retryMaxMs = 60000;
};

// AP permanece ativo junto da STA, para permitir reconfiguração a qualquer momento.
// Todo o trabalho assíncrono avança em tick(); nenhuma chamada espera pela rede.
class WifiManager {
public:
    WifiManager(WifiDriver& driver, const std::string& apSsid,
                const std::string& apPassword, WifiTimings timings = WifiTimings());

    // Invalid: configuração inválida. Failed: o driver não conseguiu iniciar o AP.
    Result begin();
    // Ok: scan iniciado. Busy: scan ou tentativa de conexão em andamento.
    // Failed: o driver não conseguiu iniciar o scan.
    Result scan();
    // Ok: tentativa agendada para o próximo tick (ou após o scan atual).
    // persisted=true indica configuração já lida da NVS (não regravar).
    Result connect(const NetworkConfig& config, bool persisted = false);
    // Esquece a configuração STA (reset de rede); o AP permanece ativo.
    void forget();
    // Devolve uma única vez a configuração recém-conectada que ainda não foi
    // persistida (issue #10): só credenciais que funcionaram são gravadas.
    bool takeConfigToPersist(NetworkConfig& out);
    void tick(uint32_t nowMs);

    bool apActive() const { return apActive_; }
    StaState state() const { return state_; }
    WifiError lastError() const { return error_; }
    ScanStatus scanStatus() const { return scanStatus_; }
    // Válido somente quando scanStatus() == Done.
    const std::vector<ScanNetwork>& scanResults() const { return results_; }

private:
    void retryLater(WifiError error, uint32_t nowMs);
    void tickScan(uint32_t nowMs);
    void tickSta(uint32_t nowMs);

    WifiDriver& driver_;
    std::string apSsid_, apPassword_;
    WifiTimings timings_;
    NetworkConfig config_;
    std::vector<ScanNetwork> results_;
    ScanStatus scanStatus_ = ScanStatus::Idle;
    StaState state_ = StaState::Idle;
    WifiError error_ = WifiError::None;
    bool apActive_ = false;
    bool persisted_ = true;
    bool persistPending_ = false;
    bool scanTimed_ = false;
    uint32_t scanSinceMs_ = 0;
    uint32_t sinceMs_ = 0;
    uint32_t waitMs_ = 0;
    uint32_t backoffMs_ = 0;
};
}
