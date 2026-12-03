#pragma once
/* =====================================================================================================================
 *  ESP1 PLAN B -- TODAY'S SD LOG, KEPT ON THE WEBSITE BY ITSELF   (written 19 Nov 2026, NOT FLASHED)
 *
 *  The owner: "a button that downloads the logs of today without requesting any from the rig. Works like OneDrive: any
 *  changes or every 1 hr it must upload to the website and be ready to download. But make it less heavy for ESP1."
 *  Their choice: every hour, plus soon after events.
 *
 *  When (this file, pure timing, no Arduino calls, so it can be unit-tested on a PC):
 *    - every LS_EVERY_MS (1 h);
 *    - LS_AFTER_EVENT_MS (3 min) after a run's receipt or a fault, so the run's last lines are in, but never sooner than
 *      LS_MIN_GAP_MS (15 min) after the last sync;
 *    - the first one LS_FIRST_MS (5 min) after a start;
 *    - after a sync that failed, again in LS_RETRY_MS (15 min) rather than an hour.
 *    The caller adds the conditions that need the firmware: the rig idle, the live report going through, a good clock.
 *  What (main.cpp, fbLogJobStep() "append" mode): only the bytes added since the last sync. The job reads how far the
 *    website's copy reaches (logs/index/<day>.size), re-sends that copy's last, short piece and sends the new ones, so an
 *    hour costs about 45 KB in 6 KB pieces instead of the whole day again (about 1.1 MB by night). A long first copy says
 *    how far it got every LS_CHECKPOINT_PIECES pieces, so one cut short carries on from there next time.
 *  Just after midnight, yesterday's last lines go up once (the copy becomes complete, partial:false).
 * ===================================================================================================================== */
#include <stdint.h>

#ifndef LS_EVERY_MS
#define LS_EVERY_MS (60UL * 60UL * 1000UL)          // the regular sync
#endif
#ifndef LS_AFTER_EVENT_MS
#define LS_AFTER_EVENT_MS (3UL * 60UL * 1000UL)     // after a run's receipt or a fault
#endif
#ifndef LS_MIN_GAP_MS
#define LS_MIN_GAP_MS (15UL * 60UL * 1000UL)        // events never bring two syncs closer than this
#endif
#ifndef LS_FIRST_MS
#define LS_FIRST_MS (5UL * 60UL * 1000UL)           // after a start, let the link settle first
#endif
#ifndef LS_RETRY_MS
#define LS_RETRY_MS (15UL * 60UL * 1000UL)          // after a failed sync
#endif
#ifndef LS_CHECKPOINT_PIECES
#define LS_CHECKPOINT_PIECES 8                      // a long copy records its progress every 8 pieces (48 KB)
#endif

struct LogSyncState {
  uint32_t lastMs;     // millis() when the last sync started
  bool     ran;        // a sync has started since this boot
  bool     event;      // a run's receipt or a fault since then
  uint32_t eventMs;    // ...and when
};

// A run's receipt or a fault was logged (core 1, from logEvent()).
static inline void logSyncNoteEvent(LogSyncState &s, uint32_t now) { s.event = true; s.eventMs = now; }

// Whether today's log should be synced now, by the timing alone. `now` is millis(), which starts at 0 at boot.
static inline bool logSyncDue(const LogSyncState &s, uint32_t now) {
  if (!s.ran) return now >= LS_FIRST_MS;
  uint32_t since = now - s.lastMs;                   // unsigned: correct across the 49-day millis() wrap
  if (since >= LS_EVERY_MS) return true;
  return s.event && (uint32_t)(now - s.eventMs) >= LS_AFTER_EVENT_MS && since >= LS_MIN_GAP_MS;
}

// The caller started a sync of today's log.
static inline void logSyncStarted(LogSyncState &s, uint32_t now) { s.ran = true; s.lastMs = now; s.event = false; }

// The sync failed: the next one is due LS_RETRY_MS from now instead of a whole hour.
static inline void logSyncFailed(LogSyncState &s, uint32_t now) {
  s.ran = true;
  s.lastMs = now - (LS_EVERY_MS - LS_RETRY_MS);
}

// Where an append sync starts, from the website's copy: `have` bytes in `chunks` pieces of `piece` bytes each (the last
// one may be short), against `fileSize` bytes on the card. Returns false when that copy can't be carried on (none, a
// different piece size, longer than the file) and the job must start the day afresh. Otherwise *startPiece / *startOff
// say where: the copy's last piece again if it was short (it has grown since), else the next one.
static inline bool logSyncResumeAt(long have, long chunks, unsigned long piece, unsigned long fileSize,
                                   unsigned long *startPiece, unsigned long *startOff) {
  if (have < 0 || chunks < 0 || piece == 0 || (unsigned long)have > fileSize) return false;
  if ((unsigned long)chunks != ((unsigned long)have + piece - 1) / piece) return false;
  if ((unsigned long)have == fileSize) { *startPiece = (unsigned long)chunks; *startOff = fileSize; return true; }
  *startPiece = (unsigned long)have / piece;
  *startOff = *startPiece * piece;
  return true;
}
