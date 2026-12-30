#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace laser_check {

/// Signal carré vu par la photodiode, moyenné sur toutes les périodes. Les niveaux, en millivolts,
/// sont ceux atteints à la fin de l'allumage et à la fin de l'extinction.
struct SquareWave {
    int periods = 0;  ///< 0 si aucun clignotement net n'est visible.
    float frequencyHz = 0.0F;
    float highMv = 0.0F;
    float lowMv = 0.0F;
};

SquareWave analyzeSquareWave(const uint16_t* millivolts, size_t count, float sampleRateHz);

float average(const uint16_t* millivolts, size_t count);

enum class Verdict : uint8_t {
    kGood,
    kNoBlinking,      ///< Aucun clignotement visible.
    kWrongFrequency,  ///< Clignotement vu, mais pas celui demandé.
    kTooWeak,         ///< Trop peu de lumière pour conclure.
    kSaturated,       ///< La photodiode est au maximum : trop de lumière.
    kNotFullyOff,     ///< Le laser ne s'éteint pas assez entre deux éclats.
};

struct ModulationResult {
    Verdict verdict = Verdict::kNoBlinking;
    float swingMv = 0.0F;   ///< Lumière du laser allumé, lumière ambiante retirée.
    float residual = 0.0F;  ///< Lumière restante laser « éteint », en fraction de `swingMv`.
};

/// Juge le clignotement. `darkMv` est le niveau mesuré laser coupé, dans les mêmes conditions.
ModulationResult evaluateModulation(const SquareWave& wave, float darkMv, float expectedHz);

/// Temps au bout duquel le signal passe sous `thresholdMv` et y reste. Vide s'il n'y reste pas.
std::optional<float> lightOffDelayS(const uint16_t* millivolts, size_t count, float sampleRateHz,
                                    float thresholdMv);

/// Critère de J1.2 : signal éteint sous 10 % du signal allumé.
constexpr float kMaxResidual = 0.10F;

/// En dessous, les défauts de l'ADC près de 0 V fausseraient le critère de 10 %.
constexpr float kMinSwingMv = 200.0F;

/// L'OPT101 alimenté en 3,3 V plafonne vers 2,1 V.
constexpr float kMaxHighMv = 1900.0F;

}  // namespace laser_check
