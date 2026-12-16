#include "network/SerialConsole.h"
#include <Arduino.h>

namespace {
std::string line, ssid;
uint32_t lastUs = 0, maxGapUs = 0;
bool scanPending = false;
int lastState = -1;

void command(const std::string& text, coffee::WifiManager& wifi, coffee::ConfigStore& store) {
    if (text == "scan") {
        const coffee::Result result = wifi.scan();
        scanPending = result == coffee::Result::Ok;
        if (result == coffee::Result::Ok) Serial.println("scan iniciado");
        else if (result == coffee::Result::Busy) Serial.println("scan: ocupado");
        else Serial.println("scan: falha ao iniciar");
    } else if (text.compare(0, 5, "ssid ") == 0) {
        ssid = text.substr(5);
        Serial.println("agora envie: pass <senha> (ou apenas pass, se aberta)");
    } else if (text == "pass" || text.compare(0, 5, "pass ") == 0) {
        const coffee::NetworkConfig config{ssid, text.size() > 5 ? text.substr(5) : ""};
        if (wifi.connect(config) != coffee::Result::Ok) Serial.println("configuracao invalida");
        else if (store.save(config) != coffee::Result::Ok) Serial.println("conectando; rede NAO persistida");
    } else if (text == "status") {
        // state: StaState; erro: WifiError (ordem dos enums). Nunca imprime senhas.
        Serial.printf("ap=%d state=%d erro=%d maxGapUs=%lu\n", wifi.apActive(),
                      static_cast<int>(wifi.state()), static_cast<int>(wifi.lastError()),
                      static_cast<unsigned long>(maxGapUs));
        maxGapUs = 0;
    }
}
}

void serialConsoleTick(coffee::WifiManager& wifi, coffee::ConfigStore& store) {
    // Maior intervalo entre iterações do loop desde o último "status".
    const uint32_t now = micros();
    if (lastUs != 0 && now - lastUs > maxGapUs) maxGapUs = now - lastUs;
    lastUs = now;

    if (static_cast<int>(wifi.state()) != lastState) {
        lastState = static_cast<int>(wifi.state());
        Serial.printf("[%lu ms] state=%d erro=%d\n", static_cast<unsigned long>(millis()),
                      lastState, static_cast<int>(wifi.lastError()));
    }
    if (scanPending && wifi.scanStatus() != coffee::ScanStatus::Running) {
        scanPending = false;
        if (wifi.scanStatus() == coffee::ScanStatus::Failed) Serial.println("scan falhou");
        for (const auto& n : wifi.scanResults()) {
            Serial.printf("%s  %d dBm%s\n", n.ssid.c_str(), static_cast<int>(n.rssi),
                          n.secured ? "  (protegida)" : "");
        }
    }
    // Um caractere por iteração: nunca espera pela entrada.
    if (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (!line.empty()) command(line, wifi, store);
            line.clear();
        } else if (line.size() < 80) {
            line += c;
        }
    }
}
