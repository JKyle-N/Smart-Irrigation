// Host tests for include/nano_reset.h (2 Dec 2026): the three-rung Nano recovery ladder, the daily cap on hardware
// resets, and the rule that a pump running defers a reset but never parks the ladder.
//     pio test -e native -f test_nano_reset
#include <unity.h>
#include "nano_reset.h"

void setUp(void) {}
void tearDown(void) {}

// The arguments in the order the header takes them, so each test reads as one situation.
static NanoRecovery next(bool soft, bool hard, bool busy, uint32_t sinceSoft, uint32_t sinceHard, uint8_t hardToday) {
  return nanoRecoveryNext(soft, hard, busy, sinceSoft, sinceHard,
                          10000U, NANO_HW_RESET_SETTLE_MS, hardToday, NANO_HW_RESET_MAX_PER_DAY);
}

void test_a_quiet_rig_takes_the_soft_rung_first(void) {
  // Rung 2 before rung 3, always: RESET_REQ costs nothing and the Nano usually answers it.
  TEST_ASSERT_EQUAL(NANO_REC_SOFT, next(false, false, false, 0, 0, 0));
}

void test_a_pump_running_defers_instead_of_resetting(void) {
  // A reset blinds the overflow watch for the Nano's ~2 s boot; ESP2 would hold the fill as LEVEL_BLIND.
  TEST_ASSERT_EQUAL(NANO_REC_DEFER, next(false, false, true, 0, 0, 0));
  // ...and it defers the HARD rung too, not just the soft one.
  TEST_ASSERT_EQUAL(NANO_REC_DEFER, next(true, false, true, 20000, 0, 0));
}

void test_the_soft_rung_is_given_its_full_timeout(void) {
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(true, false, false, 0, 0, 0));
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(true, false, false, 9999, 0, 0));
}

void test_a_failed_soft_rung_escalates_to_hardware(void) {
  // This is the rung sec.18.9.5.1 removed and this header restores.
  TEST_ASSERT_EQUAL(NANO_REC_HARD, next(true, false, false, 10000, 0, 0));
  TEST_ASSERT_EQUAL(NANO_REC_HARD, next(true, false, false, 60000, 0, 2));
}

void test_the_hardware_rung_is_capped_per_day(void) {
  // At the cap the ladder stops escalating and lets the Major fault stand -- a rig that needs a fourth
  // hardware reset in one day has a fault a reset will not fix, and the resets would hide it.
  TEST_ASSERT_EQUAL(NANO_REC_GIVE_UP, next(true, false, false, 10000, 0, NANO_HW_RESET_MAX_PER_DAY));
  TEST_ASSERT_EQUAL(NANO_REC_GIVE_UP, next(true, false, false, 10000, 0, 99));
}

void test_the_cap_outranks_a_running_pump(void) {
  // Order matters: at the cap the answer is GIVE_UP even while busy, so the fault is raised now rather than
  // waiting for a fill to end for a reset that will never be taken.
  TEST_ASSERT_EQUAL(NANO_REC_GIVE_UP, next(true, false, true, 10000, 0, NANO_HW_RESET_MAX_PER_DAY));
}

void test_a_hardware_reset_in_flight_waits_then_gives_up(void) {
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(false, true, false, 0, 0, 1));
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(false, true, false, 0, NANO_HW_RESET_SETTLE_MS - 1, 1));
  TEST_ASSERT_EQUAL(NANO_REC_GIVE_UP, next(false, true, false, 0, NANO_HW_RESET_SETTLE_MS, 1));
}

void test_a_hardware_reset_in_flight_outranks_everything(void) {
  // Whatever else is true -- busy, soft also in flight, over the cap -- the in-flight hardware pulse is
  // judged on its own timer. Nothing may take another rung on top of it.
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(true, true, true, 999999, 0, 99));
}

void test_the_ladder_survives_the_millis_wrap(void) {
  // The caller passes a difference, so the wrap is already handled; prove the big values still read correctly.
  uint32_t sinceSoft = (uint32_t)(0x00000064UL - 0xFFFFFFC4UL);   // 100 ms after the wrap, taken 60 ms before it
  TEST_ASSERT_EQUAL(160U, sinceSoft);
  TEST_ASSERT_EQUAL(NANO_REC_WAIT, next(true, false, false, sinceSoft, 0, 0));
  uint32_t longSince = (uint32_t)(0x00002710UL - 0xFFFFFFFFUL);   // 10 s across the wrap
  TEST_ASSERT_EQUAL(NANO_REC_HARD, next(true, false, false, longSince, 0, 0));
}

void test_the_pulse_is_long_enough_for_an_atmega_but_not_a_stall(void) {
  // >2.5 us is the datasheet minimum; a pulse long enough to matter must still be far under any watchdog.
  TEST_ASSERT_GREATER_OR_EQUAL(1U, NANO_HW_RESET_PULSE_MS);
  TEST_ASSERT_LESS_THAN(100U, NANO_HW_RESET_PULSE_MS);
  // The verdict must be given time for the Nano's ~2 s boot, or every hardware reset would read as a failure.
  TEST_ASSERT_GREATER_THAN(2000U, NANO_HW_RESET_SETTLE_MS);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_quiet_rig_takes_the_soft_rung_first);
  RUN_TEST(test_a_pump_running_defers_instead_of_resetting);
  RUN_TEST(test_the_soft_rung_is_given_its_full_timeout);
  RUN_TEST(test_a_failed_soft_rung_escalates_to_hardware);
  RUN_TEST(test_the_hardware_rung_is_capped_per_day);
  RUN_TEST(test_the_cap_outranks_a_running_pump);
  RUN_TEST(test_a_hardware_reset_in_flight_waits_then_gives_up);
  RUN_TEST(test_a_hardware_reset_in_flight_outranks_everything);
  RUN_TEST(test_the_ladder_survives_the_millis_wrap);
  RUN_TEST(test_the_pulse_is_long_enough_for_an_atmega_but_not_a_stall);
  return UNITY_END();
}
