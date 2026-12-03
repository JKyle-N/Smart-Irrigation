// Host tests for include/live_watch.h (23 Nov 2026): when a website page counts as watching, the report pace that
// follows, and what is pushed at once.   pio test -e native -f test_live_watch
#include <unity.h>
#include "live_watch.h"

void setUp(void) {}
void tearDown(void) {}

static LiveWatch fresh() { LiveWatch w = { -1, 0, false }; return w; }

void test_the_first_read_after_a_start_only_primes(void) {
  LiveWatch w = fresh();
  liveWatchSeen(w, 1795009614437LL, 5000);             // an `at` from hours ago, read at boot
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 5000));
  liveWatchSeen(w, 1795009614437LL, 11000);            // the same value again: still nobody
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 11000));
}

void test_a_new_beat_means_watched_for_75_s(void) {
  LiveWatch w = fresh();
  liveWatchSeen(w, 1000, 5000);
  liveWatchSeen(w, 31000, 11000);                      // the page beat: `at` changed
  TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, 11000));
  TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, 11000 + LW_HOLD_MS - 1));
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 11000 + LW_HOLD_MS));
  liveWatchSeen(w, 31000, 40000);                      // no new beat: the hold is NOT renewed
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 11000 + LW_HOLD_MS));
}

void test_beats_every_30_s_keep_it_watched(void) {
  LiveWatch w = fresh();
  uint32_t now = 1000;
  liveWatchSeen(w, 1, now);
  int64_t at = 100;
  for (int i = 0; i < 20; i++) {                       // 10 minutes, a poll every 6 s, a beat every 30 s
    for (int k = 0; k < 5; k++) {
      now += 6000;
      if (k == 0) at += 30000;
      liveWatchSeen(w, at, now);
      liveWatchExpire(w, now);
      TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, now));
    }
  }
  // The page goes away: watched for at most 75 s after the last beat ESP1 saw.
  uint32_t last = w.seenMs;
  now = last + LW_HOLD_MS;
  liveWatchSeen(w, at, now);
  liveWatchExpire(w, now);
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, now));
  TEST_ASSERT_EQUAL_UINT32(0, w.seenMs);               // forgotten, so the millis() wrap can't revive it
}

void test_a_missing_or_bad_at_never_counts(void) {
  LiveWatch w = fresh();
  liveWatchSeen(w, -1, 1000);                          // absent
  liveWatchSeen(w, -1, 7000);
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 7000));
  liveWatchSeen(w, 0, 13000);                          // nonsense
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, 13000));
  liveWatchSeen(w, 5000, 19000);                       // a real beat after an absent one counts
  TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, 19000));
}

void test_works_across_the_millis_wrap(void) {
  LiveWatch w = fresh();
  uint32_t nearWrap = 0xFFFFFFFFUL - 10000UL;
  liveWatchSeen(w, 1, nearWrap - 6000);
  liveWatchSeen(w, 2, nearWrap);
  TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, nearWrap));
  TEST_ASSERT_TRUE(liveWatchOn(w.seenMs, 20000));       // millis() wrapped 30 s after the beat
  TEST_ASSERT_FALSE(liveWatchOn(w.seenMs, (uint32_t)(nearWrap + LW_HOLD_MS)));
  LiveWatch z = fresh();
  liveWatchSeen(z, 1, 0xFFFFFFFFUL);
  liveWatchSeen(z, 2, 0);                              // a beat seen exactly at millis() == 0 still counts
  TEST_ASSERT_TRUE(liveWatchOn(z.seenMs, 10));
  TEST_ASSERT_FALSE(liveWatchOn(0, 10));               // 0 = nobody, whatever the time
}

