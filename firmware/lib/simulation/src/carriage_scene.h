#pragma once

#include <vector>

#include "rng.h"

namespace simulation {

struct CarriageSceneConfig {
    double bodyMm = 180.0;   ///< Longueur du chariot, étiquette au milieu.
    double marginMm = 10.0;  ///< Noir de part et d'autre de l'étiquette.
    double minSpotMm = 1.0;  ///< Largeur du point laser sur l'étiquette.
    double maxSpotMm = 3.0;
    double maxBodyReflectance = 0.10;
    double maxBedReflectance = 0.08;
    double glintProbability = 0.2;  ///< Reflet vif sur une pièce brillante du chariot.
    double maxGlint = 1.5;
    bool hasThinBand = true;
    bool hasWideBand = true;
};

/// Ce que voit le laser le long du chariot, en fraction de l'écho de l'étiquette.
///
/// Axe lié au chariot, vers la droite, origine au centre de l'étiquette : bande fine à gauche,
/// bande large à droite. Un chariot qui va vers la droite présente donc la bande large d'abord.
class CarriageScene {
public:
    static constexpr double kThinStartMm = -12.5;
    static constexpr double kThinEndMm = -7.5;
    static constexpr double kWideStartMm = -2.5;
    static constexpr double kWideEndMm = 12.5;
    static constexpr double kHalfLengthMm = 130.0;

    CarriageScene(const CarriageSceneConfig& config, Rng& rng);

    double reflectanceAt(double beamMm) const;

private:
    static constexpr double kStepMm = 0.1;

    std::vector<double> profile_;
};

}  // namespace simulation
