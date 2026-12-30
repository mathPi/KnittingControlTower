#include "tag_classifier.h"

#include <algorithm>
#include <cmath>

namespace detection {

namespace {

// Pour la bonne hypothèse, « durée / largeur » est la même partout si la vitesse est constante.
// 0.65 accepte un rapport de vitesse de 1.9 le long de l'étiquette ; la mauvaise hypothèse donne un
// écart logarithmique de 2.2 à vitesse constante. Plus de tolérance ferait accepter à l'envers un
// chariot qui s'arrête sur la première bande puis repart en accélérant.
constexpr float kMaxSpread = 0.65F;
constexpr float kMinAdvantage = 0.6F;

float slownessSpread(float first, float gap, float second, float firstMm, float gapMm,
                     float secondMm) {
    const float a = std::log(first / firstMm);
    const float g = std::log(gap / gapMm);
    const float b = std::log(second / secondMm);
    return std::max({a, g, b}) - std::min({a, g, b});
}

}  // namespace

TagOrder classifyBands(float first, float gap, float second, const TagGeometry& geometry) {
    if (first <= 0.0F || gap <= 0.0F || second <= 0.0F) {
        return TagOrder::kUnknown;
    }
    const float thinFirst =
        slownessSpread(first, gap, second, geometry.thinMm, geometry.gapMm, geometry.wideMm);
    const float wideFirst =
        slownessSpread(first, gap, second, geometry.wideMm, geometry.gapMm, geometry.thinMm);
    if (thinFirst <= kMaxSpread && wideFirst - thinFirst >= kMinAdvantage) {
        return TagOrder::kThinFirst;
    }
    if (wideFirst <= kMaxSpread && thinFirst - wideFirst >= kMinAdvantage) {
        return TagOrder::kWideFirst;
    }
    return TagOrder::kUnknown;
}

float logRatio(float a, float b) {
    return std::fabs(std::log(a / b));
}

}  // namespace detection
