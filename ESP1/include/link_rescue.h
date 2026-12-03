#pragma once
/* =====================================================================================================================
 *  ESP1 PLAN B -- LINK RESCUE   (written 19 Nov 2026, NOT FLASHED: "to be injected soon")
 *
 *  A drop-in for any ESP1 firmware that talks to Firebase over REST (web v.3 / web v.4 and later). It touches no
 *  global of the firmware itself: the firmware includes it and calls it from three places (see README.md in this folder,
 *  "How to bind it"), so it binds to other versions by adding the same include and three short hooks.
 *
 *  What it fixes (found 19 Nov 2026, firmware 2026-11-18h):
 *   1. ESP1 can stay cut off from Firebase for good. A new secure (TLS) session needs two ~16.7 KB buffers
 *      (CONFIG_MBEDTLS_SSL_MAX_CONTENT_LEN = 16384 for both directions in Arduino core 2.0.17) plus handshake
 *      memory; the 18h build only tries one when the largest free block is >= 17,000 B. Its last report (00:18)
 *      showed 32.5 KB free with a largest block of 16,372 B and tlsSkips = 7,900, and nothing arrived after 00:19.
 *      Nothing in the firmware restarts ESP1 for that: netHealthTick() only acts when netTask STALLS, and a task
 *      that skips every request never stalls. -> LINK WATCHDOG: no Firebase success for LR_NO_LINK_RESTART_MS
 *      (15 min) while the rig is idle = restart ESP1 the firmware's own clean way, at most LR_MAX_IN_A_ROW times in
 *      a row without a success in between, then once every LR_BACKOFF_MS (6 h).
 *   2. The website's link ping (RECOVER {action:"ping"}, Website 19 Nov 2026) is refused by older builds, which
 *      already proves ESP1 is connected. -> PING ANSWER: "completed" with a short status in the detail, so the page
 *      also learns the rig's state and the Manual/Test hold without waiting for the ~5 KB report:
 *          pong|<system state>|<manual mode: idle/held/refused/revoked>|<largest free block, B>|<uptime, s>
 *      e.g. "pong|IDLE_STATE|held|16372|10041" (<= 47 chars: FirebaseCommandStatus.detail is 48 bytes).
 *      No LCD, no SD row, no event, no report: the same quiet answer as before, with data in it.
 *
 *  Cross-core: linkRescueNoteOk() is called on core 0 (netTask) and only writes one 32-bit value; everything else runs
 *  on core 1 (loop / firebaseCommandTick). A 32-bit aligned load/store is atomic on the ESP32.
 *  Settings: #define any LR_* below BEFORE including this file to change it.
 *
 *  23 Nov 2026 (bug fix): the firmware now passes firebaseWanted = false while Wi-Fi is switched off (Settings > WiFi)
 *  or has no network name, and the 15 minutes start again when Firebase is wanted again. Before, ESP1 restarted itself
 *  3 times and then every 6 h with Wi-Fi switched off on purpose, and right after Wi-Fi was switched back on it could
 *  restart before it had even reconnected (the 15 minutes were counted from the last success before Wi-Fi went off).
 *  Host-tested since then: test/test_link_rescue (define LR_HOST_TEST and a millis() before including this file).
 * ===================================================================================================================== */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#ifndef LR_HOST_TEST
#include <Arduino.h>
#include <esp_attr.h>              // RTC_NOINIT_ATTR: survives ESP.restart(), cleared by a power cut
#else
#define RTC_NOINIT_ATTR            // a PC test: plain memory (the test resets it between cases)
#endif

#ifndef LR_NO_LINK_RESTART_MS
#define LR_NO_LINK_RESTART_MS (15UL * 60UL * 1000UL)    // no Firebase success for this long, while idle -> restart
#endif
#ifndef LR_MAX_IN_A_ROW
#define LR_MAX_IN_A_ROW 3                               // rescue restarts in a row with no success in between...
#endif
#ifndef LR_BACKOFF_MS
#define LR_BACKOFF_MS (6UL * 60UL * 60UL * 1000UL)      // ...then at most one every 6 h (WiFi or Google may be down)
#endif
#ifndef LR_CHECK_EVERY_MS
#define LR_CHECK_EVERY_MS 10000UL                       // how often linkRescueDue() lets the firmware check
#endif
#ifndef LR_PING_ACTION
#define LR_PING_ACTION "ping"
#endif

