#include <unity.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "laser_check.h"

using laser_check::analyzeSquareWave;
using laser_check::evaluateModulation;
using laser_check::lightOffDelayS;
using laser_check::ModulationResult;
using laser_check::SquareWave;
using laser_check::Verdict;

namespace {

constexpr float kRateHz = 62500.0F;
constexpr size_t kCount = 2500;
constexpr double kPi = 3.14159265358979;

struct Signal {
    double frequencyHz = 2000.0;
    double darkMv = 50.0;
    double swingMv = 500.0;
    double timeConstantS = 15e-6;  ///< Laser, photodiode et filtre réunis.
    double flickerMv = 0.0;        ///< Éclairage à 100 Hz.
};

/// Lumière d'un laser commandé en carré, vue à travers un premier ordre.
std::vector<uint16_t> render(const Signal& signal) {
    constexpr int kSubsteps = 20;
    const double dt = 1.0 / (kRateHz * kSubsteps);
    const double step = 1.0 - std::exp(-dt / signal.timeConstantS);
    std::vector<uint16_t> samples;
    double level = 0.0;
    double time = 0.3 / signal.frequencyHz;
    for (size_t i = 0; i < kCount; ++i) {
        for (int k = 0; k < kSubsteps; ++k, time += dt) {
            const bool on = std::fmod(time * signal.frequencyHz, 1.0) < 0.5;
            level += step * ((on ? signal.swingMv : 0.0) - level);
        }
        const double flicker = 0.5 * signal.flickerMv * std::sin(2.0 * kPi * 100.0 * time);
        const double noise = static_cast<double>(i * 7919 % 7) - 3.0;
        samples.push_back(static_cast<uint16_t>(
            std::lround(std::fmax(0.0, signal.darkMv + level + flicker + noise))));
    }
    return samples;
}

ModulationResult evaluate(const Signal& signal, float expectedHz) {
    const std::vector<uint16_t> samples = render(signal);
    const SquareWave wave = analyzeSquareWave(samples.data(), samples.size(), kRateHz);
    return evaluateModulation(wave, static_cast<float>(signal.darkMv), expectedHz);
}

void assertVerdict(Verdict expected, const ModulationResult& result) {
    TEST_ASSERT_EQUAL(static_cast<int>(expected), static_cast<int>(result.verdict));
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_fast_laser_is_good_at_both_frequencies() {
    for (const float frequency : {1000.0F, 2000.0F}) {
        Signal signal;
        signal.frequencyHz = frequency;
        const ModulationResult result = evaluate(signal, frequency);
        assertVerdict(Verdict::kGood, result);
        TEST_ASSERT_FLOAT_WITHIN(10.0F, 500.0F, result.swingMv);
        TEST_ASSERT_FLOAT_WITHIN(0.02F, 0.0F, result.residual);
    }
}

static void test_slow_laser_is_rejected() {
    Signal signal;
    signal.timeConstantS = 200e-6;  // Un régulateur interne lent garde de la lumière.
    assertVerdict(Verdict::kNotFullyOff, evaluate(signal, 2000.0F));
}

static void test_moderately_slow_laser_is_measured_fairly() {
    // Premier ordre commandé en carré : en théorie, il reste 1.6 % à 2 kHz avec 60 us, et 8.2 % à
    // 1 kHz avec 200 us. La mesure peut surestimer de 2 points, mais ne doit pas sous-estimer.
    Signal signal;
    signal.timeConstantS = 60e-6;
    const ModulationResult fast = evaluate(signal, 2000.0F);
    assertVerdict(Verdict::kGood, fast);
    TEST_ASSERT_FLOAT_WITHIN(0.0125F, 0.0235F, fast.residual);

    signal.frequencyHz = 1000.0;
    signal.timeConstantS = 200e-6;
    const ModulationResult slow = evaluate(signal, 1000.0F);
    TEST_ASSERT_FLOAT_WITHIN(0.0125F, 0.0895F, slow.residual);
}

static void test_noise_does_not_bias_the_result() {
    Signal signal;
    signal.swingMv = 250.0;
    std::vector<uint16_t> samples = render(signal);
    uint32_t state = 12345;
    for (uint16_t& sample : samples) {
        state = state * 1664525U + 1013904223U;
        const int noise = static_cast<int>(state >> 24) % 31 - 15;
        sample = static_cast<uint16_t>(std::max(0, sample + noise));
    }
    const SquareWave wave = analyzeSquareWave(samples.data(), samples.size(), kRateHz);
    const ModulationResult result = evaluateModulation(wave, 50.0F, 2000.0F);
    assertVerdict(Verdict::kGood, result);
    TEST_ASSERT_FLOAT_WITHIN(0.02F, 0.0F, result.residual);
    TEST_ASSERT_FLOAT_WITHIN(8.0F, 250.0F, result.swingMv);
}

static void test_room_light_flicker_does_not_change_the_result() {
    Signal signal;
    signal.darkMv = 300.0;
    signal.flickerMv = 60.0;
    const ModulationResult result = evaluate(signal, 2000.0F);
    assertVerdict(Verdict::kGood, result);
    TEST_ASSERT_FLOAT_WITHIN(0.03F, 0.0F, result.residual);
}

static void test_laser_that_stays_on_or_off_is_not_blinking() {
    const std::vector<uint16_t> steady(kCount, 600);
    const SquareWave wave = analyzeSquareWave(steady.data(), steady.size(), kRateHz);
    TEST_ASSERT_EQUAL_INT(0, wave.periods);
    assertVerdict(Verdict::kNoBlinking, evaluateModulation(wave, 50.0F, 2000.0F));
}

static void test_other_lamp_is_not_mistaken_for_the_laser() {
    Signal lamp;
    lamp.frequencyHz = 1250.0;
    assertVerdict(Verdict::kWrongFrequency, evaluate(lamp, 1000.0F));
}

static void test_weak_and_saturated_signals_are_not_judged() {
    Signal weak;
    weak.swingMv = 120.0;
    assertVerdict(Verdict::kTooWeak, evaluate(weak, 2000.0F));
    Signal bright;
    bright.swingMv = 2000.0;
    assertVerdict(Verdict::kSaturated, evaluate(bright, 2000.0F));
    const std::vector<uint16_t> flooded(kCount, 2100);  // Photodiode aveuglée par la pièce.
    const SquareWave wave = analyzeSquareWave(flooded.data(), flooded.size(), kRateHz);
    assertVerdict(Verdict::kSaturated, evaluateModulation(wave, 2100.0F, 2000.0F));
}

static void test_light_off_delay() {
    std::vector<uint16_t> samples(6250, 50);
    std::fill(samples.begin(), samples.begin() + 1000, 550);
    const std::optional<float> delay =
        lightOffDelayS(samples.data(), samples.size(), kRateHz, 100.0F);
    TEST_ASSERT_TRUE(delay.has_value());
    TEST_ASSERT_FLOAT_WITHIN(0.0001F, 0.016F, *delay);
}

static void test_light_that_stays_on_has_no_delay() {
    std::vector<uint16_t> samples(6250, 550);
    TEST_ASSERT_FALSE(lightOffDelayS(samples.data(), samples.size(), kRateHz, 100.0F).has_value());
    // Un creux tout à la fin ne prouve pas que le laser est éteint.
    std::fill(samples.end() - 10, samples.end(), 50);
    TEST_ASSERT_FALSE(lightOffDelayS(samples.data(), samples.size(), kRateHz, 100.0F).has_value());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_fast_laser_is_good_at_both_frequencies);
    RUN_TEST(test_slow_laser_is_rejected);
    RUN_TEST(test_moderately_slow_laser_is_measured_fairly);
    RUN_TEST(test_noise_does_not_bias_the_result);
    RUN_TEST(test_room_light_flicker_does_not_change_the_result);
    RUN_TEST(test_laser_that_stays_on_or_off_is_not_blinking);
    RUN_TEST(test_other_lamp_is_not_mistaken_for_the_laser);
    RUN_TEST(test_weak_and_saturated_signals_are_not_judged);
    RUN_TEST(test_light_off_delay);
    RUN_TEST(test_light_that_stays_on_has_no_delay);
    return UNITY_END();
}
