#include "coffee/network/Esp32WifiDriver.h"

namespace coffee {
void Esp32WifiDriver::init() {
    if (initialized_) return;
    initialized_ = true;
    WiFi.persistent(false);        // credenciais são responsabilidade do ConfigStore
    WiFi.setAutoReconnect(false);  // reconexão é controlada pelo WifiManager
    WiFi.onEvent([this](arduino_event_id_t event, arduino_event_info_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
            link_ = static_cast<int>(LinkStatus::Connected);
            return;
        }
        if (event != ARDUINO_EVENT_WIFI_STA_DISCONNECTED) return;
        const int reason = info.wifi_sta_disconnected.reason;
        LinkStatus status = LinkStatus::Disconnected;
        if (reason == WIFI_REASON_ASSOC_LEAVE) status = LinkStatus::Pending;  // stopSta()
        else if (reason == WIFI_REASON_NO_AP_FOUND) status = LinkStatus::NotFound;
        else if (reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                 reason == WIFI_REASON_HANDSHAKE_TIMEOUT) status = LinkStatus::AuthFailed;
        link_ = static_cast<int>(status);
    });
    WiFi.mode(WIFI_AP_STA);
}

bool Esp32WifiDriver::startAp(const std::string& ssid, const std::string& password) {
    init();
    return WiFi.softAP(ssid.c_str(), password.c_str());
}

bool Esp32WifiDriver::startSta(const NetworkConfig& config) {
    init();
    link_ = static_cast<int>(LinkStatus::Pending);
    return WiFi.begin(config.ssid.c_str(),
                      config.password.empty() ? nullptr : config.password.c_str()) != WL_CONNECT_FAILED;
}

void Esp32WifiDriver::stopSta() {
    if (initialized_) WiFi.disconnect(false, false);
    link_ = static_cast<int>(LinkStatus::Pending);
}

LinkStatus Esp32WifiDriver::link() { return static_cast<LinkStatus>(link_.load()); }

bool Esp32WifiDriver::startScan() {
    init();
    if (WiFi.scanNetworks(true) == WIFI_SCAN_FAILED) {
        WiFi.scanDelete();
        return false;
    }
    return true;
}

ScanStatus Esp32WifiDriver::pollScan(std::vector<ScanNetwork>& out) {
    const int count = WiFi.scanComplete();
    if (count == WIFI_SCAN_RUNNING) return ScanStatus::Running;
    if (count < 0) {
        out.clear();
        WiFi.scanDelete();
        return ScanStatus::Failed;
    }
    out.clear();
    for (int i = 0; i < count && out.size() < 20; ++i) {
        if (WiFi.SSID(i).length() == 0) continue;  // rede oculta
        out.push_back({WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.encryptionType(i) != WIFI_AUTH_OPEN});
    }
    WiFi.scanDelete();
    return ScanStatus::Done;
}

void Esp32WifiDriver::stopScan() { WiFi.scanDelete(); }
}
