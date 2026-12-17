#include "network/SerialConsole.h"
#include <Arduino.h>

namespace {
std::string line;
uint32_t lastUs = 0, maxGapUs = 0;
bool scanPending = false;
int lastState = -1;

void command(const std::string& text, coffee::WifiManager& wifi) {
    if (text == "scan") {
        const coffee::Result result = wifi.scan();
        scanPending = result == coffee::Result::Ok;
        if (result == coffee::Result::Ok) Serial.println("scan iniciado");
        else if (result == coffee::Result::Busy) Serial.println("scan: ocupado");
        else Serial.println("scan: falha ao iniciar");
    } else if (text == "status") {
        // Diagnóstico não imprime SSID, token, senha ou conteúdo de configuração.
        Serial.printf("ap=%d state=%d erro=%d maxGapUs=%lu\n", wifi.apActive(),
                      static_cast<int>(wifi.state()), static_cast<int>(wifi.lastError()),
                      static_cast<unsigned long>(maxGapUs));
        maxGapUs = 0;
    }
}

void clearCommandBuffer() {
    // Evita deixar bytes de uma linha de manutenção anterior no buffer estático.
    volatile char* bytes = line.empty() ? nullptr : &line[0];
    for (std::size_t i = 0; i < line.size(); ++i) bytes[i] = 0;
    line.clear();
}
}

void serialConsoleTick(coffee::WifiManager& wifi) {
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
        else Serial.printf("scan concluido: %u redes\n",
                           static_cast<unsigned>(wifi.scanResults().size()));
    }
    // Um caractere por iteração: nunca espera pela entrada. Não há comandos de
    // provisionamento ou mutação por UART; a interface autenticada é o único canal.
    if (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());
        if (c == '\n' || c == '\r') {
            if (!line.empty()) command(line, wifi);
            clearCommandBuffer();
        } else if (line.size() < 80) {
            line += c;
        }
    }
}