void test_the_pace(void) {
  TEST_ASSERT_EQUAL_UINT32(60000, liveWatchPaceMs(false, false, 60000, 60000));   // nobody watching: as before
  TEST_ASSERT_EQUAL_UINT32(60000, liveWatchPaceMs(false, true, 60000, 60000));
  TEST_ASSERT_EQUAL_UINT32(LW_PACE_IDLE_MS, liveWatchPaceMs(true, false, 60000, 60000));
  TEST_ASSERT_EQUAL_UINT32(LW_PACE_BUSY_MS, liveWatchPaceMs(true, true, 60000, 60000));
  TEST_ASSERT_TRUE(LW_PACE_IDLE_MS <= LW_PACE_BUSY_MS);                           // the rig comes first while busy
  TEST_ASSERT_TRUE(LW_HOLD_MS > 2UL * 30000UL);                                   // one lost beat doesn't end it
}

void test_what_is_pushed_at_once(void) {
  uint32_t idle = liveWatchSig(1, 0, false, false, false, false, false, false, false, 0);
  TEST_ASSERT_EQUAL_UINT32(idle, liveWatchSig(1, 0, false, false, false, false, false, false, false, 0));
  TEST_ASSERT_NOT_EQUAL(idle, liveWatchSig(2, 0, false, false, false, false, false, false, false, 0));   // state
  TEST_ASSERT_NOT_EQUAL(idle, liveWatchSig(1, 2, false, false, false, false, false, false, false, 0));   // run phase
  uint32_t seen[11];
  seen[0] = liveWatchSig(1, 0, true, false, false, false, false, false, false, 0);    // each flag on its own bit
  seen[1] = liveWatchSig(1, 0, false, true, false, false, false, false, false, 0);
  seen[2] = liveWatchSig(1, 0, false, false, true, false, false, false, false, 0);
  seen[3] = liveWatchSig(1, 0, false, false, false, true, false, false, false, 0);
  seen[4] = liveWatchSig(1, 0, false, false, false, false, true, false, false, 0);
  seen[5] = liveWatchSig(1, 0, false, false, false, false, false, true, false, 0);
  seen[6] = liveWatchSig(1, 0, false, false, false, false, false, false, true, 0);
  seen[7] = liveWatchSig(255, 255, false, false, false, false, false, false, false, 0);
  seen[8] = idle;
  seen[9]  = liveWatchSig(1, 0, false, false, false, false, false, false, false, 1);   // AC ON: the transfer pump
  seen[10] = liveWatchSig(1, 0, false, false, false, false, false, false, false, 2);   // ...the booster pump
  for (int i = 0; i < 11; i++)
    for (int j = i + 1; j < 11; j++) TEST_ASSERT_NOT_EQUAL(seen[i], seen[j]);
}

// AC ON (25 Nov 2026): the moment ESP2 really powers an AC pump is pushed on its own, even though the stage flag that
// asked for it changed 10-30 s earlier; and the AC bits never reach the bits below them.
void test_ac_pump_on_is_pushed_on_its_own(void) {
  uint32_t starting = liveWatchSig(3, 2, true, false, false, false, false, false, false, 0);   // stage: Transfer Water
  uint32_t running  = liveWatchSig(3, 2, true, false, false, false, false, false, false, 1);   // PUMP,TRANSFER,ON
  TEST_ASSERT_NOT_EQUAL(starting, running);
  TEST_ASSERT_EQUAL_UINT32(starting, running & ~(3u << 23));
  TEST_ASSERT_EQUAL_UINT32(liveWatchSig(3, 2, true, false, false, false, false, false, false, 3) & (3u << 23), 3u << 23);
  TEST_ASSERT_EQUAL_UINT32(liveWatchSig(3, 2, true, false, false, false, false, false, false, 7) & ~(3u << 23), starting);
}

