#include "tag_decoder.h"

#include <algorithm>
#include <cmath>

namespace detection {

namespace {

// Découpe des bandes à mi-hauteur de leur propre sommet, avec hystérésis.
constexpr float kHalf = 0.5F;
constexpr float kFall = 0.45F;
constexpr float kReopen = 0.55F;

// Une impulsion s'ouvre quand le niveau remonte nettement depuis le creux qui précède. Au-delà de
// 2, la mi-hauteur est au-dessus du creux : le front montant est donc postérieur au creux.
constexpr float kMinRise = 2.2F;

// Niveaux de mémorisation des fronts montants : 4 par doublement, à partir de minEcho / 2.
constexpr float kLevelStep = 1.189207F;

// Un reflet isolé peut dépasser l'étiquette : la référence ne dépasse pas 1.5 fois le deuxième
// sommet (l'étiquette a toujours deux bandes de hauteur voisine).
constexpr float kMaxPeakRatio = 1.5F;
constexpr float kMinShortRatio = 0.6F;

// L'intervalle noir doit être nettement plus sombre que les bandes, et les bandes comparables :
// c'est ce qui distingue l'étiquette des irrégularités du chariot.
constexpr float kMaxGapLevel = 0.3F;
constexpr float kMaxBandPeakRatio = 2.0F;

// Reflet du chariot à côté de l'étiquette : pas plus long que la bande fine, et loin d'elle. Si le
// chariot avait fait demi-tour, la bande relue vérifierait « écart / durée » <= racine de 3 (en
// unités de l'étiquette, à accélération constante). Bien au-delà, c'est donc un reflet.
constexpr float kMaxGlintRatio = 1.5F;
constexpr float kMinGlintIsolation = 2.4F;

// Fin de lecture : silence d'au moins 4 fois la bande fine (20 mm). Tant que l'étiquette n'est pas
// complète, on attend aussi 2 fois la dernière impulsion.
constexpr float kQuietRatio = 4.0F;
constexpr float kPartialQuietRatio = 2.0F;

constexpr float kMinQuietS = 0.030F;
constexpr float kMaxQuietS = 0.4F;

// En dessous de 0.3 fois l'écho habituel de l'étiquette, ce n'est normalement pas elle.
constexpr float kWeakBurst = 0.3F;
constexpr int kWeakTagsBeforeRelearning = 2;
constexpr float kPeakLearning = 0.3F;

// Demi-tour : écart logarithmique toléré entre l'aller et le retour.
constexpr float kSimilarSegments = 0.9F;

float median3(float a, float b, float c) {
    return std::max(std::min(a, b), std::min(std::max(a, b), c));
}

}  // namespace

TagDecoder::TagDecoder(const TagDecoderConfig& config) : config_(config) {
    float level = 0.5F * config_.minEcho;
    for (float& entry : levels_) {
        entry = level;
        level *= kLevelStep;
    }
}

std::optional<TagReading> TagDecoder::push(float amplitude) {
    const float level = filter(amplitude);
    now_ += kTicksPerSample;
    trackRise(level);

    std::optional<TagReading> reading;
    if (inPulse_) {
        current_.peak = std::max(current_.peak, level);
        const float half = kHalf * current_.peak;
        if (level >= half) {
            lastAboveHalf_ = now_;
        } else if (previous_ >= half && previous_ > level) {
            const float fraction = (previous_ - half) / (previous_ - level);
            lastAboveHalf_ = now_ - kTicksPerSample +
                             static_cast<Ticks>(fraction * static_cast<float>(kTicksPerSample));
        }
        if (level < kFall * current_.peak) {
            reading = closePulse();
        }
    } else if (level > std::max({config_.minEcho, kReopen * referencePeak(), kMinRise * floor_})) {
        openPulse(level);
    } else {
        floor_ = std::min(floor_, level);
    }
    // Le corps du chariot ne prolonge pas l'attente : il compte comme du silence.
    const bool quiet = !inPulse_ || isWeak(current_.peak);
    if (!reading && quiet && pulseCount_ > 0 &&
        now_ - pulses_[pulseCount_ - 1].end > quietLimit()) {
        reading = finishBurst();
    }
    previous_ = level;
    return reading;
}

float TagDecoder::filter(float amplitude) {
    const float level = median3(recent_[0], recent_[1], amplitude);
    recent_[0] = recent_[1];
    recent_[1] = amplitude;
    return level;
}

/// Mémorise l'instant de franchissement de chaque niveau : la hauteur d'une bande n'est connue
/// qu'après son front montant, il faut pouvoir revenir à l'instant où il était à mi-hauteur.
void TagDecoder::trackRise(float level) {
    if (level <= previous_) {
        return;
    }
    for (int i = 0; i < kLevels; ++i) {
        if (levels_[i] > previous_ && levels_[i] <= level) {
            const float fraction = (levels_[i] - previous_) / (level - previous_);
            riseTimes_[i] = now_ - kTicksPerSample +
                            static_cast<Ticks>(fraction * static_cast<float>(kTicksPerSample));
        }
    }
}

TagDecoder::Ticks TagDecoder::riseTime(float level) const {
    const auto above = std::upper_bound(levels_.begin(), levels_.end(), level);
    if (above == levels_.begin()) {
        return riseTimes_.front();
    }
    if (above == levels_.end()) {
        return riseTimes_.back();
    }
    const auto high = static_cast<size_t>(above - levels_.begin());
    const size_t low = high - 1;
    const Ticks span = riseTimes_[high] - riseTimes_[low];
    if (span > now_ - riseTimes_[low]) {
        return riseTimes_[low];  // Niveau supérieur pas encore franchi pendant ce front.
    }
    const float fraction = (level - levels_[low]) / (levels_[high] - levels_[low]);
    return riseTimes_[low] + static_cast<Ticks>(fraction * static_cast<float>(span));
}

void TagDecoder::openPulse(float level) {
    inPulse_ = true;
    current_ = Pulse{now_, now_, level, floor_};
    lastAboveHalf_ = now_;
}

std::optional<TagReading> TagDecoder::closePulse() {
    inPulse_ = false;
    current_.start = riseTime(kHalf * current_.peak);
    current_.end = lastAboveHalf_;
    floor_ = current_.peak;
    const Ticks duration = current_.end - current_.start;
    if (duration < 2 * kTicksPerSample || duration > now_ - current_.start) {
        return std::nullopt;
    }
    return storePulse(current_);
}

/// Ajoute une impulsion. Si ce qui précède est trop éloigné pour appartenir à la même lecture
/// (reflet, arrêt ou demi-tour d'un passage antérieur), le conclut et rend sa lecture.
std::optional<TagReading> TagDecoder::storePulse(const Pulse& pulse) {
    // Échos à hauteur d'étiquette et échos faibles ne se mélangent pas dans une même lecture.
    if (pulseCount_ > 0 && isWeak(pulse.peak) != isWeak(pulses_[0].peak)) {
        if (isWeak(pulse.peak)) {
            return std::nullopt;
        }
        pulseCount_ = 0;
    }
    if (pulseCount_ == kMaxPulses) {
        int weakest = 0;
        for (int i = 1; i < pulseCount_; ++i) {
            if (pulses_[i].peak < pulses_[weakest].peak) {
                weakest = i;
            }
        }
        removePulse(weakest);
    }
    pulses_[pulseCount_++] = pulse;
    removeWeakPulses();

    const int separate = countSeparatePulses();
    if (separate == 0) {
        return std::nullopt;
    }
    const std::array<Pulse, kMaxPulses> all = pulses_;
    const int count = pulseCount_;
    pulseCount_ = separate;
    const std::optional<TagReading> earlier = finishBurst();
    std::copy(all.begin() + separate, all.begin() + count, pulses_.begin());
    pulseCount_ = count - separate;
    return earlier;
}

/// Nombre d'impulsions, au début de la liste, qui n'appartiennent pas à la lecture en cours.
int TagDecoder::countSeparatePulses() const {
    const int last = pulseCount_ - 1;
    if (last > 0 && gapBefore(last) > kMaxQuietS * ticksPerSecond()) {
        return last;
    }
    const int tag = last - 1;
    if (tag < 1 || tagOrderAt(tag) == TagOrder::kUnknown) {
        return 0;
    }
    const float reach = kQuietRatio * thinDuration(tag);
    int separate = tag;
    while (separate > 0 &&
           static_cast<float>(pulses_[tag].start - pulses_[separate - 1].end) <= reach) {
        --separate;
    }
    return separate;
}

void TagDecoder::removePulse(int index) {
    std::copy(pulses_.begin() + index + 1, pulses_.begin() + pulseCount_, pulses_.begin() + index);
    --pulseCount_;
}

/// Nettement sous la hauteur connue de l'étiquette (faux tant qu'elle n'est pas connue).
bool TagDecoder::isWeak(float peak) const {
    return peak < kWeakBurst * expectedPeak_;
}

float TagDecoder::referencePeak() const {
    float highest = 0.0F;
    float second = 0.0F;
    for (int i = 0; i < pulseCount_; ++i) {
        const float peak = pulses_[i].peak;
        if (peak > highest) {
            second = highest;
            highest = peak;
        } else {
            second = std::max(second, peak);
        }
    }
    return pulseCount_ < 2 ? highest : std::min(highest, kMaxPeakRatio * second);
}

void TagDecoder::removeWeakPulses() {
    const float threshold = kHalf * referencePeak();
    for (int i = pulseCount_ - 1; i >= 0; --i) {
        if (pulses_[i].peak < threshold) {
            removePulse(i);
        }
    }
}

/// Retire les reflets ponctuels du chariot, nettement plus courts que les deux bandes.
void TagDecoder::removeShortPulses() {
    const float threshold = kMinShortRatio * secondLongest();
    for (int i = pulseCount_ - 1; i >= 0; --i) {
        if (pulses_[i].duration() < threshold) {
            removePulse(i);
        }
    }
}

/// Deuxième plus longue impulsion : reste représentative si le chariot s'est arrêté sur une bande.
float TagDecoder::secondLongest() const {
    float longest = 0.0F;
    float second = 0.0F;
    for (int i = 0; i < pulseCount_; ++i) {
        const float duration = pulses_[i].duration();
        if (duration > longest) {
            second = longest;
            longest = duration;
        } else {
            second = std::max(second, duration);
        }
    }
    return pulseCount_ < 2 ? longest : second;
}

TagDecoder::Ticks TagDecoder::quietLimit() const {
    const int last = pulseCount_ - 1;
    const bool complete = last > 0 && tagOrderAt(last - 1) != TagOrder::kUnknown;
    const float limit = complete ? kQuietRatio * thinDuration(last - 1)
                                 : std::max(kQuietRatio * secondLongest(),
                                            kPartialQuietRatio * pulses_[last].duration());
    return static_cast<Ticks>(
        std::clamp(limit, kMinQuietS * ticksPerSecond(), kMaxQuietS * ticksPerSecond()));
}

std::optional<TagReading> TagDecoder::finishBurst() {
    const Ticks start = pulses_[0].start;
    removeShortPulses();
    const TagReading reading = interpretPulses();
    const Ticks end = pulses_[pulseCount_ - 1].end;
    const float slowness = tagSlowness();
    pulseCount_ = 0;

    const bool isPass = reading.event == TagEvent::kPass;
    const bool weak = isWeak(reading.peak);
    const bool inTail = start - lastPassEnd_ < tailDuration_;
    const bool learned = expectedPeak_ > 0.0F;
    const bool ignored = isPass
                             ? (weak && inTail) || (!learned && reading.peak < config_.minFirstEcho)
                             : weak || inTail || !learned;
    if (ignored) {
        return std::nullopt;  // Corps du chariot, décor, ou étiquette encore jamais vue.
    }
    if (!isPass) {
        return reading;
    }
    if (weak) {
        // Ressemble à l'étiquette, en bien plus faible : un hasard, ou un écho qui a chuté (laser
        // déréglé). On prévient ; à la deuxième fois de suite, on accepte ce niveau pour ne pas
        // rester aveugle.
        if (++weakTags_ >= kWeakTagsBeforeRelearning) {
            learn(reading);
        }
        return TagReading{TagEvent::kIncomplete, TagOrder::kUnknown, reading.peak};
    }
    weakTags_ = 0;
    learn(reading);
    lastPassEnd_ = end;
    tailDuration_ = static_cast<Ticks>(slowness * config_.carriageTailMm);
    return reading;
}

/// Durée d'un millimètre, d'après la bande la plus rapide : un arrêt sur l'autre ne compte pas.
float TagDecoder::tagSlowness() const {
    float shortest = 0.0F;
    float longest = 0.0F;
    for (int i = 0; i + 1 < pulseCount_; ++i) {
        if (tagOrderAt(i) != TagOrder::kUnknown) {
            shortest = thinDuration(i);
            longest = std::max(pulses_[i].duration(), pulses_[i + 1].duration());
        }
    }
    return std::min(shortest / config_.geometry.thinMm, longest / config_.geometry.wideMm);
}

/// Suit la hauteur d'écho : tout de suite vers le haut, en douceur vers le bas.
void TagDecoder::learn(const TagReading& pass) {
    const bool jump = pass.peak > expectedPeak_ || pass.peak < kWeakBurst * expectedPeak_;
    expectedPeak_ = jump ? pass.peak : expectedPeak_ + kPeakLearning * (pass.peak - expectedPeak_);
}

/// Durée de la bande fine si `index` et `index + 1` forment une étiquette.
float TagDecoder::thinDuration(int index) const {
    return std::min(pulses_[index].duration(), pulses_[index + 1].duration());
}

float TagDecoder::gapBefore(int index) const {
    return static_cast<float>(pulses_[index].start - pulses_[index - 1].end);
}

/// Ordre des bandes si les impulsions `index` et `index + 1` forment une étiquette.
TagOrder TagDecoder::tagOrderAt(int index) const {
    const Pulse& first = pulses_[index];
    const Pulse& second = pulses_[index + 1];
    const float low = std::min(first.peak, second.peak);
    const float high = std::max(first.peak, second.peak);
    if (second.floorBefore > kMaxGapLevel * low || high > kMaxBandPeakRatio * low) {
        return TagOrder::kUnknown;
    }
    return classifyBands(first.duration(), gapBefore(index + 1), second.duration(),
                         config_.geometry);
}

/// Vrai si l'impulsion `glint` est un reflet du chariot à côté de l'étiquette, qui occupe
/// `tagIndex` et `tagIndex + 1`.
bool TagDecoder::isGlintBeside(int glint, int tagIndex) const {
    const Ticks distance = glint < tagIndex ? pulses_[tagIndex].start - pulses_[glint].end
                                            : pulses_[glint].start - pulses_[tagIndex + 1].end;
    const float relativeDistance = static_cast<float>(distance) / gapBefore(tagIndex + 1);
    const float relativeDuration = pulses_[glint].duration() / thinDuration(tagIndex);
    return relativeDuration < kMaxGlintRatio &&
           relativeDistance > kMinGlintIsolation * relativeDuration;
}

TagReading TagDecoder::interpretPulses() const {
    TagReading reading;
    reading.peak = referencePeak();
    for (int i = 0; i + 1 < pulseCount_; ++i) {
        const TagOrder order = tagOrderAt(i);
        if (order == TagOrder::kUnknown) {
            continue;
        }
        bool alone = true;
        for (int j = 0; j < pulseCount_; ++j) {
            alone = alone && (j == i || j == i + 1 || isGlintBeside(j, i));
        }
        if (alone) {
            return TagReading{TagEvent::kPass, order,
                              std::min(pulses_[i].peak, pulses_[i + 1].peak)};
        }
    }
    if (pulseCount_ >= 3 && isPalindrome()) {
        reading.event = TagEvent::kReversal;
    }
    return reading;
}

/// Un demi-tour fait relire l'étiquette à l'envers : la suite des durées est symétrique. Avec deux
/// bandes seulement, ce serait trop peu pour conclure (arrêt entre les bandes) : lecture
/// incomplète.
bool TagDecoder::isPalindrome() const {
    for (int i = 0, j = pulseCount_ - 1; i < j; ++i, --j) {
        if (logRatio(pulses_[i].duration(), pulses_[j].duration()) > kSimilarSegments) {
            return false;
        }
        if (logRatio(gapBefore(i + 1), gapBefore(j)) > kSimilarSegments) {
            return false;
        }
    }
    return true;
}

}  // namespace detection
