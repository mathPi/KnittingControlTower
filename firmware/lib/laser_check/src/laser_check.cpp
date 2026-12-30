#include "laser_check.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace laser_check {

namespace {

constexpr float kHysteresis = 0.15F;         // De part et d'autre de la mi-hauteur.
constexpr float kMinVisibleSwingMv = 30.0F;  // En dessous, ce n'est que du bruit.
constexpr int kMinPeriods = 4;
constexpr float kMaxFrequencyError = 0.03F;

constexpr size_t kMaxPeriodSamples = 256;

/// Repère les fronts montants d'un signal carré, avec hystérésis.
class RiseDetector {
public:
    RiseDetector(float lowestMv, float highestMv)
        : rise_(lowestMv + (0.5F + kHysteresis) * (highestMv - lowestMv)),
          fall_(lowestMv + (0.5F - kHysteresis) * (highestMv - lowestMv)) {}

    bool push(uint16_t millivolts) {
        const auto level = static_cast<float>(millivolts);
        if (isHigh_) {
            isHigh_ = level >= fall_;
            return false;
        }
        isHigh_ = level > rise_;
        return isHigh_;
    }

private:
    float rise_;
    float fall_;
    bool isHigh_ = true;  // Un signal déjà haut au début n'est pas un front.
};

}  // namespace

float average(const uint16_t* millivolts, size_t count) {
    float sum = 0.0F;
    for (size_t i = 0; i < count; ++i) {
        sum += static_cast<float>(millivolts[i]);
    }
    return count > 0 ? sum / static_cast<float>(count) : 0.0F;
}

SquareWave analyzeSquareWave(const uint16_t* millivolts, size_t count, float sampleRateHz) {
    SquareWave wave;
    if (count == 0) {
        return wave;
    }
    const auto [lowest, highest] = std::minmax_element(millivolts, millivolts + count);
    const float swing = static_cast<float>(*highest) - static_cast<float>(*lowest);
    if (swing < kMinVisibleSwingMv) {
        return wave;
    }
    const auto lowestMv = static_cast<float>(*lowest);
    const auto highestMv = static_cast<float>(*highest);

    RiseDetector detector(lowestMv, highestMv);
    size_t firstRise = 0;
    size_t lastRise = 0;
    int rises = 0;
    for (size_t i = 0; i < count; ++i) {
        if (detector.push(millivolts[i])) {
            firstRise = rises == 0 ? i : firstRise;
            lastRise = i;
            ++rises;
        }
    }
    if (rises <= kMinPeriods) {
        return wave;
    }
    wave.periods = rises - 1;
    const float period = static_cast<float>(lastRise - firstRise) / static_cast<float>(rises - 1);
    wave.frequencyHz = sampleRateHz / period;

    // Superpose toutes les périodes : le bruit s'annule, et les niveaux extrêmes de la période
    // moyenne sont la fin de l'allumage et la fin de l'extinction, même si le laser est lent.
    const size_t length = std::min(static_cast<size_t>(period), kMaxPeriodSamples);
    std::array<float, kMaxPeriodSamples> sums{};
    int folded = 0;
    detector = RiseDetector(lowestMv, highestMv);
    for (size_t i = 0; i + length <= count; ++i) {
        if (detector.push(millivolts[i])) {
            for (size_t k = 0; k < length; ++k) {
                sums[k] += static_cast<float>(millivolts[i + k]);
            }
            ++folded;
        }
    }
    wave.lowMv = highestMv;
    wave.highMv = lowestMv;
    for (size_t k = 0; k < length; ++k) {
        const float level = sums[k] / static_cast<float>(folded);
        wave.lowMv = std::min(wave.lowMv, level);
        wave.highMv = std::max(wave.highMv, level);
    }
    return wave;
}

ModulationResult evaluateModulation(const SquareWave& wave, float darkMv, float expectedHz) {
    ModulationResult result;
    if (darkMv > kMaxHighMv || wave.highMv > kMaxHighMv) {
        result.verdict = Verdict::kSaturated;
        return result;
    }
    if (wave.periods == 0) {
        return result;
    }
    result.swingMv = wave.highMv - darkMv;
    if (std::fabs(wave.frequencyHz - expectedHz) > kMaxFrequencyError * expectedHz) {
        result.verdict = Verdict::kWrongFrequency;
        return result;
    }
    if (result.swingMv < kMinSwingMv) {
        result.verdict = Verdict::kTooWeak;
        return result;
    }
    result.residual = (wave.lowMv - darkMv) / result.swingMv;
    result.verdict = result.residual < kMaxResidual ? Verdict::kGood : Verdict::kNotFullyOff;
    return result;
}

std::optional<float> lightOffDelayS(const uint16_t* millivolts, size_t count, float sampleRateHz,
                                    float thresholdMv) {
    size_t dark = count;  // Premier indice à partir duquel tout est sous le seuil.
    while (dark > 0 && static_cast<float>(millivolts[dark - 1]) < thresholdMv) {
        --dark;
    }
    // Il faut au moins un dixième de la mesure dans le noir pour affirmer que le laser est éteint.
    if (count - dark < std::max<size_t>(1, count / 10)) {
        return std::nullopt;
    }
    return static_cast<float>(dark) / sampleRateHz;
}

}  // namespace laser_check
