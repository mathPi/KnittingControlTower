// J1.1 : comptage sur signaux simulés. Les hypothèses physiques (écho, bruit, reflets) sont dans
// lib/simulation et restent à confirmer par J1.2 et J1.3.
#include <unity.h>

#include <cstdio>

#include "counting_bench.h"

using simulation::CarriageSceneConfig;
using simulation::OpticalChainConfig;
using simulation::Stroke;
using tracking::Alert;
using tracking::Direction;

namespace {

struct Scenario {
    OpticalChainConfig optics{};
    CarriageSceneConfig scene{};
    double minSpeedMps = 0.1;
    double maxSpeedMps = 1.0;
    double reversalProbability = 0.0;  ///< Demi-tour sur l'étiquette avant un passage.
    double stopProbability = 0.0;      ///< Arrêt sur l'étiquette pendant un passage.
    double damagedProbability = 0.0;   ///< Une bande cachée pendant un passage.
};

struct Tally {
    int passes = 0;        ///< Passages complets et normaux.
    int disturbances = 0;  ///< Demi-tours, arrêts et étiquettes incomplètes.
    int rowErrors = 0;     ///< Compte faux après un passage normal.
    int directionErrors = 0;
    int silentErrors = 0;  ///< Compte faux sans alerte : le seul cas vraiment grave.
    int alerts = 0;
};

Stroke randomStroke(simulation::Rng& rng, const Scenario& scenario, bool toTheRight) {
    Stroke stroke;
    stroke.toTheRight = toTheRight;
    stroke.speedMps = rng.logUniform(scenario.minSpeedMps, scenario.maxSpeedMps);
    stroke.speedVariation = rng.uniform(0.0, 0.3);
    return stroke;
}

/// Arrêt quelque part entre l'arrivée sur l'étiquette et sa dernière bande.
void addStop(simulation::Rng& rng, Stroke& stroke, bool turnsBack) {
    const double depth = rng.uniform(-7.0, 24.0);  // Depuis la première bande rencontrée.
    stroke.stopAtMm = stroke.toTheRight ? 12.5 - depth : -12.5 + depth;
    stroke.accelerationMps2 = rng.logUniform(1.0, 10.0);
    stroke.stopDurationS = rng.chance(0.5) ? rng.uniform(0.0, 1.0) : 0.0;
    stroke.turnsBack = turnsBack;
}

Tally simulate(uint64_t seed, int passes, const Scenario& scenario) {
    CountingBench bench(seed, scenario.optics);
    simulation::Rng& rng = bench.rng();
    Tally tally;
    uint32_t expectedRow = 0;
    bool toTheRight = rng.chance(0.5);
    bench.idle(0.1);

    while (tally.passes < passes) {
        // Les perturbations ne commencent qu'une fois l'étiquette connue.
        if (tally.passes > 0 && rng.chance(scenario.reversalProbability)) {
            Stroke stroke = randomStroke(rng, scenario, toTheRight);
            addStop(rng, stroke, true);
            bench.run(stroke, scenario.scene);
            bench.idle(rng.uniform(0.05, 0.3));
            ++tally.disturbances;
        }

        Stroke stroke = randomStroke(rng, scenario, toTheRight);
        CarriageSceneConfig scene = scenario.scene;
        bool normal = true;
        if (tally.passes > 0 && rng.chance(scenario.stopProbability)) {
            addStop(rng, stroke, false);
            normal = false;
        } else if (tally.passes > 0 && rng.chance(scenario.damagedProbability)) {
            (rng.chance(0.5) ? scene.hasThinBand : scene.hasWideBand) = false;
            normal = false;
        }
        bench.run(stroke, scene);
        bench.idle(rng.uniform(0.05, 0.3));
        ++expectedRow;

        if (normal) {
            // Un passage normal suffit à révéler une incohérence antérieure : on vérifie ici.
            ++tally.passes;
            const tracking::RowCounter& counter = bench.counter();
            const Direction direction =
                toTheRight ? Direction::kLeftToRight : Direction::kRightToLeft;
            const bool alerted = counter.alert() != Alert::kNone;
            tally.alerts += alerted ? 1 : 0;
            tally.directionErrors += counter.lastDirection() == direction ? 0 : 1;
            if (counter.row() != expectedRow) {
                ++tally.rowErrors;
                tally.silentErrors += alerted ? 0 : 1;
            }
            expectedRow = counter.row();
            bench.counter().acknowledge();
        } else {
            ++tally.disturbances;
        }
        toTheRight = !toTheRight;
    }
    return tally;
}

void report(const char* name, const Tally& tally) {
    char text[200];
    std::snprintf(text, sizeof(text),
                  "%s : %d passages, %d perturbations, erreurs rang %d / sens %d / muettes %d, "
                  "alertes %d",
                  name, tally.passes, tally.disturbances, tally.rowErrors, tally.directionErrors,
                  tally.silentErrors, tally.alerts);
    TEST_MESSAGE(text);
}

void assertNoError(const char* name, uint64_t seed, int passes, const Scenario& scenario) {
    const Tally tally = simulate(seed, passes, scenario);
    report(name, tally);
    TEST_ASSERT_EQUAL_INT(0, tally.rowErrors);
    TEST_ASSERT_EQUAL_INT(0, tally.directionErrors);
}

}  // namespace

