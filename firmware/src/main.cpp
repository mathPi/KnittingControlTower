// Point d'entrée du firmware (cible ESP32-S3).
// Phase 0 : squelette — affiche la version puis un battement de cœur sur la console série.
#include <Arduino.h>

#include "app_info.h"
#include "board_pins.h"

namespace {
constexpr uint32_t kHeartbeatPeriodMs = 5000;
uint32_t lastHeartbeatMs = 0;
}  // namespace

void setup() {
    Serial.begin(115200);
    Serial.printf("%s v%s\n", app_info::productName(), app_info::versionString());
}

void loop() {
    const uint32_t now = millis();
    if (now - lastHeartbeatMs >= kHeartbeatPeriodMs) {
        lastHeartbeatMs = now;
        Serial.printf("[heartbeat] %lu ms\n", static_cast<unsigned long>(now));
    }
}
