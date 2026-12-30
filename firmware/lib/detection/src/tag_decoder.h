#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "tag_classifier.h"

namespace detection {

struct TagDecoderConfig {
    float sampleRateHz = 2000.0F;  ///< Une amplitude par période de modulation.
    float minEcho = 40.0F;         ///< En dessous, il n'y a que du bruit (pas d'ADC).
    float minFirstEcho = 200.0F;   ///< Hauteur minimale pour apprendre l'étiquette au démarrage.
    float carriageTailMm = 80.0F;  ///< Distance entre l'étiquette et le bout du chariot.
    TagGeometry geometry{};
};

enum class TagEvent : uint8_t {
    kPass,        ///< Étiquette lue en entier : un passage, avec l'ordre des bandes.
    kReversal,    ///< Le chariot a fait demi-tour sur l'étiquette : pas de passage.
    kIncomplete,  ///< Quelque chose est passé, mais la lecture n'est pas sûre.
};

struct TagReading {
    TagEvent event = TagEvent::kIncomplete;
    TagOrder order = TagOrder::kUnknown;
    float peak = 0.0F;  ///< Hauteur de l'écho, pour surveiller l'alignement.
};

/// Décode l'étiquette à deux bandes à partir de l'amplitude démodulée.
///
/// Fonctionne au fil de l'eau, sans gros tampon : le chariot peut aller lentement ou s'arrêter sans
/// limite de mémoire. Tous les seuils sont relatifs à la hauteur de l'écho, sauf `minEcho`.
class TagDecoder {
public:
    explicit TagDecoder(const TagDecoderConfig& config = {});

    /// Ajoute une amplitude ; rend une lecture quand l'étiquette est passée.
    std::optional<TagReading> push(float amplitude);

    /// Hauteur d'écho apprise sur les passages précédents. Vaut 0 tant que l'étiquette n'a jamais
    /// été vue : dans ce cas les lectures douteuses ne sont pas signalées, l'interface doit donc
    /// afficher cet état.
    float expectedPeak() const { return expectedPeak_; }
    void setExpectedPeak(float peak) { expectedPeak_ = peak; }

private:
    // Temps en seizièmes d'échantillon. Le compteur déborde après 37 h, sans effet : seules les
    // différences sont utilisées.
    using Ticks = uint32_t;
    static constexpr Ticks kTicksPerSample = 16;

    struct Pulse {
        Ticks start = 0;
        Ticks end = 0;
        float peak = 0.0F;
        float floorBefore = 0.0F;  ///< Niveau le plus bas depuis l'impulsion précédente.
        float duration() const { return static_cast<float>(end - start); }
    };

    static constexpr int kMaxPulses = 8;
    static constexpr int kLevels = 34;

    float ticksPerSecond() const { return config_.sampleRateHz * kTicksPerSample; }
    float filter(float amplitude);
    void trackRise(float level);
    Ticks riseTime(float level) const;
    void openPulse(float level);
    std::optional<TagReading> closePulse();
    std::optional<TagReading> storePulse(const Pulse& pulse);
    int countSeparatePulses() const;
    void removePulse(int index);
    void removeWeakPulses();
    void removeShortPulses();
    bool isWeak(float peak) const;
    float referencePeak() const;
    float secondLongest() const;
    float thinDuration(int index) const;
    float tagSlowness() const;
    Ticks quietLimit() const;
    std::optional<TagReading> finishBurst();
    TagReading interpretPulses() const;
    float gapBefore(int index) const;
    TagOrder tagOrderAt(int index) const;
    bool isGlintBeside(int glint, int tagIndex) const;
    bool isPalindrome() const;
    void learn(const TagReading& pass);

    TagDecoderConfig config_;

    std::array<float, 2> recent_{};
    float previous_ = 0.0F;
    Ticks now_ = 0;

    std::array<float, kLevels> levels_{};
    std::array<Ticks, kLevels> riseTimes_{};

    bool inPulse_ = false;
    Pulse current_{};
    Ticks lastAboveHalf_ = 0;
    float floor_ = 0.0F;

    std::array<Pulse, kMaxPulses> pulses_{};
    int pulseCount_ = 0;
    float expectedPeak_ = 0.0F;
    int weakTags_ = 0;

    // Après un passage, la fin du chariot défile encore : ses reflets ne sont pas des lectures.
    Ticks lastPassEnd_ = 0;
    Ticks tailDuration_ = 0;
};

}  // namespace detection
