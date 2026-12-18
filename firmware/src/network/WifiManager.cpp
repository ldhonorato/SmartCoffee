#include "coffee/network/WifiManager.h"

namespace coffee {
namespace {
bool validApPassword(const std::string& p) { return p.size() >= 8 && p.size() <= 63; }
bool validConfig(const NetworkConfig& c) {
    if (c.ssid.empty() || c.ssid.size() > 32) return false;
    return c.password.empty() || validApPassword(c.password);
}
}

WifiManager::WifiManager(WifiDriver& driver, const std::string& apSsid,
                         const std::string& apPassword, WifiTimings timings)
    : driver_(driver), apSsid_(apSsid), apPassword_(apPassword), timings_(timings) {}

Result WifiManager::begin() {
    if (apSsid_.empty() || apSsid_.size() > 32 || !validApPassword(apPassword_)) return Result::Invalid;
    apActive_ = driver_.startAp(apSsid_, apPassword_);
    return apActive_ ? Result::Ok : Result::Failed;
}

Result WifiManager::scan() {
    if (scanStatus_ == ScanStatus::Running || state_ == StaState::Connecting) return Result::Busy;
    results_.clear();
    if (!driver_.startScan()) {
        scanStatus_ = ScanStatus::Failed;
        results_.clear();
        scanTimed_ = false;
        return Result::Failed;
    }
    scanStatus_ = ScanStatus::Running;
    scanTimed_ = false;
    return Result::Ok;
}

Result WifiManager::connect(const NetworkConfig& config, bool persisted) {
    if (!validConfig(config)) return Result::Invalid;
    driver_.stopSta();
    config_ = config;
    persisted_ = persisted;
    persistPending_ = false;
    state_ = StaState::Waiting;
    error_ = WifiError::None;
    waitMs_ = 0;
    backoffMs_ = timings_.retryMinMs;
    return Result::Ok;
}

void WifiManager::forget() {
    driver_.stopSta();
    for (std::size_t i = 0; i < config_.password.size(); ++i) config_.password[i] = 0;
    config_ = NetworkConfig();
    state_ = StaState::Idle;
    error_ = WifiError::None;
    persisted_ = true;
    persistPending_ = false;
}

bool WifiManager::takeConfigToPersist(NetworkConfig& out) {
    if (!persistPending_) return false;
    persistPending_ = false;
    persisted_ = true;
    out = config_;
    return true;
}

void WifiManager::tick(uint32_t nowMs) {
    tickScan(nowMs);
    tickSta(nowMs);
}

void WifiManager::tickScan(uint32_t nowMs) {
    if (scanStatus_ != ScanStatus::Running) return;
    if (!scanTimed_) {  // o prazo conta a partir do primeiro tick após scan()
        scanTimed_ = true;
        scanSinceMs_ = nowMs;
    }
    // O deadline tem precedência sobre o resultado observado neste tick. Assim,
    // um scan que só é coletado depois do prazo não é aceito como concluído.
    if (nowMs - scanSinceMs_ >= timings_.scanTimeoutMs) {
        driver_.stopScan();
        results_.clear();
        scanStatus_ = ScanStatus::Failed;
        return;
    }

    scanStatus_ = driver_.pollScan(results_);
    if (scanStatus_ == ScanStatus::Failed) results_.clear();
}

void WifiManager::tickSta(uint32_t nowMs) {
    if (state_ == StaState::Waiting) {
        if (scanStatus_ == ScanStatus::Running || nowMs - sinceMs_ < waitMs_) return;
        if (!driver_.startSta(config_)) {
            retryLater(WifiError::Driver, nowMs);
            return;
        }
        state_ = StaState::Connecting;
        sinceMs_ = nowMs;
    } else if (state_ == StaState::Connecting) {
        const LinkStatus link = driver_.link();
        if (link == LinkStatus::Connected) {
            state_ = StaState::Connected;
            error_ = WifiError::None;
            if (!persisted_) persistPending_ = true;
            backoffMs_ = timings_.retryMinMs;
        } else if (link == LinkStatus::NotFound) {
            retryLater(WifiError::NotFound, nowMs);
        } else if (link == LinkStatus::AuthFailed) {
            retryLater(WifiError::AuthFailed, nowMs);
        } else if (nowMs - sinceMs_ >= timings_.connectTimeoutMs) {
            retryLater(WifiError::Timeout, nowMs);
        }
    } else if (state_ == StaState::Connected && driver_.link() != LinkStatus::Connected) {
        retryLater(WifiError::Lost, nowMs);
    }
}

// Recuo exponencial: 5, 10, 20, 40, 60 s. Senha errada também repete, pois
// sinal fraco pode gerar o mesmo código de falha de autenticação.
void WifiManager::retryLater(WifiError error, uint32_t nowMs) {
    driver_.stopSta();
    error_ = error;
    state_ = StaState::Waiting;
    sinceMs_ = nowMs;
    waitMs_ = backoffMs_;
    backoffMs_ = backoffMs_ > timings_.retryMaxMs / 2 ? timings_.retryMaxMs : backoffMs_ * 2;
}
}
