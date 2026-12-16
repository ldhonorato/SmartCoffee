#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "coffee/models/Types.h"

namespace coffee {
struct ScanNetwork { std::string ssid; int32_t rssi; bool secured; };
enum class ScanStatus { Idle, Running, Done, Failed };
enum class LinkStatus { Pending, Connected, NotFound, AuthFailed, Disconnected };

// Fronteira com o rádio. Nenhum método pode esperar pela rede.
class WifiDriver {
public:
    virtual ~WifiDriver() {}
    virtual bool startAp(const std::string& ssid, const std::string& password) = 0;
    virtual bool startSta(const NetworkConfig& config) = 0;
    virtual void stopSta() = 0;
    virtual LinkStatus link() = 0;
    virtual bool startScan() = 0;
    virtual ScanStatus pollScan(std::vector<ScanNetwork>& out) = 0;
    virtual void stopScan() = 0;
};
}
