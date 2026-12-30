#include "row_counter.h"

namespace tracking {

void RowCounter::onPass(Direction direction) {
    if (lastDirection_ == direction) {
        // Deux fois le même sens : il manque au moins un passage entre les deux.
        alert_ = Alert::kMissedPass;
    } else if (alert_ == Alert::kUncertainReading) {
        // Le sens alterne normalement. Avec une seule lecture douteuse, elle n'était donc pas un
        // passage. Avec plusieurs, deux passages ont pu se compenser : le doute reste.
        const bool explained = incompleteReadings_ == 1 && lastDirection_.has_value();
        alert_ = explained ? Alert::kNone : Alert::kMissedPass;
    }
    incompleteReadings_ = 0;
    lastDirection_ = direction;
    ++row_;
}

void RowCounter::onIncompleteReading() {
    ++incompleteReadings_;
    if (alert_ == Alert::kNone) {
        alert_ = Alert::kUncertainReading;
    }
}

void RowCounter::correct(int delta) {
    if (delta < 0 && static_cast<uint32_t>(-delta) > row_) {
        row_ = 0;
    } else {
        row_ += static_cast<uint32_t>(delta);
    }
    acknowledge();
}

void RowCounter::acknowledge() {
    alert_ = Alert::kNone;
    incompleteReadings_ = 0;
}

void RowCounter::reset(uint32_t row) {
    row_ = row;
    lastDirection_.reset();
    acknowledge();
}

}  // namespace tracking
