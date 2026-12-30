#pragma once

#include <optional>

#include "rng.h"

namespace simulation {

/// Un déplacement du chariot devant le laser.
struct Stroke {
    bool toTheRight = true;
    double speedMps = 0.3;
    double speedVariation = 0.3;     ///< Variation lente autour de la vitesse, en fraction.
    std::optional<double> stopAtMm;  ///< Point du chariot sous le laser au moment de l'arrêt.
    double stopDurationS = 0.0;
    double accelerationMps2 = 5.0;  ///< Freinage et redémarrage autour de l'arrêt.
    bool turnsBack = false;         ///< Repart en sens inverse après l'arrêt.
};

/// Position du chariot au cours d'un déplacement.
class CarriageMotion {
public:
    CarriageMotion(const Stroke& stroke, Rng& rng);

    /// Avance dans le temps. Rend faux quand le chariot est sorti du champ.
    bool advance(double dt);

    /// Point du chariot sous le laser, dans le repère de `CarriageScene`.
    double beamMm() const { return beamMm_; }

private:
    enum class Phase { kApproach, kStopped, kLeave };

    double cruiseMmps() const;

    Stroke stroke_;
    double heading_;
    double wavelengthMm_;
    double wavePhase_;
    double beamMm_;
    double stoppedS_ = 0.0;
    Phase phase_;
};

}  // namespace simulation
