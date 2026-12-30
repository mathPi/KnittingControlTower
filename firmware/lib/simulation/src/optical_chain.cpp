#include "optical_chain.h"

#include <algorithm>
#include <cmath>

namespace simulation {

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kPhotodiodeHz = 14000.0;  // OPT101 avec sa résistance interne de 1 Mohm.
constexpr double kAntiAliasHz = 15900.0;   // 1 kohm, 10 nF.
constexpr double kHighPassHz = 15.9;       // 100 nF et 100 kohm, puis 1 uF et 10 kohm.
constexpr double kBiasVolts = 1.65;
constexpr double kAmplifierMinVolts = 0.03;
constexpr double kAdcMaxVolts = 3.1;
constexpr double kCountsPerVolt = 4095.0 / 3.1;

double lowPassStep(double cutoffHz, double dt) {
    return 1.0 - std::exp(-kTwoPi * cutoffHz * dt);
}

}  // namespace

OpticalChain::OpticalChain(const OpticalChainConfig& config, Rng& rng)
    : config_(config),
      rng_(rng),
      samplePeriodS_(1.0 / (config.modulationHz * config.samplesPerPeriod)),
      laserPhase_(rng.uniform(0.0, 1.0)),
      ambientPhase_(rng.uniform(0.0, 1.0)) {
    const double dt = samplePeriodS_ / kOversampling;
    photodiodeStep_ = lowPassStep(kPhotodiodeHz, dt);
    antiAliasStep_ = lowPassStep(kAntiAliasHz, dt);
    highPassStep_ = lowPassStep(kHighPassHz, dt);
}

uint16_t OpticalChain::sample(double reflectance) {
    const double dt = samplePeriodS_ / kOversampling;
    for (int i = 0; i < kOversampling; ++i) {
        laserPhase_ += dt * config_.modulationHz;
        laserPhase_ -= std::floor(laserPhase_);
        ambientPhase_ += dt * config_.ambientHz;
        ambientPhase_ -= std::floor(ambientPhase_);

        const double echo = laserPhase_ < 0.5 ? config_.echoVolts * reflectance : 0.0;
        const double ambient =
            0.5 * config_.ambientVolts * (1.0 + std::sin(kTwoPi * ambientPhase_));
        photodiode_ += photodiodeStep_ * (echo + ambient - photodiode_);

        // Condensateur de liaison, puis gain ramené à 1 en continu par le pied de la
        // contre-réaction.
        coupling_ += highPassStep_ * (photodiode_ - coupling_);
        const double input = photodiode_ - coupling_;
        feedback_ += highPassStep_ * (input - feedback_);
        const double output =
            std::clamp(kBiasVolts + input + (config_.gain - 1.0) * (input - feedback_),
                       kAmplifierMinVolts, 2.0 * kBiasVolts - kAmplifierMinVolts);
        antiAlias_ += antiAliasStep_ * (output - antiAlias_);
    }
    const double volts = antiAlias_ + config_.noiseVoltsRms * rng_.gaussian();
    return static_cast<uint16_t>(
        std::lround(std::clamp(volts, 0.0, kAdcMaxVolts) * kCountsPerVolt));
}

}  // namespace simulation
