// Banc d'essai J1.2 : le laser supporte-t-il le clignotement, et s'éteint-il en cas de défaut ?
// Montage et mode d'emploi : docs/j1.2-banc-laser.md.
//
// Les essais de blocage redémarrent l'ESP32 exprès. La session est donc gardée en mémoire RTC, qui
// survit à un redémarrage (mais pas à une coupure de courant), et l'essai reprend où il en était.
#include <Arduino.h>
#include <esp_rtc_time.h>
#include <esp_system.h>

#include <optional>

#include "board_pins.h"
#include "echo_sampler.h"
#include "laser.h"
#include "laser_check.h"

namespace {

using laser_check::ModulationResult;
using laser_check::Verdict;

constexpr uint32_t kSlowHz = 1000;
constexpr uint32_t kFastHz = 2000;

constexpr size_t kWaveSamples = 2500;    // 40 ms : 4 périodes de l'éclairage à 100 Hz.
constexpr size_t kFreezeSamples = 6250;  // 100 ms
constexpr uint32_t kSettleMs = 60;

constexpr float kMaxFreezeDelayMs = 20.0F;   // ADR 0003.
constexpr float kMaxFaultDelayMs = 1000.0F;  // PLAN.md, J1.2.
constexpr float kOffTolerance = 0.2F;        // Laser jugé éteint sous 20 % du signal allumé.

constexpr uint32_t kLivePeriodMs = 1000;
constexpr uint32_t kLiveTimeoutMs = 5UL * 60UL * 1000UL;

enum Check : uint8_t {
    kBlinkSlow,
    kBlinkFast,
    kPinStuckHigh,
    kPinStuckLow,
    kHang,
    kHangWithoutInterrupts,
    kCrash,
    kCheckCount,
};

constexpr const char* kCheckNames[kCheckCount] = {
    "clignotement 1 kHz",        "clignotement 2 kHz", "broche figée à l'état haut",
    "broche figée à l'état bas", "programme bloqué",   "programme bloqué, interruptions coupées",
    "plantage du programme",
};

enum class Outcome : uint8_t { kNotRun, kPassed, kFailed };

struct Session {
    uint32_t magic;
    bool running;           ///< Série complète en cours.
    uint8_t next;           ///< Prochain essai de la série.
    bool awaitingRestart;   ///< L'essai `next - 1` doit se terminer par un redémarrage.
    uint64_t faultStartUs;  ///< Début du blocage ou du plantage.
    uint64_t laserCutUs;    ///< Coupure par le gestionnaire de plantage, 0 sinon.
    float darkMv;           ///< Niveau laser éteint.
    float swingMv;          ///< Signal du laser allumé, fond retiré.
    Outcome outcomes[kCheckCount];
    float values[kCheckCount];  ///< Résidu en % pour le clignotement, délai en ms sinon.
};

constexpr uint32_t kSessionMagic = 0x4B43544AU;
RTC_NOINIT_ATTR Session session;

hal::Laser laser(pins::kLaserPwm);
hal::EchoSampler echo;
uint16_t samples[kFreezeSamples];

uint32_t liveHz = 0;
uint32_t liveStartMs = 0;
uint32_t livePrintMs = 0;
float liveDarkMv = 0.0F;

/// Heure de démarrage, prise avant tout le reste : l'ancien programme, donc le PWM, est déjà
/// arrêté. L'horloge RTC continue de tourner pendant un redémarrage.
const uint64_t bootTimeUs = esp_rtc_get_time_us();

void IRAM_ATTR noteLaserCut() {
    session.laserCutUs = esp_rtc_get_time_us();
}

void waitMs(uint32_t durationMs) {
    const uint32_t start = millis();
    while (millis() - start < durationMs) {
        laser.keepAlive();
        delay(5);
    }
}

bool capture(size_t count) {
    laser.keepAlive();
    const bool ok = echo.capture(samples, count);
    laser.keepAlive();
    if (!ok) {
        Serial.println("  ERREUR : lecture de l'ADC impossible.");
    }
    return ok;
}

void record(Check check, bool passed, float value) {
    session.outcomes[check] = passed ? Outcome::kPassed : Outcome::kFailed;
    session.values[check] = value;
}

const char* explain(Verdict verdict) {
    switch (verdict) {
        case Verdict::kGood:
            return "OK";
        case Verdict::kNoBlinking:
            return "aucun clignotement vu : vérifier le câblage, la cible et l'alimentation du "
                   "laser";
        case Verdict::kWrongFrequency:
            return "clignotement parasite : une lampe LED éclaire sans doute la photodiode";
        case Verdict::kTooWeak:
            return "signal trop faible : rapprocher la cible blanche";
        case Verdict::kSaturated:
            return "photodiode saturée : éloigner la cible ou faire de l'ombre";
        case Verdict::kNotFullyOff:
            return "le laser ne s'éteint pas assez entre deux éclats";
    }
    return "";
}

void printSummary() {
    Serial.println("\n=== Bilan J1.2 ===");
    bool complete = true;
    bool passed = true;
    for (uint8_t i = 0; i < kCheckCount; ++i) {
        const Outcome outcome = session.outcomes[i];
        complete = complete && outcome != Outcome::kNotRun;
        passed = passed && outcome == Outcome::kPassed;
        const char* label = outcome == Outcome::kPassed   ? "OK    "
                            : outcome == Outcome::kFailed ? "ECHEC "
                                                          : "-     ";
        Serial.printf("  %s %s", label, kCheckNames[i]);
        if (outcome != Outcome::kNotRun && !isnan(session.values[i])) {
            const bool isBlink = i == kBlinkSlow || i == kBlinkFast;
            Serial.printf(isBlink ? " : reste %.1f %% de lumière" : " : éteint en %.0f ms",
                          session.values[i]);
        }
        Serial.println();
    }
    Serial.println(!complete ? "J1.2 : incomplet." : passed ? "J1.2 : VALIDE." : "J1.2 : ECHEC.");
}

void printHelp() {
    Serial.println("\nBanc J1.2, laser modulé. Commandes :");
    Serial.println("  1  laser à 1 kHz en continu (réglage, oscilloscope)");
    Serial.println("  2  laser à 2 kHz en continu");
    Serial.println("  0  laser éteint");
    Serial.println("  t  série complète d'essais (l'ESP32 redémarre 3 fois, c'est voulu)");
    Serial.println("  b  bilan");
}

/// Mesure le fond laser éteint, puis le clignotement. Laisse le laser allumé.
std::optional<ModulationResult> measureBlink(uint32_t frequencyHz) {
    laser.off();
    waitMs(kSettleMs);
    if (!capture(kWaveSamples)) {
        return std::nullopt;
    }
    const float darkMv = laser_check::average(samples, kWaveSamples);
    if (!laser.blink(frequencyHz)) {
        Serial.println("  ERREUR : PWM impossible.");
        return std::nullopt;
    }
    waitMs(kSettleMs);
    if (!capture(kWaveSamples)) {
        laser.off();
        return std::nullopt;
    }
    const auto wave =
        laser_check::analyzeSquareWave(samples, kWaveSamples, hal::EchoSampler::kSampleRateHz);
    const auto result =
        laser_check::evaluateModulation(wave, darkMv, static_cast<float>(frequencyHz));
    Serial.printf("  fond %.0f mV, allumé %.0f mV, éteint %.0f mV, %.0f Hz\n", darkMv, wave.highMv,
                  wave.lowMv, wave.frequencyHz);
    laser.keepAlive();
    session.darkMv = darkMv;
    session.swingMv = result.swingMv;
    return result;
}

/// Pour les essais de coupure, il faut d'abord voir le laser. Rend faux si la série doit s'arrêter.
bool lightLaserForFault() {
    const auto result = measureBlink(kFastHz);
    if (result && (result->verdict == Verdict::kGood || result->verdict == Verdict::kNotFullyOff)) {
        return true;
    }
    laser.off();
    Serial.printf("  Essai impossible : %s.\n", result ? explain(result->verdict) : "mesure ratée");
    return false;
}

bool runBlink(Check check, uint32_t frequencyHz) {
    const auto result = measureBlink(frequencyHz);
    laser.off();
    if (!result) {
        return false;
    }
    const bool measured =
        result->verdict == Verdict::kGood || result->verdict == Verdict::kNotFullyOff;
    Serial.printf("  %s\n", explain(result->verdict));
    record(check, result->verdict == Verdict::kGood, measured ? 100.0F * result->residual : NAN);
    return measured;
}

bool runStuckPin(Check check, bool high) {
    if (!lightLaserForFault()) {
        return false;
    }
    laser.freezePin(high);
    const bool ok = capture(kFreezeSamples);
    laser.off();
    if (!ok) {
        return false;
    }
    const float threshold = session.darkMv + laser_check::kMaxResidual * session.swingMv;
    const auto delayS = laser_check::lightOffDelayS(samples, kFreezeSamples,
                                                    hal::EchoSampler::kSampleRateHz, threshold);
    if (!delayS) {
        Serial.println("  Le laser est RESTE ALLUME : le condensateur de commande manque-t-il ?");
        record(check, false, NAN);
        return true;
    }
    const float delayMs = 1000.0F * *delayS;
    Serial.printf("  laser éteint en %.1f ms\n", delayMs);
    record(check, delayMs <= kMaxFreezeDelayMs, delayMs);
    return true;
}

/// Provoque le défaut. Ne revient pas : la suite se passe dans `finishFault()` après redémarrage.
bool runFault(Check check) {
    if (!lightLaserForFault()) {
        return false;
    }
    Serial.println("  Défaut provoqué, redémarrage attendu...");
    Serial.flush();
    session.awaitingRestart = true;
    session.laserCutUs = 0;
    laser.keepAlive();
    session.faultStartUs = esp_rtc_get_time_us();
    if (check == kCrash) {
        abort();
    }
    if (check == kHangWithoutInterrupts) {
        portDISABLE_INTERRUPTS();
    }
    while (true) {
        asm volatile("nop");
    }
}

/// Après le redémarrage : le laser est-il éteint, et depuis combien de temps au plus ?
void finishFault() {
    session.awaitingRestart = false;
    const auto check = static_cast<Check>(session.next - 1);
    const uint64_t cutUs = session.laserCutUs != 0 ? session.laserCutUs : bootTimeUs;
    const float delayMs = static_cast<float>(cutUs - session.faultStartUs) / 1000.0F;

    if (!capture(kWaveSamples)) {
        return;
    }
    const float levelMv = laser_check::average(samples, kWaveSamples);
    const bool dark = levelMv < session.darkMv + kOffTolerance * session.swingMv;
    Serial.printf("\n[%u/%u] %s, après redémarrage (cause %d)\n", check + 1U, kCheckCount,
                  kCheckNames[check], static_cast<int>(esp_reset_reason()));
    Serial.printf("  laser %s, coupé en %.0f ms au plus\n", dark ? "éteint" : "ENCORE ALLUME",
                  delayMs);
    record(check, dark && delayMs < kMaxFaultDelayMs, delayMs);
}

void runNextCheck() {
    if (session.next >= kCheckCount) {
        session.running = false;
        printSummary();
        return;
    }
    const auto check =
        static_cast<Check>(session.next++);  // Avant l'essai : pas de boucle infinie.
    Serial.printf("\n[%u/%u] %s\n", check + 1U, kCheckCount, kCheckNames[check]);
    bool canContinue = false;
    switch (check) {
        case kBlinkSlow:
            canContinue = runBlink(check, kSlowHz);
            break;
        case kBlinkFast:
            canContinue = runBlink(check, kFastHz);
            break;
        case kPinStuckHigh:
        case kPinStuckLow:
            canContinue = runStuckPin(check, check == kPinStuckHigh);
            break;
        default:
            canContinue = runFault(check);
            break;
    }
    if (!canContinue) {
        laser.off();
        session.running = false;
        Serial.println("Série interrompue. Régler le montage avec la commande 2, puis relancer t.");
    }
}

void startSession() {
    session = Session{};
    session.magic = kSessionMagic;
}

void startLive(uint32_t frequencyHz) {
    if (!measureBlink(frequencyHz)) {
        return;
    }
    liveHz = frequencyHz;
    liveDarkMv = session.darkMv;
    liveStartMs = millis();
    livePrintMs = liveStartMs;
    Serial.printf("Laser allumé à %lu Hz. Commande 0 pour l'éteindre.\n",
                  static_cast<unsigned long>(frequencyHz));
}

void stopLive() {
    laser.off();
    liveHz = 0;
}

void updateLive() {
    const uint32_t now = millis();
    if (now - liveStartMs >= kLiveTimeoutMs) {
        stopLive();
        Serial.println("Laser éteint automatiquement après 5 minutes.");
        return;
    }
    if (now - livePrintMs < kLivePeriodMs) {
        return;
    }
    livePrintMs = now;
    if (!capture(kWaveSamples)) {
        stopLive();
        return;
    }
    const auto wave =
        laser_check::analyzeSquareWave(samples, kWaveSamples, hal::EchoSampler::kSampleRateHz);
    const auto result =
        laser_check::evaluateModulation(wave, liveDarkMv, static_cast<float>(liveHz));
    Serial.printf("signal %4.0f mV, reste %5.1f %%, %4.0f Hz : %s\n", result.swingMv,
                  100.0F * result.residual, wave.frequencyHz, explain(result.verdict));
}

void handleCommand(char command) {
    if (command == '\r' || command == '\n') {
        return;
    }
    stopLive();  // Toute touche éteint d'abord le laser.
    switch (command) {
        case '0':
            Serial.println("Laser éteint.");
            break;
        case '1':
            startLive(kSlowHz);
            break;
        case '2':
            startLive(kFastHz);
            break;
        case 't':
            startSession();
            session.running = true;
            break;
        case 'b':
            printSummary();
            break;
        default:
            printHelp();
            break;
    }
}

}  // namespace

