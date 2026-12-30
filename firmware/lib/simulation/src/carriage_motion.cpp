#include "carriage_motion.h"

#include <algorithm>
#include <cmath>

#include "carriage_scene.h"

namespace simulation {

namespace {

constexpr double kTwoPi = 6.283185307179586;
constexpr double kMmPerM = 1000.0;
constexpr double kStopToleranceMm = 0.01;

}  // namespace

CarriageMotion::CarriageMotion(const Stroke& stroke, Rng& rng)
    : stroke_(stroke),
      // Le chariot va vers la droite : le laser parcourt le chariot vers la gauche.
      heading_(stroke.toTheRight ? -1.0 : 1.0),
      wavelengthMm_(rng.uniform(60.0, 300.0)),
      wavePhase_(rng.uniform(0.0, 1.0)),
      beamMm_(-heading_ * CarriageScene::kHalfLengthMm),
      phase_(stroke.stopAtMm ? Phase::kApproach : Phase::kLeave) {}

double CarriageMotion::cruiseMmps() const {
    const double wave = std::sin(kTwoPi * (beamMm_ / wavelengthMm_ + wavePhase_));
    return kMmPerM * stroke_.speedMps * (1.0 + stroke_.speedVariation * wave);
}

bool CarriageMotion::advance(double dt) {
    double speed = cruiseMmps();
    if (stroke_.stopAtMm) {
        const double distance = std::fabs(*stroke_.stopAtMm - beamMm_);
        const double limit =
            std::sqrt(2.0 * kMmPerM * stroke_.accelerationMps2 * (distance + kStopToleranceMm));
        speed = std::min(speed, limit);
        if (phase_ == Phase::kApproach && distance <= speed * dt) {
            beamMm_ = *stroke_.stopAtMm;
            phase_ = Phase::kStopped;
        }
    }
    if (phase_ == Phase::kStopped) {
        stoppedS_ += dt;
        if (stoppedS_ >= stroke_.stopDurationS) {
            phase_ = Phase::kLeave;
            heading_ = stroke_.turnsBack ? -heading_ : heading_;
        }
        return true;
    }
    beamMm_ += heading_ * speed * dt;
    return std::fabs(beamMm_) <= CarriageScene::kHalfLengthMm;
}

}  // namespace simulation
