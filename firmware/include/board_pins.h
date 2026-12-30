// Affectation des broches de l'ESP32-S3.
//
// Source unique de vérité côté firmware : toute modification doit être reportée
// dans le schéma KiCad (hardware/main-board) dans le même commit.
//
// Valable pour la carte rev-A (ESP32-S3-MINI-1) et pour le prototype sur plaque
// d'essai (devkit N16R8) : aucune broche réservée à la PSRAM octale (35–37).
// Broches évitées : 3, 45, 46 (strapping), 19/20 (USB), 26–37 (flash/PSRAM).
#pragma once

#include <cstdint>

namespace pins {

// Laser : à faire clignoter en permanence. Un niveau figé, haut ou bas, l'éteint
// (couplage par condensateur, voir docs/decisions/0003).
constexpr uint8_t kLaserPwm = 48;

// Écho de la photodiode, sur l'ADC1 (l'ADC2 est en conflit avec le Wi-Fi)
constexpr uint8_t kEchoLowGain = 5;   // gain x11
constexpr uint8_t kEchoHighGain = 4;  // gain x35
constexpr uint8_t kEchoRaw = 10;      // sortie brute de l'OPT101 : détection de saturation

// Moteur de la tête (TMC2300)
constexpr uint8_t kMotorStep = 17;
constexpr uint8_t kMotorDir = 18;
constexpr uint8_t kMotorEnable = 16;  // actif haut, coupé au démarrage
constexpr uint8_t kMotorUartTx = 42;
constexpr uint8_t kMotorUartRx = 39;
constexpr uint8_t kMotorDiag = 7;

// Boutons (actifs bas ; résistance de tirage interne à activer pour +1 et -1)
constexpr uint8_t kButtonPlus = 21;
constexpr uint8_t kButtonMinus = 12;
constexpr uint8_t kButtonDone = 0;  // aussi BOOT : maintenu à la mise sous tension = programmation

// Connecteur d'extension
constexpr uint8_t kHomeSwitch = 11;  // microrupteur d'origine, actif bas
constexpr uint8_t kPedal = 47;       // pédale, actif bas
constexpr uint8_t kI2cSda = 13;
constexpr uint8_t kI2cScl = 14;

// LED d'état, active haut
constexpr uint8_t kStatusLed = 15;

}  // namespace pins