// BUG FIX 2 (23 Nov 2026): one report as a watch ends, so Firebase stops promising the live pace.
void test_one_report_when_the_watch_ends(void) {
  LiveWatchLapse l = { false, false };
  TEST_ASSERT_FALSE(liveWatchLapse(l, false));          // after a start, nobody watching: nothing
  TEST_ASSERT_FALSE(liveWatchLapse(l, false));
  TEST_ASSERT_FALSE(liveWatchLapse(l, true));           // watched: the live pace reports anyway
  TEST_ASSERT_FALSE(liveWatchLapse(l, true));
  TEST_ASSERT_TRUE(liveWatchLapse(l, false));           // the watch ran out: one report is due
  TEST_ASSERT_TRUE(liveWatchLapse(l, false));           // ...and stays due until it is sent (a report < 5 s ago waits)
  liveWatchLapseSent(l);
  TEST_ASSERT_FALSE(liveWatchLapse(l, false));          // sent once, never again while nobody watches
  TEST_ASSERT_FALSE(liveWatchLapse(l, false));
}

void test_a_new_watch_cancels_the_end_report(void) {
  LiveWatchLapse l = { false, false };
  liveWatchLapse(l, true);
  TEST_ASSERT_TRUE(liveWatchLapse(l, false));           // ran out, not yet sent...
  TEST_ASSERT_FALSE(liveWatchLapse(l, true));           // ...a page beats again first: not needed any more
  TEST_ASSERT_FALSE(liveWatchLapse(l, true));
  TEST_ASSERT_TRUE(liveWatchLapse(l, false));           // the next end is reported again
}

// With the real rule: a page beats every 30 s for 2 minutes and goes away; exactly one end report, 75 s after its last beat.
void test_the_end_report_follows_the_hold(void) {
  LiveWatch w = fresh();
  LiveWatchLapse l = { false, false };
  int ends = 0; uint32_t endAt = 0;
  int64_t at = 1;
  uint32_t lastBeatSeen = 0;
  for (uint32_t now = 1000; now < 400000; now += 500) {    // netTask passes every 500 ms
    if (now % 6000 == 1000) {                               // the viewer poll every 6 s
      if (now <= 121000 && (now - 1000) % 30000 == 0) at += 30000;   // a beat every 30 s for 2 minutes
      int64_t before = w.lastAt;
      liveWatchSeen(w, at, now);
      if (w.primed && at != before && before != -1) lastBeatSeen = now;
    }
    liveWatchExpire(w, now);
    if (liveWatchLapse(l, liveWatchOn(w.seenMs, now))) { ends++; endAt = now; liveWatchLapseSent(l); }
  }
  TEST_ASSERT_EQUAL_INT(1, ends);
  TEST_ASSERT_EQUAL_UINT32(lastBeatSeen + LW_HOLD_MS, endAt);
}

// QUIET POLLS (26 Nov 2026): what each slowed node is read at.
void test_quiet_poll_manual(void) {
  TEST_ASSERT_EQUAL_UINT32(3000, quietPollManualMs(true, false, 3000, 15000));     // a page watches
  TEST_ASSERT_EQUAL_UINT32(3000, quietPollManualMs(false, true, 3000, 15000));     // the hold is on: keep-alives, release
  TEST_ASSERT_EQUAL_UINT32(15000, quietPollManualMs(false, false, 3000, 15000));   // nobody (a dead browser's request too)
}

void test_quiet_poll_test_hold(void) {
  // a hold-to-run under way: 1 s, whoever watches
  TEST_ASSERT_EQUAL_UINT32(1000, quietPollTestHoldMs(false, true, true, true, 1000, 3000, 15000, 30000));
  TEST_ASSERT_EQUAL_UINT32(1000, quietPollTestHoldMs(true, true, false, false, 1000, 3000, 15000, 30000));
  // Manual/Test on, or a press asked for: 3 s
  TEST_ASSERT_EQUAL_UINT32(3000, quietPollTestHoldMs(false, false, true, false, 1000, 3000, 15000, 30000));
  TEST_ASSERT_EQUAL_UINT32(3000, quietPollTestHoldMs(false, false, false, true, 1000, 3000, 15000, 30000));
  // nothing on: 15 s while a page watches (as since 20 Nov), 30 s while nobody does
  TEST_ASSERT_EQUAL_UINT32(15000, quietPollTestHoldMs(true, false, false, false, 1000, 3000, 15000, 30000));
  TEST_ASSERT_EQUAL_UINT32(30000, quietPollTestHoldMs(false, false, false, false, 1000, 3000, 15000, 30000));
}

