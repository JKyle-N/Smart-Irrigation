#pragma once
/* =====================================================================================================================
 *  LIVE WHILE WATCHED   (23 Nov 2026; NOT FLASHED until the owner does it)
 *
 *  The owner, 23 Nov 2026: "Verify the connectivity, that the ESP1 will send almost realtime, without making it heavy
 *  work for ESP1 ... Must be realtime but possible that ESP1 can handle."
 *
 *  Until now ESP1 reported once a minute whoever was looking ("link lite", 18 Nov g, chosen while the link was failing for
 *  want of memory; the 20 Nov link fix cures that). From this build:
 *    - a website page that is open AND on screen writes irrigation/viewer/at (Firebase's own time) every 30 s;
 *    - ESP1 already reads irrigation/viewer every 6 s (for Refresh); when `at` CHANGES, someone is watching, for
 *      LW_HOLD_MS (75 s: one beat may be lost on the way);
 *    - while watched ESP1 reports every LW_PACE_IDLE_MS (10 s), every LW_PACE_BUSY_MS (15 s) while it works on a
 *      watering, and soon after its state, a pump, a forced run's countdown, a held fault or the manual hold changes
 *      (liveWatchSig: the firmware's existing push, never closer than 5 s to the last report);
 *    - nobody watching (every page closed, hidden, or the phone locked): once a minute, exactly as before.
 *  Cost while watched: 5 more reports a minute (~6.5 KB each) on the connection ESP1 already holds; nothing at all
 *  while nobody watches. Since 26 Nov 2026 (QUIET POLLS, below) the watch also sets how often ESP1 reads the nodes only
 *  an open page writes (Manual/Test, the hold-to-run buttons, "Upload from the rig").
 *
 *  Only a CHANGE of `at` counts, never its value: ESP1's clock is not Firebase's. The first read after a start only
 *  primes, so an `at` written hours ago never counts. Times are millis(); every comparison is a wrap-safe difference.
 *  Pure C++, no Arduino calls: unit-tested on a PC (test/test_live_watch).
 *  Cross-core: the firmware keeps LiveWatch on core 0 (netTask) and copies seenMs into one aligned 32-bit volatile that
 *  core 1 only reads (liveWatchOn) -- an aligned 32-bit load/store is atomic on the ESP32.
 * ===================================================================================================================== */
#include <stdint.h>

#ifndef LW_HOLD_MS
#define LW_HOLD_MS 75000UL                          // a beat counts this long (the page beats every 30 s)
#endif
#ifndef LW_PACE_IDLE_MS
#define LW_PACE_IDLE_MS 10000UL                     // the report pace while watched, idle
#endif
#ifndef LW_PACE_BUSY_MS
#define LW_PACE_BUSY_MS 15000UL                     // ...and while ESP1 works on a watering (the rig comes first)
#endif

struct LiveWatch {
  int64_t  lastAt;     // the last irrigation/viewer/at read (-1: absent)
  uint32_t seenMs;     // millis() when `at` last changed (0: nobody watching)
  bool     primed;     // a first value has been read since this start
};

// One read of irrigation/viewer/at (-1 when absent or not a whole number). `now` is millis().
static inline void liveWatchSeen(LiveWatch &w, int64_t at, uint32_t now) {
  if (w.primed && at > 0 && at != w.lastAt) w.seenMs = now ? now : 1;   // 0 means "nobody watching"
  w.primed = true;
  w.lastAt = at;
}

// Whether someone watches, from a copy of seenMs (core 1 reads the copy).
static inline bool liveWatchOn(uint32_t seenMs, uint32_t now) {
  return seenMs != 0 && (uint32_t)(now - seenMs) < LW_HOLD_MS;
}

// Core 0, every pass: forget a watch that has run out, so the 49.7-day millis() wrap can never bring it back.
static inline void liveWatchExpire(LiveWatch &w, uint32_t now) {
  if (w.seenMs && !liveWatchOn(w.seenMs, now)) w.seenMs = 0;
}

// The report pace. quietIdleMs / quietBusyMs: the pace with nobody watching (the firmware's own LINK PACE table).
static inline uint32_t liveWatchPaceMs(bool watched, bool busy, uint32_t quietIdleMs, uint32_t quietBusyMs) {
  if (watched) return busy ? LW_PACE_BUSY_MS : LW_PACE_IDLE_MS;
  return busy ? quietBusyMs : quietIdleMs;
}

/* The end of a watch (BUG FIX 2, 23 Nov 2026). A report made while watched says meta.watched = true and refreshMs = the
 * live pace (10 s). When the watch runs out, the next regular report is a quiet interval away (60 s), so for that long the
 * last report on Firebase still promised one every 10 s: a page opened 40-60 s after it showed "ESP1's reports are late"
 * (the website's late line is the report's own refreshMs + 30 s). liveWatchLapse() asks for ONE report as the watch ends,
 * so the pace on Firebase is the real one again; a new watch before it is sent cancels it (the live pace reports anyway).
 * `watched` is liveWatchOn() for this pass. Returns true on the pass where that report is due; `pending` keeps it due
 * until the caller sends it (call liveWatchLapseSent()). */
