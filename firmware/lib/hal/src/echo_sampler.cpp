#include "echo_sampler.h"

#include <esp_adc/adc_cali_scheme.h>

#include <algorithm>
#include <array>

namespace hal {

namespace {

constexpr size_t kFrameSamples = 128;
constexpr size_t kFrameBytes = kFrameSamples * SOC_ADC_DIGI_RESULT_BYTES;
constexpr uint32_t kReadTimeoutMs = 50;

}  // namespace

bool EchoSampler::begin(uint8_t pin) {
    adc_unit_t unit = ADC_UNIT_1;
    adc_channel_t channel = ADC_CHANNEL_0;
    if (adc_continuous_io_to_channel(pin, &unit, &channel) != ESP_OK || unit != ADC_UNIT_1) {
        return false;
    }

    adc_continuous_handle_cfg_t handleConfig = {};
    handleConfig.max_store_buf_size = 16 * kFrameBytes;
    handleConfig.conv_frame_size = kFrameBytes;
    if (adc_continuous_new_handle(&handleConfig, &adc_) != ESP_OK) {
        return false;
    }

    adc_digi_pattern_config_t pattern = {};
    pattern.atten = ADC_ATTEN_DB_12;  // Pleine échelle vers 3,1 V.
    pattern.channel = channel;
    pattern.unit = unit;
    pattern.bit_width = ADC_BITWIDTH_12;
    adc_continuous_config_t config = {};
    config.pattern_num = 1;
    config.adc_pattern = &pattern;
    config.sample_freq_hz = static_cast<uint32_t>(kSampleRateHz);
    config.conv_mode = ADC_CONV_SINGLE_UNIT_1;
    if (adc_continuous_config(adc_, &config) != ESP_OK) {
        return false;
    }

    adc_cali_curve_fitting_config_t calibration = {};
    calibration.unit_id = unit;
    calibration.chan = channel;
    calibration.atten = ADC_ATTEN_DB_12;
    calibration.bitwidth = ADC_BITWIDTH_12;
    return adc_cali_create_scheme_curve_fitting(&calibration, &calibration_) == ESP_OK;
}

bool EchoSampler::capture(uint16_t* millivolts, size_t count) {
    adc_continuous_flush_pool(adc_);  // Oublie les mesures d'un enregistrement précédent.
    if (adc_continuous_start(adc_) != ESP_OK) {
        return false;
    }
    std::array<uint8_t, kFrameBytes> raw;
    std::array<adc_continuous_data_t, kFrameSamples> parsed;
    size_t filled = 0;
    bool ok = true;
    while (ok && filled < count) {
        uint32_t bytes = 0;
        uint32_t samples = 0;
        ok = adc_continuous_read(adc_, raw.data(), raw.size(), &bytes, kReadTimeoutMs) == ESP_OK &&
             adc_continuous_parse_data(adc_, raw.data(), bytes, parsed.data(), &samples) == ESP_OK;
        for (uint32_t i = 0; ok && i < samples && filled < count; ++i) {
            int level = 0;
            ok = parsed[i].valid &&
                 adc_cali_raw_to_voltage(calibration_, static_cast<int>(parsed[i].raw_data),
                                         &level) == ESP_OK;
            millivolts[filled++] = static_cast<uint16_t>(std::max(level, 0));
        }
    }
    adc_continuous_stop(adc_);
    return ok;
}

}  // namespace hal
