#pragma once

#include <cstdint>

namespace simulation {

/// Générateur pseudo-aléatoire reproductible à l'identique sur toutes les machines
/// (les distributions de la bibliothèque standard ne le garantissent pas).
class Rng {
public:
    explicit Rng(uint64_t seed) : state_(seed) {}

    double uniform(double low, double high);
    double logUniform(double low, double high);
    double gaussian();
    bool chance(double probability);

private:
    uint64_t next();

    uint64_t state_;
    double spare_ = 0.0;
    bool hasSpare_ = false;
};

}  // namespace simulation
