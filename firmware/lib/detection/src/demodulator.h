#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace detection {

/// Démodulation synchrone de l'écho laser.
///
/// Le laser clignote en carré à la fréquence de modulation et l'ADC est cadencé par la même
/// horloge. À chaque période, on compare la demi-période « allumée » à la moyenne des deux
/// demi-périodes « éteintes » voisines : la lumière ambiante, même en rampe, s'annule.
/// Le même calcul décalé d'un quart de période rend le résultat insensible au retard de la
/// chaîne analogique.
class Demodulator {
public:
    /// @param samplesPerPeriod échantillons par période de modulation, multiple de 4.
    explicit Demodulator(int samplesPerPeriod = 8);

    /// Ajoute un échantillon brut. Rend une amplitude d'écho (en pas d'ADC, crête à crête) une
    /// fois par période de modulation, rien le reste du temps.
    std::optional<float> push(uint16_t sample);

private:
    static constexpr int kQuartersPerPeriod = 4;
    static constexpr int kWindowQuarters = 7;

    int samplesPerQuarter_;
    int samplesInQuarter_ = 0;
    int quartersInPeriod_ = 0;
    int filledQuarters_ = 0;
    int32_t quarterSum_ = 0;
    std::array<int32_t, kWindowQuarters> quarters_{};
};

}  // namespace detection
