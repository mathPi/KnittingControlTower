#include <unity.h>

#include <cmath>
#include <optional>

#include "demodulator.h"

using detection::Demodulator;

namespace {

constexpr int kSamplesPerPeriod = 8;
constexpr double kPi = 3.14159265358979;

/// Dernière amplitude rendue pour un signal `signal(i)` de 40 périodes.
template <typename Signal>
float lastAmplitude(Signal signal) {
    Demodulator demodulator(kSamplesPerPeriod);
    float amplitude = -1.0F;
    for (int i = 0; i < 40 * kSamplesPerPeriod; ++i) {
        const auto sample = static_cast<uint16_t>(std::lround(signal(i)));
        if (const std::optional<float> output = demodulator.push(sample)) {
            amplitude = *output;
        }
    }
    return amplitude;
}

double square(int i, int delay = 0) {
    return (i + kSamplesPerPeriod - delay) % kSamplesPerPeriod < kSamplesPerPeriod / 2 ? 1.0 : 0.0;
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_one_output_per_period() {
    Demodulator demodulator(kSamplesPerPeriod);
    int outputs = 0;
    for (int i = 0; i < 100 * kSamplesPerPeriod; ++i) {
        outputs += demodulator.push(2000).has_value() ? 1 : 0;
    }
    TEST_ASSERT_INT_WITHIN(1, 99, outputs);
}

static void test_measures_peak_to_peak_echo() {
    TEST_ASSERT_FLOAT_WITHIN(1.0F, 500.0F,
                             lastAmplitude([](int i) { return 1000.0 + 500.0 * square(i); }));
}

static void test_constant_light_gives_nothing() {
    TEST_ASSERT_FLOAT_WITHIN(0.01F, 0.0F, lastAmplitude([](int) { return 3000.0; }));
}

static void test_light_ramp_is_rejected() {
    TEST_ASSERT_FLOAT_WITHIN(1.0F, 0.0F, lastAmplitude([](int i) { return 100.0 + 5.0 * i; }));
}

static void test_mains_flicker_is_rejected() {
    // 100 Hz pour une modulation à 2 kHz : 20 périodes de modulation par papillotement.
    const float amplitude = lastAmplitude([](int i) {
        return 2000.0 + 400.0 * std::sin(2.0 * kPi * i / (20.0 * kSamplesPerPeriod));
    });
    TEST_ASSERT_LESS_THAN_FLOAT(20.0F, amplitude);
}

static void test_any_delay_keeps_a_usable_echo() {
    for (int delay = 0; delay < kSamplesPerPeriod; ++delay) {
        const float amplitude =
            lastAmplitude([delay](int i) { return 1000.0 + 500.0 * square(i, delay); });
        TEST_ASSERT_GREATER_THAN_FLOAT(0.70F * 500.0F, amplitude);
        TEST_ASSERT_LESS_THAN_FLOAT(1.01F * 500.0F, amplitude);
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_one_output_per_period);
    RUN_TEST(test_measures_peak_to_peak_echo);
    RUN_TEST(test_constant_light_gives_nothing);
    RUN_TEST(test_light_ramp_is_rejected);
    RUN_TEST(test_mains_flicker_is_rejected);
    RUN_TEST(test_any_delay_keeps_a_usable_echo);
    return UNITY_END();
}
