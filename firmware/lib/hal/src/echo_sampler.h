#pragma once

#include <esp_adc/adc_cali.h>
#include <esp_adc/adc_continuous.h>

#include <cstddef>
#include <cstdint>

namespace hal {

/// Enregistre le signal de la photodiode à cadence fixe, par DMA.
class EchoSampler {
public:
    /// Cadence que le diviseur de l'ESP32-S3 sait produire exactement : 31 points par période à
    /// 2 kHz.
    static constexpr float kSampleRateHz = 62500.0F;

    /// @param pin broche de l'ADC1. Rend faux si l'ADC n'a pas pu être configuré.
    bool begin(uint8_t pin);

    /// Enregistre `count` mesures en millivolts. Bloque pendant count / 62 500 secondes.
    bool capture(uint16_t* millivolts, size_t count);

private:
    adc_continuous_handle_t adc_ = nullptr;
    adc_cali_handle_t calibration_ = nullptr;
};

}  // namespace hal