// ---- state -----------------------------------------------------------------------------------------------------------
static volatile uint32_t lrLastOkMs = 0;           // millis() of the last Firebase success (core 0 writes)
static uint32_t          lrStartMs = 0;            // when the watch started (first linkRescueDue() call)
static uint32_t          lrLastCheckMs = 0;
static bool              lrPaused = false;         // Firebase wasn't wanted at the last check (Wi-Fi off, ...)
static uint32_t          lrResumedMs = 0;          // when it was wanted again (0 = never paused)
#define LR_MAGIC 0x4C524553UL                       // "LRES": the RTC values below are ours, not power-on noise
RTC_NOINIT_ATTR static uint32_t lrMagic;
RTC_NOINIT_ATTR static uint32_t lrInARow;          // rescue restarts since the last success

static inline void lrRtcInit() {
  if (lrMagic != LR_MAGIC) { lrMagic = LR_MAGIC; lrInARow = 0; }
}

// ---- hook 1 (core 0): after any Firebase request answered with HTTP 2xx ---------------------------------------------
static inline void linkRescueNoteOk() {
  uint32_t now = millis();
  lrLastOkMs = now ? now : 1;                      // 0 means "never"
}

// ---- hook 2 (core 1, loop): true about every LR_CHECK_EVERY_MS. Only then does the firmware work out "idle" and
// "Firebase configured" (one mutex take every 10 s, not every loop) and call linkRescueShouldRestart().
static inline bool linkRescueDue() {
  uint32_t now = millis();
  if (!lrStartMs) { lrStartMs = now ? now : 1; lrRtcInit(); }
  if (now - lrLastCheckMs < LR_CHECK_EVERY_MS) return false;
  lrLastCheckMs = now;
  return true;
}

// rigIdle: nothing running, armed, held or open in a menu (the firmware's own idle test, as for its NET_STALL reset).
// firebaseWanted: Firebase is switched on and has a URL, and Wi-Fi is switched on with a network to join; without it
// there is nothing to rescue.
// Returns true when ESP1 should restart now. The firmware logs it and restarts its usual way (logFlush, ESP.restart()).
static inline bool linkRescueShouldRestart(bool rigIdle, bool firebaseWanted) {
  lrRtcInit();
  uint32_t now = millis();
  uint32_t ok = lrLastOkMs;
  if (ok && lrInARow) lrInARow = 0;                 // a success: the link works, the in-a-row count starts again
  if (!firebaseWanted) { lrPaused = true; return false; }
  if (lrPaused) { lrPaused = false; lrResumedMs = now ? now : 1; }   // wanted again: the 15 minutes start now
  uint32_t since = ok ? ok : lrStartMs;             // never connected since boot: count from the start
  if (lrResumedMs && (uint32_t)(now - lrResumedMs) < (uint32_t)(now - since)) since = lrResumedMs;   // the later one
  if (now - since < LR_NO_LINK_RESTART_MS) return false;
  if (!rigIdle) return false;                       // never mid-run: it waits, and checks again in 10 s
  // Too many in a row without one success: WiFi or Google is down, and restarting won't help. Once every 6 h then.
  if (lrInARow >= LR_MAX_IN_A_ROW && now - lrStartMs < LR_BACKOFF_MS) return false;
  lrInARow++;
  return true;
}

// How many rescue restarts happened in a row before this boot (for the SD log line the firmware writes at boot).
static inline uint32_t linkRescueRestartsInARow() { lrRtcInit(); return lrInARow; }

// ---- hook 3 (core 1, firebaseCommandTick): the website's link ping -----------------------------------------------------
static inline bool linkRescueIsPing(const char *type, const char *arg) {
  return type && arg && !strcmp(type, "RECOVER") && !strcmp(arg, LR_PING_ACTION);
}

// Writes the answer's detail into out (out must hold 48 bytes for FirebaseCommandStatus.detail).
static inline void linkRescuePong(char *out, size_t size, const char *state, const char *manual,
                                  uint32_t largestBlock, uint32_t uptimeS) {
  if (!out || !size) return;
  snprintf(out, size, "pong|%s|%s|%lu|%lu", state ? state : "?", manual ? manual : "?",
           (unsigned long)largestBlock, (unsigned long)uptimeS);
}