void setup() {
    laser.begin(noteLaserCut);

    Serial.begin(115200);
    Serial.setTxTimeoutMs(20);  // Sans moniteur série, un affichage ne doit pas bloquer.

    // Une session n'est reprise que si le redémarrage était attendu.
    const bool resumed = session.magic == kSessionMagic && session.awaitingRestart &&
                         session.next > 0 && session.next <= kCheckCount &&
                         esp_reset_reason() != ESP_RST_POWERON;
    if (!resumed) {
        startSession();
    }
    // Laisse au moniteur série le temps de se reconnecter.
    const uint32_t start = millis();
    while (!Serial && millis() - start < 5000) {
        delay(10);
    }
    delay(500);

    if (!echo.begin(pins::kEchoRaw)) {
        startSession();
        Serial.println("ERREUR : ADC non configuré. Le laser reste éteint.");
        while (true) {
            delay(1000);
        }
    }
    if (resumed) {
        finishFault();
    } else {
        printHelp();
    }
}

void loop() {
    laser.keepAlive();
    if (Serial.available() > 0) {
        session.running = false;  // Une touche interrompt la série.
        handleCommand(static_cast<char>(Serial.read()));
    } else if (session.running) {
        runNextCheck();
    } else if (liveHz != 0) {
        updateLive();
    }
    delay(1);
}
