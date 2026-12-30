#include <unity.h>

#include <vector>

#include "tag_classifier.h"
#include "tag_decoder.h"

using detection::classifyBands;
using detection::TagDecoder;
using detection::TagEvent;
using detection::TagGeometry;
using detection::TagOrder;
using detection::TagReading;

namespace {

constexpr float kBlack = 10.0F;
constexpr float kTag = 2000.0F;

struct Segment {
    float level;
    int samples;
};

/// Fait défiler des paliers (2 000 échantillons par seconde) et rend toutes les lectures.
std::vector<TagReading> decode(TagDecoder& decoder, const std::vector<Segment>& segments) {
    std::vector<TagReading> readings;
    for (const Segment& segment : segments) {
        for (int i = 0; i < segment.samples; ++i) {
            if (const auto reading = decoder.push(segment.level)) {
                readings.push_back(*reading);
            }
        }
    }
    return readings;
}

/// Étiquette lue bande fine d'abord ; `mm` = échantillons par millimètre.
std::vector<Segment> thinFirst(int mm, float level = kTag) {
    return {{kBlack, 10 * mm}, {level, 5 * mm},   {kBlack, 5 * mm},
            {level, 15 * mm},  {kBlack, 40 * mm}, {kBlack, 100}};
}

std::vector<Segment> wideFirst(int mm, float level = kTag) {
    return {{kBlack, 10 * mm}, {level, 15 * mm},  {kBlack, 5 * mm},
            {level, 5 * mm},   {kBlack, 40 * mm}, {kBlack, 100}};
}

/// Décodeur qui a déjà vu l'étiquette une fois.
TagDecoder trainedDecoder() {
    TagDecoder decoder;
    decode(decoder, thinFirst(4));
    decode(decoder, {{kBlack, 400}});  // Le chariot finit de sortir du champ.
    return decoder;
}

void assertSingle(TagEvent event, TagOrder order, const std::vector<TagReading>& readings) {
    TEST_ASSERT_EQUAL_size_t(1, readings.size());
    TEST_ASSERT_EQUAL(static_cast<int>(event), static_cast<int>(readings[0].event));
    TEST_ASSERT_EQUAL(static_cast<int>(order), static_cast<int>(readings[0].order));
}

void assertOrder(TagOrder expected, float first, float gap, float second) {
    TEST_ASSERT_EQUAL(static_cast<int>(expected),
                      static_cast<int>(classifyBands(first, gap, second, TagGeometry{})));
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_classifier_ignores_speed() {
    for (const float scale : {0.1F, 1.0F, 50.0F, 5000.0F}) {
        assertOrder(TagOrder::kThinFirst, 5 * scale, 5 * scale, 15 * scale);
        assertOrder(TagOrder::kWideFirst, 15 * scale, 5 * scale, 5 * scale);
    }
}

static void test_classifier_accepts_acceleration() {
    assertOrder(TagOrder::kThinFirst, 7.0F, 5.0F, 11.0F);
    assertOrder(TagOrder::kWideFirst, 20.0F, 5.0F, 4.0F);
}

static void test_classifier_refuses_ambiguous_bands() {
    assertOrder(TagOrder::kUnknown, 5.0F, 5.0F, 5.0F);
    assertOrder(TagOrder::kUnknown, 15.0F, 5.0F, 15.0F);
    assertOrder(TagOrder::kUnknown, 5.0F, 500.0F, 15.0F);  // Arrêt entre les deux bandes.
    assertOrder(TagOrder::kUnknown, 0.0F, 5.0F, 15.0F);
}

static void test_reads_both_orders_at_all_speeds() {
    for (const int mm : {2, 5, 20}) {  // 1 m/s, 0.4 m/s et 0.1 m/s
        TagDecoder decoder;
        assertSingle(TagEvent::kPass, TagOrder::kThinFirst, decode(decoder, thinFirst(mm)));
        assertSingle(TagEvent::kPass, TagOrder::kWideFirst, decode(decoder, wideFirst(mm)));
    }
}

static void test_reversal_on_wide_band_is_not_a_pass() {
    TagDecoder decoder = trainedDecoder();
    assertSingle(TagEvent::kReversal, TagOrder::kUnknown,
                 decode(decoder, {{kBlack, 50},
                                  {kTag, 20},
                                  {kBlack, 20},
                                  {kTag, 90},
                                  {kBlack, 22},
                                  {kTag, 18},
                                  {kBlack, 800}}));
}

static void test_reversal_in_gap_is_not_a_pass() {
    // Deux bandes égales : demi-tour ou arrêt entre les bandes, impossible de trancher.
    TagDecoder decoder = trainedDecoder();
    assertSingle(
        TagEvent::kIncomplete, TagOrder::kUnknown,
        decode(decoder, {{kBlack, 50}, {kTag, 20}, {kBlack, 50}, {kTag, 22}, {kBlack, 800}}));
}

static void test_single_band_is_incomplete() {
    TagDecoder decoder = trainedDecoder();
    assertSingle(TagEvent::kIncomplete, TagOrder::kUnknown,
                 decode(decoder, {{kBlack, 400}, {kTag, 60}, {kBlack, 1500}}));
}

static void test_stop_in_gap_is_reported_not_guessed() {
    TagDecoder decoder = trainedDecoder();
    const auto readings =
        decode(decoder, {{kBlack, 400}, {kTag, 20}, {kBlack, 6000}, {kTag, 60}, {kBlack, 1500}});
    TEST_ASSERT_EQUAL_size_t(2, readings.size());
    for (const TagReading& reading : readings) {
        TEST_ASSERT_EQUAL(static_cast<int>(TagEvent::kIncomplete), static_cast<int>(reading.event));
    }
}

static void test_glint_beside_the_tag_is_ignored() {
    TagDecoder decoder = trainedDecoder();
    assertSingle(TagEvent::kPass, TagOrder::kWideFirst,
                 decode(decoder, {{kBlack, 400},
                                  {1.4F * kTag, 10},
                                  {kBlack, 60},
                                  {kTag, 60},
                                  {kBlack, 20},
                                  {kTag, 20},
                                  {kBlack, 400}}));
}

static void test_dim_carriage_body_is_ignored() {
    TagDecoder decoder = trainedDecoder();
    const float body = 0.1F * kTag;
    const auto readings = decode(
        decoder, {{kBlack, 400}, {body, 200}, {0.4F * body, 60}, {body, 300}, {kBlack, 800}});
    TEST_ASSERT_EQUAL_size_t(0, readings.size());
}

static void test_echo_drop_is_reported_then_accepted() {
    TagDecoder decoder = trainedDecoder();
    const float weak = 0.1F * kTag;
    const std::vector<Segment> pause = {{kBlack, 400}};
    assertSingle(TagEvent::kIncomplete, TagOrder::kUnknown, decode(decoder, wideFirst(4, weak)));
    decode(decoder, pause);
    assertSingle(TagEvent::kIncomplete, TagOrder::kUnknown, decode(decoder, thinFirst(4, weak)));
    decode(decoder, pause);
    assertSingle(TagEvent::kPass, TagOrder::kWideFirst, decode(decoder, wideFirst(4, weak)));
}

static void test_nothing_is_reported_before_the_tag_is_known() {
    TagDecoder decoder;
    const auto readings = decode(decoder, {{kBlack, 400}, {kTag, 60}, {kBlack, 1500}});
    TEST_ASSERT_EQUAL_size_t(0, readings.size());
    TEST_ASSERT_EQUAL_FLOAT(0.0F, decoder.expectedPeak());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_classifier_ignores_speed);
    RUN_TEST(test_classifier_accepts_acceleration);
    RUN_TEST(test_classifier_refuses_ambiguous_bands);
    RUN_TEST(test_reads_both_orders_at_all_speeds);
    RUN_TEST(test_reversal_on_wide_band_is_not_a_pass);
    RUN_TEST(test_reversal_in_gap_is_not_a_pass);
    RUN_TEST(test_single_band_is_incomplete);
    RUN_TEST(test_stop_in_gap_is_reported_not_guessed);
    RUN_TEST(test_glint_beside_the_tag_is_ignored);
    RUN_TEST(test_dim_carriage_body_is_ignored);
    RUN_TEST(test_echo_drop_is_reported_then_accepted);
    RUN_TEST(test_nothing_is_reported_before_the_tag_is_known);
    return UNITY_END();
}