struct LiveWatchLapse { bool was; bool pending; };
static inline bool liveWatchLapse(LiveWatchLapse &l, bool watched) {
  if (l.was && !watched) l.pending = true;
  if (watched) l.pending = false;
  l.was = watched;
  return l.pending;
}
static inline void liveWatchLapseSent(LiveWatchLapse &l) { l.pending = false; }

/* QUIET POLLS (26 Nov 2026). Measured with this firmware on a PC against the website (Website_Dev\real-firmware): 56 small
 * requests a minute with nobody on the website. The owner chose "quieter while no page is open, commands stay fast".
 * Manual/Test, the hold-to-run buttons and "Upload from the rig" can only be asked for from a website page that is open
 * and on screen, and such a page beats viewer/at, so while nobody watches ESP1 reads those three nodes less often
 * (about 38 requests a minute). The command queue (emergency stop included) keeps its 3 s and viewer/at its 6 s: the beat
 * is what wakes the rest, and liveWatchStarted() has them read at once. While a page watches nothing changes.
 * A Manual/Test hold that is on, and a hold-to-run press, keep the fast pace whoever watches. A Manual/Test request left
 * in Firebase by a browser that died does not: without a new keep-alive it is never granted (webManualTick), and it
 * would otherwise keep the fast pace for good. */

// irrigation/manual: fastMs while a page watches or the hold is on, quietMs otherwise.
static inline uint32_t quietPollManualMs(bool watched, bool manualHeld, uint32_t fastMs, uint32_t quietMs) {
  return (watched || manualHeld) ? fastMs : quietMs;
}

// irrigation/testHold: holdMs during a hold-to-run, heldMs while Manual/Test is on or a press is asked for, else idleMs
// while a page watches and quietMs while nobody does.
static inline uint32_t quietPollTestHoldMs(bool watched, bool holdOn, bool manualHeld, bool pressWanted,
                                           uint32_t holdMs, uint32_t heldMs, uint32_t idleMs, uint32_t quietMs) {
  if (holdOn) return holdMs;
  if (manualHeld || pressWanted) return heldMs;
  return watched ? idleMs : quietMs;
}

// irrigation/logRequest: fastMs while a page watches, quietMs otherwise.
static inline uint32_t quietPollLogReqMs(bool watched, uint32_t fastMs, uint32_t quietMs) {
  return watched ? fastMs : quietMs;
}

/* LINK FIX 2 (2 Dec 2026): the cadence of the ONE combined request that carries all four small nodes
 * (firebasePollSmall). holdMs during a hold-to-run press, watchedMs while a page watches, quietMs while nobody does.
 * quietMs is NOT the slowest of the four quiet paces it replaces: this request also carries irrigation/viewer, so its
 * cadence IS how fast ESP1 notices a page opening. Slowing it to the manual node's 15 s would have stretched "live
 * within a few seconds" to 15 s, so quietMs stays at the old dedicated viewer poll's 6 s. 27 Nov 2026 used a flat 3 s,
 * which cost MORE while idle than the quiet polls it replaced. */
static inline uint32_t smallPollMs(bool watched, bool holdOn, uint32_t holdMs, uint32_t watchedMs, uint32_t quietMs) {
  if (holdOn) return holdMs;
  return watched ? watchedMs : quietMs;
}

// True on the one netTask pass where a watch begins: the slowed nodes are then read at once, so a page that has just
// opened is not kept waiting for the quiet interval.
struct LiveWatchStart { bool was; };
static inline bool liveWatchStarted(LiveWatchStart &s, bool watched) {
  bool started = watched && !s.was;
  s.was = watched;
  return started;
}

// What a watching page should see at once: a change in any of these is pushed. The run phase and the three pump flags
// cover a run starting, moving from stage to stage and ending; the rest are the rig's own state and its operator holds.
// acPump (AC ON, 25 Nov 2026): the AC pump ESP2 really powered (0 none, 1 transfer, 2 booster; ESP2's PUMP,<p>,ON ..
// PUMP,OFF). The stage flags above change first; the servo and the inverter take 10-30 s more, and the website says
// "the motor is now running" from this one.
static inline uint32_t liveWatchSig(uint8_t state, uint8_t runPhase, bool pumpTransfer, bool pumpBooster, bool pumpMixer,
                                    bool forceArmed, bool faultHeld, bool actuationsOff, bool manualHeld,
                                    uint8_t acPump) {
  return (uint32_t)state | ((uint32_t)runPhase << 8) |
         ((uint32_t)pumpTransfer << 16) | ((uint32_t)pumpBooster << 17) | ((uint32_t)pumpMixer << 18) |
         ((uint32_t)forceArmed << 19) | ((uint32_t)faultHeld << 20) | ((uint32_t)actuationsOff << 21) |
         ((uint32_t)manualHeld << 22) | ((uint32_t)(acPump & 3u) << 23);
}
