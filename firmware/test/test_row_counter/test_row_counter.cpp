#include <unity.h>

#include "row_counter.h"

using tracking::Alert;
using tracking::Direction;
using tracking::RowCounter;

namespace {

constexpr Direction kRight = Direction::kLeftToRight;
constexpr Direction kLeft = Direction::kRightToLeft;

void assertState(const RowCounter& counter, uint32_t row, Alert alert) {
    TEST_ASSERT_EQUAL_UINT32(row, counter.row());
    TEST_ASSERT_EQUAL(static_cast<int>(alert), static_cast<int>(counter.alert()));
}

}  // namespace

void setUp() {}
void tearDown() {}

static void test_each_pass_is_a_row() {
    RowCounter counter;
    TEST_ASSERT_FALSE(counter.lastDirection().has_value());
    counter.onPass(kRight);
    counter.onPass(kLeft);
    counter.onPass(kRight);
    assertState(counter, 3, Alert::kNone);
    TEST_ASSERT_TRUE(counter.lastDirection() == kRight);
}

static void test_same_direction_twice_raises_an_alert() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.onPass(kRight);
    assertState(counter, 2, Alert::kMissedPass);  // Signalé, pas corrigé d'office.
    counter.onPass(kLeft);
    assertState(counter, 3, Alert::kMissedPass);  // Reste jusqu'à vérification.
    counter.correct(+1);
    assertState(counter, 4, Alert::kNone);
}

static void test_incomplete_reading_is_never_counted() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.onIncompleteReading();
    assertState(counter, 1, Alert::kUncertainReading);
}

static void test_normal_alternation_explains_one_incomplete_reading() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.onIncompleteReading();
    counter.onPass(kLeft);
    assertState(counter, 2, Alert::kNone);
}

static void test_incomplete_reading_that_was_a_pass_is_flagged() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.onIncompleteReading();
    counter.onPass(kRight);
    assertState(counter, 2, Alert::kMissedPass);
}

static void test_two_incomplete_readings_stay_suspect() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.onIncompleteReading();
    counter.onIncompleteReading();
    counter.onPass(kLeft);  // Alterne, mais deux passages ont pu être perdus.
    assertState(counter, 2, Alert::kMissedPass);
}

static void test_correction_never_goes_below_zero() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.correct(-1);
    assertState(counter, 0, Alert::kNone);
    counter.correct(-5);
    assertState(counter, 0, Alert::kNone);
}

static void test_correction_does_not_change_direction() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.correct(+1);
    counter.onPass(kLeft);
    assertState(counter, 3, Alert::kNone);
}

static void test_reset_forgets_the_side() {
    RowCounter counter;
    counter.onPass(kRight);
    counter.reset(120);
    assertState(counter, 120, Alert::kNone);
    counter.onPass(kRight);
    assertState(counter, 121, Alert::kNone);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_each_pass_is_a_row);
    RUN_TEST(test_same_direction_twice_raises_an_alert);
    RUN_TEST(test_incomplete_reading_is_never_counted);
    RUN_TEST(test_normal_alternation_explains_one_incomplete_reading);
    RUN_TEST(test_incomplete_reading_that_was_a_pass_is_flagged);
    RUN_TEST(test_two_incomplete_readings_stay_suspect);
    RUN_TEST(test_correction_never_goes_below_zero);
    RUN_TEST(test_correction_does_not_change_direction);
    RUN_TEST(test_reset_forgets_the_side);
    return UNITY_END();
}
