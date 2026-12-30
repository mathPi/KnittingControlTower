#include "rng.h"

#include <cmath>

namespace simulation {

uint64_t Rng::next() {  // SplitMix64
    state_ += 0x9E3779B97F4A7C15ULL;
    uint64_t z = state_;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

double Rng::uniform(double low, double high) {
    return low + (high - low) * static_cast<double>(next() >> 11) * 0x1.0p-53;
}

double Rng::logUniform(double low, double high) {
    return low * std::exp(uniform(0.0, 1.0) * std::log(high / low));
}

double Rng::gaussian() {  // Méthode polaire de Marsaglia
    if (hasSpare_) {
        hasSpare_ = false;
        return spare_;
    }
    double x = 0.0;
    double y = 0.0;
    double s = 0.0;
    do {
        x = uniform(-1.0, 1.0);
        y = uniform(-1.0, 1.0);
        s = x * x + y * y;
    } while (s >= 1.0 || s == 0.0);
    const double factor = std::sqrt(-2.0 * std::log(s) / s);
    spare_ = y * factor;
    hasSpare_ = true;
    return x * factor;
}

bool Rng::chance(double probability) {
    return uniform(0.0, 1.0) < probability;
}

}  // namespace simulation