void setUp() {}
void tearDown() {}

/// Critère de validation de J1.1 (PLAN.md).
static void test_thousand_passes_without_error() {
    assertNoError("1 000 passages", 1, 1000, Scenario{});
}

static void test_thousand_passes_with_reversals() {
    Scenario scenario;
    scenario.reversalProbability = 0.1;
    assertNoError("avec demi-tours", 2, 1000, scenario);
}

static void test_other_random_draws() {
    for (uint64_t seed = 10; seed < 14; ++seed) {
        assertNoError("autre tirage", seed, 500, Scenario{});
    }
}

/// Un arrêt sur l'étiquette peut rendre la lecture ambiguë : elle doit alors être signalée. Cas
/// volontairement exagéré (un passage sur deux) ; sur de longs tirages il reste environ une erreur
/// muette pour 5 000 arrêts, quand trois arrêts de suite se compensent.
static void test_stop_on_the_tag_is_never_silent() {
    Scenario scenario;
    scenario.stopProbability = 0.5;
    const Tally tally = simulate(3, 300, scenario);
    report("arrêts sur l'étiquette", tally);
    TEST_ASSERT_GREATER_THAN_INT(100, tally.disturbances);
    TEST_ASSERT_EQUAL_INT(0, tally.silentErrors);
}

static void test_damaged_tag_is_never_silent() {
    Scenario scenario;
    scenario.damagedProbability = 0.3;
    const Tally tally = simulate(4, 300, scenario);
    report("étiquette incomplète", tally);
    TEST_ASSERT_GREATER_THAN_INT(50, tally.disturbances);
    TEST_ASSERT_EQUAL_INT(0, tally.silentErrors);
}

static void test_echo_drop_raises_an_alert_then_counts_again() {
    CountingBench bench(5);
    bool toTheRight = true;
    const auto pass = [&]() {
        Stroke stroke;
        stroke.toTheRight = toTheRight;
        bench.run(stroke);
        bench.idle(0.2);
        toTheRight = !toTheRight;
    };
    for (int i = 0; i < 5; ++i) {
        pass();
    }
    TEST_ASSERT_EQUAL_UINT32(5, bench.counter().row());

    bench.chain().setEchoVolts(0.03);  // Cinq fois moins : laser déréglé.
    pass();
    TEST_ASSERT_TRUE(bench.counter().alert() != Alert::kNone);
    pass();
    pass();
    TEST_ASSERT_TRUE(bench.counter().alert() == Alert::kMissedPass);

    bench.counter().acknowledge();
    const uint32_t row = bench.counter().row();
    for (int i = 0; i < 10; ++i) {
        pass();
    }
    TEST_ASSERT_EQUAL_UINT32(row + 10, bench.counter().row());
    TEST_ASSERT_TRUE(bench.counter().alert() == Alert::kNone);
}

/// Chaque condition est poussée seule au-delà du cas nominal.
static void test_margins() {
    Scenario weakEcho;
    weakEcho.optics.echoVolts = 0.05;
    assertNoError("écho 50 mV", 20, 300, weakEcho);

    Scenario highGain;  // Bout de la fonture, avec la voie x35.
    highGain.optics.echoVolts = 0.015;
    highGain.optics.gain = 35.0;
    highGain.optics.noiseVoltsRms = 0.015;
    highGain.optics.ambientVolts = 0.02;
    assertNoError("écho 15 mV, voie x35", 21, 300, highGain);

    Scenario fast;
    fast.minSpeedMps = 1.0;
    fast.maxSpeedMps = 1.5;
    assertNoError("1 à 1.5 m/s", 22, 300, fast);

    Scenario brightBody;
    brightBody.scene.maxBodyReflectance = 0.3;
    assertNoError("chariot clair (30 %)", 23, 300, brightBody);

    Scenario wideSpot;
    wideSpot.scene.minSpotMm = 4.0;
    wideSpot.scene.maxSpotMm = 4.0;
    assertNoError("point laser de 4 mm", 24, 300, wideSpot);
}

/// Contrôle du banc : noyé dans le bruit, il doit bien voir des erreurs.
static void test_bench_detects_errors_when_signal_is_lost() {
    Scenario scenario;
    scenario.optics.noiseVoltsRms = 1.0;
    const Tally tally = simulate(6, 100, scenario);
    report("bruit extrême", tally);
    TEST_ASSERT_GREATER_THAN_INT(10, tally.rowErrors);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_thousand_passes_without_error);
    RUN_TEST(test_thousand_passes_with_reversals);
    RUN_TEST(test_other_random_draws);
    RUN_TEST(test_stop_on_the_tag_is_never_silent);
    RUN_TEST(test_damaged_tag_is_never_silent);
    RUN_TEST(test_echo_drop_raises_an_alert_then_counts_again);
    RUN_TEST(test_margins);
    RUN_TEST(test_bench_detects_errors_when_signal_is_lost);
    return UNITY_END();
}
