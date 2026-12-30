#pragma once

#include <cstdint>

namespace hal {

/// Laser de pointage, commandé à travers un condensateur : seul un signal qui clignote l'allume.
///
/// Sécurité : tant que le laser est allumé, `keepAlive()` doit être appelé au moins toutes les
/// `kWatchdogMs`. Sinon le chien de garde matériel redémarre l'ESP32, ce qui arrête le PWM et donc
/// le laser. Ce chien de garde (RTC) fonctionne même si les interruptions sont coupées. En cas de
/// plantage détecté par le système, le laser est coupé avant l'écriture du rapport.
///
/// Un seul laser par carte : une seule instance.
class Laser {
public:
    /// Moins que le chien de garde des interruptions de l'ESP-IDF (300 ms), pour agir avant lui.
    static constexpr uint32_t kWatchdogMs = 250;

    explicit Laser(uint8_t pin) : pin_(pin) {}

    /// À appeler en tout premier dans `setup()`. Laisse le laser éteint.
    /// @param onCrash appelé juste après la coupure en cas de plantage ; doit rester minimal.
    void begin(void (*onCrash)() = nullptr);

    /// Fait clignoter le laser (moitié allumé, moitié éteint) et arme le chien de garde.
    bool blink(uint32_t frequencyHz);

    void off();

    /// Signale que le programme fonctionne encore.
    void keepAlive();

    bool isOn() const { return on_; }

    /// Fige la broche à un niveau constant, pour vérifier que le montage éteint alors le laser.
    /// Le chien de garde reste armé jusqu'à `off()`.
    void freezePin(bool high);

private:
    void armWatchdog();
    void disarmWatchdog();

    uint8_t pin_;
    bool on_ = false;
    bool pwmAttached_ = false;
};

}  // namespace hal
