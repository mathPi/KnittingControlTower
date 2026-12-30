#include "carriage_scene.h"

#include <algorithm>
#include <cmath>

namespace simulation {

namespace {

constexpr double kBlackReflectance = 0.015;
constexpr double kTagTexture = 0.10;

/// Texture irrégulière mais continue, entre `low` et `high`.
class Texture {
public:
    Texture(Rng& rng, double low, double high) : rng_(rng), low_(low), high_(high) {
        from_ = to_ = rng_.uniform(low_, high_);
    }

    double advance(double mm) {
        progress_ += mm / length_;
        if (progress_ >= 1.0) {
            progress_ = 0.0;
            length_ = rng_.uniform(1.0, 20.0);
            from_ = to_;
            to_ = rng_.uniform(low_, high_);
        }
        return from_ + (to_ - from_) * progress_;
    }

private:
    Rng& rng_;
    double low_;
    double high_;
    double from_ = 0.0;
    double to_ = 0.0;
    double length_ = 5.0;
    double progress_ = 0.0;
};

}  // namespace

CarriageScene::CarriageScene(const CarriageSceneConfig& config, Rng& rng) {
    const auto count = static_cast<size_t>(std::lround(2.0 * kHalfLengthMm / kStepMm)) + 1;
    std::vector<double> sharp(count);
    Texture body(rng, 0.01, config.maxBodyReflectance);
    Texture tag(rng, 1.0 - kTagTexture, 1.0 + kTagTexture);
    const double bed = rng.uniform(0.005, config.maxBedReflectance);

    for (size_t i = 0; i < count; ++i) {
        const double x = -kHalfLengthMm + kStepMm * static_cast<double>(i);
        const double bodyValue = body.advance(kStepMm);
        const double tagValue = tag.advance(kStepMm);
        const bool onThin = x >= kThinStartMm && x < kThinEndMm;
        const bool onWide = x >= kWideStartMm && x < kWideEndMm;
        if (onThin) {
            sharp[i] = config.hasThinBand ? tagValue : kBlackReflectance;
        } else if (onWide) {
            sharp[i] = config.hasWideBand ? tagValue : kBlackReflectance;
        } else if (x >= kThinStartMm - config.marginMm && x < kWideEndMm + config.marginMm) {
            sharp[i] = kBlackReflectance;
        } else {
            sharp[i] = std::fabs(x) <= 0.5 * config.bodyMm ? bodyValue : bed;
        }
    }

    const double spotMm = rng.uniform(config.minSpotMm, config.maxSpotMm);
    const int halfSpot = std::max(1, static_cast<int>(std::lround(0.5 * spotMm / kStepMm)));

    // Un reflet ponctuel est vu aussi large que le point laser.
    std::vector<double> glints(count, 0.0);
    if (rng.chance(config.glintProbability)) {
        const double side = rng.chance(0.5) ? 1.0 : -1.0;
        const double inner = kWideEndMm + config.marginMm + 0.5 * spotMm;
        const double at = side * rng.uniform(inner, 0.5 * config.bodyMm);
        const double height = rng.uniform(0.3, config.maxGlint);
        for (size_t i = 0; i < count; ++i) {
            const double x = -kHalfLengthMm + kStepMm * static_cast<double>(i);
            glints[i] = std::fabs(x - at) <= 0.5 * spotMm ? height : 0.0;
        }
    }

    profile_.resize(count);
    for (size_t i = 0; i < count; ++i) {
        const size_t first = i >= static_cast<size_t>(halfSpot) ? i - halfSpot : 0;
        const size_t last = std::min(count - 1, i + halfSpot);
        double sum = 0.0;
        for (size_t j = first; j <= last; ++j) {
            sum += sharp[j];
        }
        profile_[i] = sum / static_cast<double>(last - first + 1) + glints[i];
    }
}

double CarriageScene::reflectanceAt(double beamMm) const {
    const double position = (beamMm + kHalfLengthMm) / kStepMm;
    if (position <= 0.0) {
        return profile_.front();
    }
    const auto index = static_cast<size_t>(position);
    if (index + 1 >= profile_.size()) {
        return profile_.back();
    }
    const double fraction = position - static_cast<double>(index);
    return profile_[index] + fraction * (profile_[index + 1] - profile_[index]);
}

}  // namespace simulation
