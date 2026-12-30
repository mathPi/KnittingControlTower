#pragma once

#include <cstdint>

#include "rng.h"

namespace simulation {

/// Valeurs de la carte rev-A (voie x11). L'écho est une estimation, à confirmer par J1.2.
struct OpticalChainConfig {
    double modulationHz = 2000.0;
    int samplesPerPeriod = 8;
    double echoVolts = 0.15;       ///< Sortie OPT101 sur l'étiquette, crête à crête.
    double gain = 11.0;            ///< Ampli MCP6002.
    double noiseVoltsRms = 0.008;  ///< Bruit total ramené à l'entrée de l'ADC.
    double ambientVolts = 0.05;    ///< Papillotement de l'éclairage en sortie d'OPT101.
    double ambientHz = 100.0;
};

/// Laser modulé, OPT101, filtres, ampli et ADC 12 bits.
class OpticalChain {
public:
    OpticalChain(const OpticalChainConfig& config, Rng& rng);

    /// Avance d'un échantillon d'ADC. `reflectance` vaut 1 sur l'étiquette.
    uint16_t sample(double reflectance);

    /// Change l'écho en cours de route (laser déréglé, étiquette salie).
    void setEchoVolts(double volts) { config_.echoVolts = volts; }

    double samplePeriodS() const { return samplePeriodS_; }

private:
    static constexpr int kOversampling = 4;

    OpticalChainConfig config_;
    Rng& rng_;
    double samplePeriodS_;
    double laserPhase_;
    double ambientPhase_;
    double photodiodeStep_;
    double antiAliasStep_;
    double highPassStep_;
    double photodiode_ = 0.0;
    double antiAlias_ = 0.0;
    double coupling_ = 0.0;
    double feedback_ = 0.0;
};

}  // namespace simulation
