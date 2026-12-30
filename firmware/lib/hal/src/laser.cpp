#include "laser.h"

#include <Arduino.h>
#include <esp_rom_gpio.h>
#include <hal/gpio_ll.h>
#include <hal/wdt_hal.h>
#include <soc/gpio_sig_map.h>
#include <soc/rtc.h>

namespace hal {

namespace {

constexpr uint8_t kPwmResolutionBits = 10;
constexpr uint32_t kHalfDuty = 1U << (kPwmResolutionBits - 1);

wdt_hal_context_t watchdog = RWDT_HAL_CONTEXT_DEFAULT();
uint8_t crashPin = 0;
void (*crashCallback)() = nullptr;

/// Appelé par le système en cas de plantage, avant l'affichage et l'écriture du rapport en flash.
/// Le PWM est un circuit autonome : sans cela, il continuerait d'allumer le laser pendant ce temps.
void IRAM_ATTR cutLaserOnCrash(arduino_panic_info_t* /*info*/, void* /*arg*/) {
    gpio_ll_set_level(&GPIO, static_cast<gpio_num_t>(crashPin), 0);
    esp_rom_gpio_connect_out_signal(crashPin, SIG_GPIO_OUT_IDX, false, false);
    if (crashCallback != nullptr) {
        crashCallback();
    }
}

}  // namespace

void Laser::begin(void (*onCrash)()) {
    off();
    crashPin = pin_;
    crashCallback = onCrash;
    set_arduino_panic_handler(cutLaserOnCrash, nullptr);
}

bool Laser::blink(uint32_t frequencyHz) {
    off();
    armWatchdog();  // Avant d'allumer : jamais de laser sans surveillance.
    pwmAttached_ = ledcAttach(pin_, frequencyHz, kPwmResolutionBits);
    if (!pwmAttached_ || !ledcWrite(pin_, kHalfDuty)) {
        off();
        return false;
    }
    on_ = true;
    return true;
}

void Laser::off() {
    freezePin(false);
    on_ = false;
    disarmWatchdog();
}

void Laser::freezePin(bool high) {
    if (pwmAttached_) {
        ledcDetach(pin_);
        pwmAttached_ = false;
    }
    pinMode(pin_, OUTPUT);
    digitalWrite(pin_, high ? HIGH : LOW);
}

void Laser::keepAlive() {
    if (!on_) {
        return;
    }
    wdt_hal_write_protect_disable(&watchdog);
    wdt_hal_feed(&watchdog);
    wdt_hal_write_protect_enable(&watchdog);
}

void Laser::armWatchdog() {
    const uint32_t ticks = kWatchdogMs * (rtc_clk_slow_freq_get_hz() / 1000U);
    wdt_hal_init(&watchdog, WDT_RWDT, 0, false);
    wdt_hal_write_protect_disable(&watchdog);
    // Redémarre tout sauf le domaine RTC, qui garde l'heure et la mémoire de session.
    wdt_hal_config_stage(&watchdog, WDT_STAGE0, ticks, WDT_STAGE_ACTION_RESET_SYSTEM);
    wdt_hal_enable(&watchdog);
    wdt_hal_write_protect_enable(&watchdog);
}

void Laser::disarmWatchdog() {
    wdt_hal_write_protect_disable(&watchdog);
    wdt_hal_disable(&watchdog);
    wdt_hal_write_protect_enable(&watchdog);
}

}  // namespace hal
