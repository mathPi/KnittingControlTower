#pragma once

#include <cstdint>
#include <optional>

namespace tracking {

/// Sens de passage du chariot, vu par la personne qui tricote.
enum class Direction : uint8_t { kLeftToRight, kRightToLeft };

enum class Alert : uint8_t {
    kNone,
    kUncertainReading,  ///< Lecture incomplète, pas encore confirmée ni démentie.
    kMissedPass,        ///< Incohérence : le compte est peut-être faux, à vérifier.
};

/// Compte les rangs à partir des passages du chariot.
///
/// Le chariot alterne toujours de sens. Une incohérence est signalée, jamais corrigée d'office :
/// c'est la personne qui tranche avec +1 / -1.
class RowCounter {
public:
    /// Un passage complet, dans un sens connu : un rang de plus.
    void onPass(Direction direction);

    /// Quelque chose est passé sans être reconnu : rien n'est compté.
    void onIncompleteReading();

    /// Correction manuelle (+1, -1). Vaut vérification : efface l'alerte.
    void correct(int delta);

    /// La personne a vérifié, le compte est bon.
    void acknowledge();

    /// Nouveau départ : le côté où se trouve le chariot n'est plus connu.
    void reset(uint32_t row = 0);

    uint32_t row() const { return row_; }
    Alert alert() const { return alert_; }
    std::optional<Direction> lastDirection() const { return lastDirection_; }

private:
    uint32_t row_ = 0;
    uint32_t incompleteReadings_ = 0;
    Alert alert_ = Alert::kNone;
    std::optional<Direction> lastDirection_;
};

}  // namespace tracking
