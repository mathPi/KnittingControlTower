#pragma once

#include <cstdint>
#include <optional>

#include "carriage_motion.h"
#include "carriage_scene.h"
#include "demodulator.h"
#include "optical_chain.h"
#include "rng.h"
#include "row_counter.h"
#include "tag_decoder.h"

/// Chaîne complète sur PC : chariot simulé -> ADC simulé -> démodulation -> étiquette -> rangs.
/// Le code testé ne reçoit que les échantillons d'ADC ; la vérité reste ici.
class CountingBench {
public:
    explicit CountingBench(uint64_t seed, const simulation::OpticalChainConfig& optics = {})
        : rng_(seed),
          chain_(optics, rng_),
          demodulator_(optics.samplesPerPeriod),
          decoder_(decoderConfig(optics)) {}

    void idle(double seconds) {
        const auto samples = static_cast<int64_t>(seconds / chain_.samplePeriodS());
        for (int64_t i = 0; i < samples; ++i) {
            feed(idleReflectance_);
        }
    }

    void run(const simulation::Stroke& stroke, const simulation::CarriageSceneConfig& config = {}) {
        const simulation::CarriageScene scene(config, rng_);
        simulation::CarriageMotion motion(stroke, rng_);
        while (motion.advance(chain_.samplePeriodS())) {
            feed(scene.reflectanceAt(motion.beamMm()));
        }
        idleReflectance_ = scene.reflectanceAt(motion.beamMm());
    }

    simulation::Rng& rng() { return rng_; }
    simulation::OpticalChain& chain() { return chain_; }
    tracking::RowCounter& counter() { return counter_; }
    const detection::TagDecoder& decoder() const { return decoder_; }
    int passes() const { return passes_; }
    int reversals() const { return reversals_; }
    int incompletes() const { return incompletes_; }

private:
    static detection::TagDecoderConfig decoderConfig(const simulation::OpticalChainConfig& optics) {
        detection::TagDecoderConfig config;
        config.sampleRateHz = static_cast<float>(optics.modulationHz);
        return config;
    }

    void feed(double reflectance) {
        const std::optional<float> amplitude = demodulator_.push(chain_.sample(reflectance));
        if (!amplitude) {
            return;
        }
        const std::optional<detection::TagReading> reading = decoder_.push(*amplitude);
        if (!reading) {
            return;
        }
        switch (reading->event) {
            case detection::TagEvent::kPass:
                ++passes_;
                // Bande large à droite de l'étiquette : elle passe d'abord quand on va à droite.
                counter_.onPass(reading->order == detection::TagOrder::kWideFirst
                                    ? tracking::Direction::kLeftToRight
                                    : tracking::Direction::kRightToLeft);
                break;
            case detection::TagEvent::kReversal:
                ++reversals_;
                break;
            case detection::TagEvent::kIncomplete:
                ++incompletes_;
                counter_.onIncompleteReading();
                break;
        }
    }

    simulation::Rng rng_;
    simulation::OpticalChain chain_;
    detection::Demodulator demodulator_;
    detection::TagDecoder decoder_;
    tracking::RowCounter counter_;
    double idleReflectance_ = 0.02;
    int passes_ = 0;
    int reversals_ = 0;
    int incompletes_ = 0;
};
