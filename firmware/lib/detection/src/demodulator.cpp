#include "demodulator.h"

#include <algorithm>
#include <cmath>

namespace detection {

Demodulator::Demodulator(int samplesPerPeriod)
    : samplesPerQuarter_(std::max(1, samplesPerPeriod / kQuartersPerPeriod)) {}

std::optional<float> Demodulator::push(uint16_t sample) {
    quarterSum_ += sample;
    if (++samplesInQuarter_ < samplesPerQuarter_) {
        return std::nullopt;
    }
    std::rotate(quarters_.begin(), quarters_.begin() + 1, quarters_.end());
    quarters_.back() = quarterSum_;
    quarterSum_ = 0;
    samplesInQuarter_ = 0;
    filledQuarters_ = std::min(filledQuarters_ + 1, kWindowQuarters);

    if (++quartersInPeriod_ < kQuartersPerPeriod) {
        return std::nullopt;
    }
    quartersInPeriod_ = 0;
    if (filledQuarters_ < kWindowQuarters) {
        return std::nullopt;
    }

    const auto& q = quarters_;
    const int32_t inPhase = 2 * (q[2] + q[3]) - (q[0] + q[1] + q[4] + q[5]);
    const int32_t quadrature = 2 * (q[3] + q[4]) - (q[1] + q[2] + q[5] + q[6]);
    const float scale = 1.0F / static_cast<float>(4 * samplesPerQuarter_);
    return scale * std::hypot(static_cast<float>(inPhase), static_cast<float>(quadrature));
}

}  // namespace detection
