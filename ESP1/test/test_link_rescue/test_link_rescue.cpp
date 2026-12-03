// Host tests for include/link_rescue.h (Plan B link watchdog + the ping answer), written 23 Nov 2026 with the fix for
// Wi-Fi switched off on purpose.   pio test -e native -f test_link_rescue
#include <unity.h>
#include <stdint.h>
#include <string.h>

static uint32_t fakeNow = 0;
static uint32_t millis() { return fakeNow; }
#define LR_HOST_TEST
#include "link_rescue.h"

static const uint32_t MIN = 60UL * 1000UL;

// A fresh start, as after a power cut (the RTC values are noise until lrRtcInit() claims them).
static void powerOn(uint32_t at) {
  fakeNow = at;
  lrLastOkMs = 0; lrStartMs = 0; lrLastCheckMs = 0; lrPaused = false; lrResumedMs = 0;
  lrMagic = 0; lrInARow = 0;
}
// ESP.restart(): RAM is cleared, the RTC values stay.
static void softRestart(uint32_t at) {
  fakeNow = at;
  lrLastOkMs = 0; lrStartMs = 0; lrLastCheckMs = 0; lrPaused = false; lrResumedMs = 0;
}
// What linkRescueTick() does every loop: true when it would restart now.
static bool tick(bool idle, bool wanted) {
  if (!linkRescueDue()) return false;
  return linkRescueShouldRestart(idle, wanted);
}
// Runs the loop every second until `until`; returns the millis() of the first restart, or 0.
static uint32_t runUntil(uint32_t until, bool idle, bool wanted) {
  for (; fakeNow < until; fakeNow += 1000) if (tick(idle, wanted)) return fakeNow;
  return 0;
}

void setUp(void) { powerOn(1000); }
void tearDown(void) {}

void test_a_working_link_never_restarts(void) {
  for (uint32_t t = 1000; t < 120 * MIN; t += 3000) {
    fakeNow = t;
    linkRescueNoteOk();                                // the command poll answers every 3 s
    TEST_ASSERT_FALSE(tick(true, true));
  }
}

void test_no_firebase_for_15_min_while_idle_restarts(void) {
  uint32_t at = runUntil(30 * MIN, true, true);
  TEST_ASSERT_TRUE(at >= 1000 + LR_NO_LINK_RESTART_MS);
  TEST_ASSERT_TRUE(at <= 1000 + LR_NO_LINK_RESTART_MS + LR_CHECK_EVERY_MS + 1000);
}

void test_never_mid_run_it_waits(void) {
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(40 * MIN, false, true));
  TEST_ASSERT_TRUE(runUntil(41 * MIN, true, true) != 0);    // idle again: now
}

void test_wifi_switched_off_on_purpose_never_restarts(void) {
  // The bug: Wi-Fi off (Settings > WiFi) made firebaseWanted stay true, so ESP1 restarted itself for nothing.
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(24UL * 60UL * MIN, true, false));
}

void test_back_on_after_hours_gets_15_fresh_minutes(void) {
  fakeNow = 2000; linkRescueNoteOk();                        // it worked once, early on
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(180 * MIN, true, false));   // then Wi-Fi off for 3 hours
  uint32_t back = fakeNow;
  uint32_t at = runUntil(back + 30 * MIN, true, true);      // Wi-Fi on again, but Firebase never answers
  TEST_ASSERT_TRUE(at != 0);
  TEST_ASSERT_TRUE(at - back >= LR_NO_LINK_RESTART_MS);      // not at once: it had its 15 minutes to connect
}

void test_back_on_and_connecting_never_restarts(void) {
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(60 * MIN, true, false));
  uint32_t back = fakeNow;
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(back + 2 * MIN, true, true));
  linkRescueNoteOk();                                        // connected after 2 minutes
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(back + 10 * MIN, true, true));
}

void test_three_in_a_row_then_once_every_6_hours(void) {
  powerOn(1000);
  for (int i = 0; i < LR_MAX_IN_A_ROW; i++) {
    TEST_ASSERT_TRUE(runUntil(fakeNow + 20 * MIN, true, true) != 0);
    softRestart(1000);
  }
  // A 4th start with no success between: not after 15 min, only after 6 h of this start.
  TEST_ASSERT_EQUAL_UINT32(0, runUntil(1000 + LR_BACKOFF_MS - 1000, true, true));
  TEST_ASSERT_TRUE(runUntil(1000 + LR_BACKOFF_MS + 20000, true, true) != 0);
  // A success in between ends the streak.
  softRestart(1000);
  fakeNow = 5000; linkRescueNoteOk();
  runUntil(25000, true, true);                               // at least one 10 s check after the success
  TEST_ASSERT_EQUAL_UINT32(0, linkRescueRestartsInARow());
}

void test_the_ping_answer(void) {
  TEST_ASSERT_TRUE(linkRescueIsPing("RECOVER", "ping"));
  TEST_ASSERT_FALSE(linkRescueIsPing("RECOVER", "normal"));
  TEST_ASSERT_FALSE(linkRescueIsPing("REBOOT", "ping"));
  TEST_ASSERT_FALSE(linkRescueIsPing(nullptr, "ping"));
  char out[48];
  linkRescuePong(out, sizeof(out), "IDLE_STATE", "held", 16372, 10041);
  TEST_ASSERT_EQUAL_STRING("pong|IDLE_STATE|held|16372|10041", out);
  linkRescuePong(out, sizeof(out), "RECOVERY_STATE (ACTUATIONS OFF)", "revoked", 4294967295UL, 4294967UL);
  TEST_ASSERT_TRUE(strlen(out) <= 47);                       // always fits FirebaseCommandStatus.detail
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_working_link_never_restarts);
  RUN_TEST(test_no_firebase_for_15_min_while_idle_restarts);
  RUN_TEST(test_never_mid_run_it_waits);
  RUN_TEST(test_wifi_switched_off_on_purpose_never_restarts);
  RUN_TEST(test_back_on_after_hours_gets_15_fresh_minutes);
  RUN_TEST(test_back_on_and_connecting_never_restarts);
  RUN_TEST(test_three_in_a_row_then_once_every_6_hours);
  RUN_TEST(test_the_ping_answer);
  return UNITY_END();
}