void test_quiet_poll_log_request(void) {
  TEST_ASSERT_EQUAL_UINT32(30000, quietPollLogReqMs(true, 30000, 60000));
  TEST_ASSERT_EQUAL_UINT32(60000, quietPollLogReqMs(false, 30000, 60000));
}

// LINK FIX 2 (2 Dec 2026): the ONE combined request's cadence. The hold beats everything, then watched, then quiet.
void test_small_poll_cadence(void) {
  TEST_ASSERT_EQUAL_UINT32(3000, smallPollMs(true,  false, 1000, 3000, 6000));   // a page watches
  TEST_ASSERT_EQUAL_UINT32(6000, smallPollMs(false, false, 1000, 3000, 6000));   // nobody does
  TEST_ASSERT_EQUAL_UINT32(1000, smallPollMs(false, true,  1000, 3000, 6000));   // a hold-to-run press
  TEST_ASSERT_EQUAL_UINT32(1000, smallPollMs(true,  true,  1000, 3000, 6000));   // the hold wins over watched
}

/* The quiet cadence must not be slower than the viewer poll it replaced, or ESP1 notices a page opening later than it
 * used to. This is the one number that would silently undo "live 3-7 s after the page opened" (AFTER_FLASHING.txt
 * step 4), so it is pinned here rather than left to a comment. 15 s -- the manual node's quiet pace, and the obvious
 * thing to reach for -- would be a regression. */
void test_the_combined_quiet_pace_still_spots_a_page_opening(void) {
  const uint32_t OLD_VIEWER_POLL_MS = 6000;
  TEST_ASSERT_TRUE(smallPollMs(false, false, 1000, 3000, 6000) <= OLD_VIEWER_POLL_MS);
  TEST_ASSERT_TRUE(smallPollMs(false, false, 1000, 3000, 15000) > OLD_VIEWER_POLL_MS);   // what NOT to use
  // While a page watches it must be at least as fast as the old dedicated polls were (3 s, the command pace).
  TEST_ASSERT_TRUE(smallPollMs(true, false, 1000, 3000, 6000) <= 3000);
}

void test_a_watch_start_is_seen_once(void) {
  LiveWatchStart s = { false };
  TEST_ASSERT_FALSE(liveWatchStarted(s, false));
  TEST_ASSERT_TRUE(liveWatchStarted(s, true));
  TEST_ASSERT_FALSE(liveWatchStarted(s, true));         // the same watch
  TEST_ASSERT_FALSE(liveWatchStarted(s, false));        // it ended
  TEST_ASSERT_TRUE(liveWatchStarted(s, true));          // a new one
}

