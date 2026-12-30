#pragma once

#include <cstdint>

namespace detection {

/// Dimensions de l'étiquette : bande fine, intervalle noir, bande large.
struct TagGeometry {
    float thinMm = 5.0F;
    float gapMm = 5.0F;
    float wideMm = 15.0F;
};

/// Ordre dans lequel les deux bandes sont passées sous le laser.
enum class TagOrder : uint8_t { kUnknown, kThinFirst, kWideFirst };

/// Reconnaît l'ordre des bandes d'après le rapport des durées, sans connaître la vitesse.
///
/// Les durées sont dans une unité quelconque, mais la même pour les trois. Rend `kUnknown` dès que
/// la lecture est ambiguë (chariot arrêté ou reparti en arrière sur l'étiquette) : mieux vaut
/// signaler un doute que compter un rang au hasard.
TagOrder classifyBands(float first, float gap, float second, const TagGeometry& geometry);

/// Écart entre deux durées, en échelle logarithmique (0 = égales, 1.1 = rapport 3).
float logRatio(float a, float b);

}  // namespace detection
