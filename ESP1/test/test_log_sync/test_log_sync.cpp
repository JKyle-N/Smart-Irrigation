// Host tests for include/log_sync.h (ESP1 Plan B, 19 Nov 2026): when today's SD log goes to the website by itself, and
// where an append sync carries on from the website's copy.   pio test -e native -f test_log_sync
#include <unity.h>
#include "log_sync.h"

void setUp(void) {}
void tearDown(void) {}

static const uint32_t MIN = 60UL * 1000UL;

void test_first_sync_waits_after_a_start(void) {
  LogSyncState s = {};
  TEST_ASSERT_FALSE(logSyncDue(s, 0));
  TEST_ASSERT_FALSE(logSyncDue(s, 4 * MIN));
  TEST_ASSERT_TRUE(logSyncDue(s, 5 * MIN));
}

void test_hourly(void) {
  LogSyncState s = {};
  logSyncStarted(s, 10 * MIN);
  TEST_ASSERT_FALSE(logSyncDue(s, 10 * MIN + 59 * MIN));
  TEST_ASSERT_TRUE(logSyncDue(s, 10 * MIN + 60 * MIN));
}

void test_event_brings_it_forward_but_not_too_close(void) {
  LogSyncState s = {};
  logSyncStarted(s, 100 * MIN);
  logSyncNoteEvent(s, 102 * MIN);                       // a run's receipt 2 min after the last sync
  TEST_ASSERT_FALSE(logSyncDue(s, 105 * MIN));          // 3 min after the event, but only 5 since the last sync
  TEST_ASSERT_FALSE(logSyncDue(s, 114 * MIN));
  TEST_ASSERT_TRUE(logSyncDue(s, 115 * MIN));           // 15 min since the last sync, 13 after the event
  logSyncStarted(s, 115 * MIN);
  TEST_ASSERT_FALSE(s.event);                           // the event is used up
  TEST_ASSERT_FALSE(logSyncDue(s, 140 * MIN));
}

void test_event_waits_for_the_runs_last_lines(void) {
  LogSyncState s = {};
  logSyncStarted(s, 0);
  logSyncNoteEvent(s, 40 * MIN);
  TEST_ASSERT_FALSE(logSyncDue(s, 42 * MIN));           // 2 min after the event
  TEST_ASSERT_TRUE(logSyncDue(s, 43 * MIN));            // 3 min after it
}

void test_failed_sync_retries_in_15_minutes(void) {
  LogSyncState s = {};
  logSyncStarted(s, 200 * MIN);
  logSyncFailed(s, 201 * MIN);
  TEST_ASSERT_FALSE(logSyncDue(s, 215 * MIN));
  TEST_ASSERT_TRUE(logSyncDue(s, 216 * MIN));
}

void test_millis_wrap(void) {
  LogSyncState s = {};
  const uint32_t nearWrap = 0xFFFFFFFFUL - 10 * MIN;
  logSyncStarted(s, nearWrap);
  TEST_ASSERT_FALSE(logSyncDue(s, nearWrap + 30 * MIN));   // wraps past 0
  TEST_ASSERT_TRUE(logSyncDue(s, nearWrap + 60 * MIN));
}

void test_resume_points(void) {
  unsigned long piece = 0, off = 0;
  const unsigned long P = 6144;
  // A copy of 3 full pieces and a short one (20000 B): the short one again, then on.
  TEST_ASSERT_TRUE(logSyncResumeAt(20000, 4, P, 26000, &piece, &off));
  TEST_ASSERT_EQUAL_UINT32(3, piece);
  TEST_ASSERT_EQUAL_UINT32(3 * P, off);
  // Exactly whole pieces: carry on with the next one.
  TEST_ASSERT_TRUE(logSyncResumeAt(2 * P, 2, P, 3 * P, &piece, &off));
  TEST_ASSERT_EQUAL_UINT32(2, piece);
  TEST_ASSERT_EQUAL_UINT32(2 * P, off);
  // Nothing new: nothing to send, only the index.
  TEST_ASSERT_TRUE(logSyncResumeAt(20000, 4, P, 20000, &piece, &off));
  TEST_ASSERT_EQUAL_UINT32(4, piece);
  TEST_ASSERT_EQUAL_UINT32(20000, off);
  // An empty copy: from the start.
  TEST_ASSERT_TRUE(logSyncResumeAt(0, 0, P, 500, &piece, &off));
  TEST_ASSERT_EQUAL_UINT32(0, piece);
  TEST_ASSERT_EQUAL_UINT32(0, off);
}

void test_copies_that_cant_be_carried_on(void) {
  unsigned long piece = 99, off = 99;
  const unsigned long P = 6144;
  TEST_ASSERT_FALSE(logSyncResumeAt(-1, -1, P, 1000, &piece, &off));      // no copy
  TEST_ASSERT_FALSE(logSyncResumeAt(30000, 5, P, 20000, &piece, &off));   // longer than the file (a different day's file?)
  TEST_ASSERT_FALSE(logSyncResumeAt(20000, 2, P, 30000, &piece, &off));   // 12 KB pieces (before 17 Nov evening)
  TEST_ASSERT_FALSE(logSyncResumeAt(20000, 4, 0, 30000, &piece, &off));   // no piece size
  TEST_ASSERT_EQUAL_UINT32(99, piece);                                     // untouched when refused
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_first_sync_waits_after_a_start);
  RUN_TEST(test_hourly);
  RUN_TEST(test_event_brings_it_forward_but_not_too_close);
  RUN_TEST(test_event_waits_for_the_runs_last_lines);
  RUN_TEST(test_failed_sync_retries_in_15_minutes);
  RUN_TEST(test_millis_wrap);
  RUN_TEST(test_resume_points);
  RUN_TEST(test_copies_that_cant_be_carried_on);
  return UNITY_END();
}