// netTask's schedule as main.cpp runs it: a pass every 500 ms; at the top of a pass the watch is expired and a new one
// noticed; then Manual/Test, the hold-to-run node, irrigation/viewer (every 6 s, always) and "Upload from the rig", each
// read when its interval has passed or at once after a watch began. Nobody for 10 minutes, then a page opens and stays.
void test_quiet_polls_schedule(void) {
  LiveWatch w = fresh();
  LiveWatchStart started = { false };
  uint32_t lastManual = 0, lastHold = 0, lastLog = 0, lastView = 0;
  bool nowManual = false, nowLog = false;
  int manualQ = 0, holdQ = 0, logQ = 0, manualW = 0, holdW = 0, logW = 0;
  const uint32_t OPEN = 600000;
  uint32_t watchFrom = 0, manualAfter = 0, logAfter = 0;
  int64_t at = 5;                                          // an old beat left in Firebase
  for (uint32_t now = 500; now <= 1200000; now += 500) {
    if (now >= OPEN && (now - OPEN) % 30000 == 0) at = 1795000000000LL + now;   // the page beats: at once, every 30 s
    liveWatchExpire(w, now);
    bool watched = liveWatchOn(w.seenMs, now);
    if (liveWatchStarted(started, watched)) { nowManual = true; nowLog = true; }
    bool quietWin = now >= 60000 && now < OPEN, watchWin = now >= 700000;
    if (nowManual || now - lastManual >= quietPollManualMs(watched, false, 3000, 15000)) {
      nowManual = false; lastManual = now;
      if (quietWin) manualQ++;
      if (watchWin) manualW++;
      if (watched && !manualAfter) manualAfter = now;
    }
    if (now - lastHold >= quietPollTestHoldMs(watched, false, false, false, 1000, 3000, 15000, 30000)) {
      lastHold = now;
      if (quietWin) holdQ++;
      if (watchWin) holdW++;
    }
    if (now - lastView >= 6000) {
      lastView = now;
      bool before = liveWatchOn(w.seenMs, now);
      liveWatchSeen(w, at, now);
      if (!before && liveWatchOn(w.seenMs, now) && !watchFrom) watchFrom = now;
    }
    if (nowLog || now - lastLog >= quietPollLogReqMs(watched, 30000, 60000)) {
      nowLog = false; lastLog = now;
      if (quietWin) logQ++;
      if (watchWin) logW++;
      if (watched && !logAfter) logAfter = now;
    }
  }
  // nobody watching (9 minutes): Manual/Test every 15 s, the buttons every 30 s, "Upload from the rig" every 60 s
  TEST_ASSERT_EQUAL_INT(36, manualQ);
  TEST_ASSERT_EQUAL_INT(18, holdQ);
  TEST_ASSERT_EQUAL_INT(9, logQ);
  // a page on screen (500 s): every 3 s, 15 s and 30 s, as before 26 Nov
  TEST_ASSERT_INT_WITHIN(1, 167, manualW);
  TEST_ASSERT_INT_WITHIN(1, 34, holdW);
  TEST_ASSERT_INT_WITHIN(1, 17, logW);
  // the page's first beat is seen within one viewer poll, and the slowed nodes are read on the very next pass
  TEST_ASSERT_TRUE(watchFrom >= OPEN && watchFrom - OPEN <= 6000);
  TEST_ASSERT_EQUAL_UINT32(watchFrom + 500, manualAfter);
  TEST_ASSERT_EQUAL_UINT32(watchFrom + 500, logAfter);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_quiet_poll_manual);
  RUN_TEST(test_quiet_poll_test_hold);
  RUN_TEST(test_quiet_poll_log_request);
  RUN_TEST(test_small_poll_cadence);
  RUN_TEST(test_the_combined_quiet_pace_still_spots_a_page_opening);
  RUN_TEST(test_a_watch_start_is_seen_once);
  RUN_TEST(test_quiet_polls_schedule);
  RUN_TEST(test_the_first_read_after_a_start_only_primes);
  RUN_TEST(test_a_new_beat_means_watched_for_75_s);
  RUN_TEST(test_beats_every_30_s_keep_it_watched);
  RUN_TEST(test_a_missing_or_bad_at_never_counts);
  RUN_TEST(test_works_across_the_millis_wrap);
  RUN_TEST(test_the_pace);
  RUN_TEST(test_what_is_pushed_at_once);
  RUN_TEST(test_ac_pump_on_is_pushed_on_its_own);
  RUN_TEST(test_one_report_when_the_watch_ends);
  RUN_TEST(test_a_new_watch_cancels_the_end_report);
  RUN_TEST(test_the_end_report_follows_the_hold);
  return UNITY_END();
}
