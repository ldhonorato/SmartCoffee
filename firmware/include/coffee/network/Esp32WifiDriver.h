#pragma once
#include <WiFi.h>
#include <atomic>
#include "coffee/network/WifiDriver.h"

namespace coffee {
// Criar uma única instância: registra um callback de eventos Wi-Fi.
class Esp32WifiDriver : public WifiDriver {
public:
    bool startAp(const std::string& ssid, const std::string& password) override;
    bool startSta(const NetworkConfig& config) override;
    void stopSta() override;
    LinkStatus link() override;
    bool startScan() override;
    ScanStatus pollScan(std::vector<ScanNetwork>& out) override;
    void stopScan() override;

private:
    void init();
    bool initialized_ = false;
    // Escrito pela tarefa de eventos, lido pelo loop().
    std::atomic<int> link_{static_cast<int>(LinkStatus::Pending)};
};
}
