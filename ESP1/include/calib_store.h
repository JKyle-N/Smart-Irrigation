#pragma once
/* =====================================================================================================================
 *  CALIBRATION BACKUP   (2 Dec 2026)
 *
 *  The owner, 2 Dec 2026: "the data of it is crucial. Could it be possible for the data be safely stored in the SD or
 *  firebase just incase one wrong erase flash could ruin calibration work".
 *
 *  What is at stake. A column's water calibration costs a morning of measurements (k0 and p_FC,
 *  Moisture_Water_Budget_Calibration.docx sections 4-5) and then a week or more of the rig's own learning on top.
 *  All of it lives in NVS, and `esptool erase_flash` wipes NVS without warning -- the same command CLAUDE.md already
 *  forbids on this board because NVS also holds the SMS-provisioned Firebase credentials. One wrong command and the
 *  calibration work is gone with no way back.
 *
 *  So every change is written THREE places, and this header is the format and the policy:
 *    1. NVS           -- the live copy, read at boot. Lost to erase_flash.
 *    2. the SD card    -- /CALIB.CSV, an APPEND-ONLY journal. erase_flash does not touch the card, so this is what
 *                         a wipe is actually recovered from, and it needs no network.
 *    3. Firebase       -- the report already carries every field (sensors.zones.<tag>.learn*), so the cloud always
 *                         holds a current copy that can be read off the dashboard and typed back in. The rig cannot
 *                         restore from it by itself: the rules give the device uid .write on irrigation/live but not
 *                         .read, by design. Automatic cloud restore would need one additive rules line.
 *
 *  WHY APPEND-ONLY. Rewriting one small file in place is the obvious design and the wrong one: a power cut partway
 *  through leaves a half-written file, and that file was the only copy. Appending means a torn write can only damage
 *  the LAST line, which then fails its checksum and is skipped -- the previous good record is still there, intact,
 *  a few bytes earlier. It also leaves the whole history on the card for the thesis, at about 60 bytes per accepted
 *  sample (two a day is ~44 KB a year, which is nothing).
 *
 *  One line per column per save:
 *      CAL,1,A,0.250,75,7.500,25.000,5,20261202,*7F
 *      |   | |  |    |   |     |     | |        checksum of everything before the '*'
 *      |   | |  |    |   |     |     | the day it was written (YYYYMMDD, 0 when the clock is not trusted)
 *      |   | |  |    |   |     |     accepted samples
 *      |   | |  |    |   |     Sum(rise*rise)
 *      |   | |  |    |   Sum(litres*rise)
 *      |   | |  |    field capacity, probe %
 *      |   | |  k0, litres per moisture point
 *      |   | the column
 *      |   format version: refuse anything newer, so a downgrade cannot misread a future format
 *      the record marker
 *
 *  Pure C++ -- no Arduino, no SD, no clock of its own. The firmware owns the file and the clock; this owns the
 *  format, the validation and the "which copy wins" decision, and is unit-tested on a PC (test/test_calib_store).
 * ===================================================================================================================== */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define CALIB_FMT_VERSION 1
#define CALIB_LINE_MAX    96      // the longest line this format can produce, plus room
#define CALIB_PATH        "/CALIB.CSV"

/* A hard ceiling on how many lines the boot-time read will walk. At roughly two records a day per column the real
 * file reaches a few thousand lines in years, so this is never met in practice -- it exists so that a damaged card
 * which reports data it cannot deliver can only delay the boot, never hang it. The reader pairs it with a
 * no-progress check, because a cap alone would not stop a read that returns nothing while the file position stays
 * put. The whole file is read rather than its tail: the newest record per column is what matters, and a column
 * calibrated once a year ago must not be missed because busier columns pushed it out of a tail window. */
#define CALIB_MAX_LINES   50000u

/* Plausibility bounds. These are not style checks: a record outside them has been corrupted, and restoring it would
 * put a wrong number in charge of how much water the plants get. k0 above 5 L per moisture point would mean a column
 * needing 250 L to go from dry to field capacity; the tank holds 17. */
#define CALIB_K0_MAX      5.0f
#define CALIB_SUM_MAX     1.0e9f

struct CalibRecord {
  char     tag;        // 'A' / 'B' / 'C'
  float    k0;         // litres per moisture point, hand measured
  int16_t  fcPct;      // field capacity, probe % (-1 = unknown)
  float    sVp, sPP;   // the learner's two accumulators
  uint16_t n;          // accepted samples
  uint32_t day;        // YYYYMMDD when written, 0 if the clock was not trusted
};

static inline void calibClear(CalibRecord &r) {
  r.tag = '?'; r.k0 = 0.0f; r.fcPct = -1; r.sVp = 0.0f; r.sPP = 0.0f; r.n = 0; r.day = 0;
}

/* Is this a record worth acting on? A record with no k0 is not corrupt, but it carries nothing to restore, so it is
 * never written and never chosen (see calibWorthSaving). NaN fails every comparison including against itself, which
 * is what the first two tests rely on. */
static inline bool calibRecordOk(const CalibRecord &r) {
  if (r.tag < 'A' || r.tag > 'Z')                       return false;
  if (!(r.k0 == r.k0) || !(r.sVp == r.sVp) || !(r.sPP == r.sPP)) return false;   // NaN
  if (r.k0 < 0.0f || r.k0 > CALIB_K0_MAX)               return false;
  if (r.fcPct < -1 || r.fcPct > 100)                    return false;
  if (r.sVp < 0.0f || r.sPP < 0.0f)                     return false;
  if (r.sVp > CALIB_SUM_MAX || r.sPP > CALIB_SUM_MAX)   return false;
  return true;
}

// Is there anything here worth writing down, or restoring? A column with no hand calibration has nothing to lose.
static inline bool calibWorthSaving(const CalibRecord &r) {
  return calibRecordOk(r) && r.k0 > 0.0f;
}

/* The checksum. A plain 8-bit sum is enough for what this has to catch -- a line cut short by a power failure, or a
 * card returning a zeroed block -- and it stays readable to a person retyping the record by hand, which a CRC
 * polynomial would not. Printed as two hex digits. */
static inline uint8_t calibSum(const char *s, size_t n) {
  uint8_t c = 0;
  for (size_t i = 0; i < n; i++) c = (uint8_t)(c + (uint8_t)s[i]);
  return c;
}

// Format one record. Returns the length written, or 0 if it would not fit or is not worth saving.
static inline size_t calibFormat(char *out, size_t cap, const CalibRecord &r) {
  if (!out || cap < CALIB_LINE_MAX || !calibWorthSaving(r)) return 0;
  int body = snprintf(out, cap, "CAL,%d,%c,%.3f,%d,%.3f,%.3f,%u,%lu,",
                      CALIB_FMT_VERSION, r.tag, (double)r.k0, (int)r.fcPct,
                      (double)r.sVp, (double)r.sPP, (unsigned)r.n, (unsigned long)r.day);
  if (body <= 0 || (size_t)body + 4 >= cap) return 0;
  int tail = snprintf(out + body, cap - (size_t)body, "*%02X", calibSum(out, (size_t)body));
  if (tail <= 0) return 0;
  return (size_t)body + (size_t)tail;
}

/* Parse one line. False on anything it does not fully trust: wrong marker, a version it was not written for, a bad
 * checksum, a short line, or a value outside the bounds above. A rejected line is never half-applied -- `out` is
 * only written on success. */
static inline bool calibParse(const char *line, CalibRecord &out) {
  if (!line) return false;
  const char *star = strrchr(line, '*');
  if (!star || star == line) return false;
  size_t bodyLen = (size_t)(star - line);
  if (bodyLen < 16 || bodyLen >= CALIB_LINE_MAX) return false;
  if (strncmp(line, "CAL,", 4) != 0) return false;

  // The checksum covers everything up to and including the comma before the '*'.
  char want[3] = { star[1], star[2], 0 };
  if (!((want[0] >= '0' && want[0] <= '9') || (want[0] >= 'A' && want[0] <= 'F'))) return false;
  if (!((want[1] >= '0' && want[1] <= '9') || (want[1] >= 'A' && want[1] <= 'F'))) return false;
  if ((uint8_t)strtol(want, NULL, 16) != calibSum(line, bodyLen)) return false;

  int      ver = 0, fc = 0;
  char     tag = 0;
  double   k0 = 0, sVp = 0, sPP = 0;
  unsigned n = 0;
  unsigned long day = 0;
  if (sscanf(line, "CAL,%d,%c,%lf,%d,%lf,%lf,%u,%lu,", &ver, &tag, &k0, &fc, &sVp, &sPP, &n, &day) != 8) return false;
  if (ver != CALIB_FMT_VERSION) return false;          // a newer format: leave it alone rather than misread it
  if (n > 0xFFFFu) return false;

  CalibRecord r;
  r.tag = tag; r.k0 = (float)k0; r.fcPct = (int16_t)fc;
  r.sVp = (float)sVp; r.sPP = (float)sPP; r.n = (uint16_t)n; r.day = (uint32_t)day;
  if (!calibRecordOk(r)) return false;
  out = r;
  return true;
}

/* Which copy wins, when flash and card disagree.
 *
 * NVS is the live copy and is trusted whenever it holds a calibration: a normal firmware upload leaves NVS alone, so
 * if k0 is there, it is current. The card is consulted only when NVS has nothing -- which is exactly the erase_flash
 * case, and the only case where restoring is both safe and necessary.
 *
 * Deliberately NOT a "newest day wins" merge. The card can outlive the board it was calibrated on: moved to another
 * rig, a newer-dated record would silently take charge of a different set of columns. Restoring only into a blank
 * flash keeps that from happening quietly, and the firmware logs and reports every restore so it cannot pass
 * unnoticed either way. */
enum CalibChoice : uint8_t {
  CALIB_KEEP_NVS = 0,   // flash holds a calibration: use it, change nothing
  CALIB_RESTORE  = 1,   // flash is blank and the card has a good record: restore it
  CALIB_NOTHING  = 2    // neither has anything: the column is uncalibrated and the learner stays dormant
};

static inline CalibChoice calibChoose(const CalibRecord &nvs, const CalibRecord &card) {
  if (calibWorthSaving(nvs))  return CALIB_KEEP_NVS;
  if (calibWorthSaving(card)) return CALIB_RESTORE;
  return CALIB_NOTHING;
}

/* Do two records hold the same calibration, as far as the journal can tell them apart?
 *
 * A record on the card has been through "%.3f", so its k0 and sums carry three decimals; the live copy in NVS has
 * the full float. Comparing them with == therefore reports a difference for any value that does not land exactly
 * on three decimals (0.2345 becomes "0.234"), and the boot-time top-up would then append an identical-looking
 * record on every single boot. Compare at the precision the file actually stores, so "the card already has this"
 * means what it says. The day is deliberately not compared: the same calibration written on a later day is still
 * the same calibration. */
static inline bool calibSameStored(const CalibRecord &a, const CalibRecord &b) {
  if (a.tag != b.tag || a.n != b.n || a.fcPct != b.fcPct) return false;
  return (int32_t)(a.k0  * 1000.0f + 0.5f) == (int32_t)(b.k0  * 1000.0f + 0.5f)
      && (int32_t)(a.sVp * 1000.0f + 0.5f) == (int32_t)(b.sVp * 1000.0f + 0.5f)
      && (int32_t)(a.sPP * 1000.0f + 0.5f) == (int32_t)(b.sPP * 1000.0f + 0.5f);
}

/* Scan one line of a journal while reading it, keeping the LAST valid record for the wanted column. Returns true
 * when this line replaced what was held, so the caller can count what it found. Written as a one-line-at-a-time
 * step so the firmware never has to hold the whole file in RAM. */
static inline bool calibScanLine(const char *line, char wantTag, CalibRecord &best, bool &found) {
  CalibRecord r;
  if (!calibParse(line, r)) return false;
  if (r.tag != wantTag) return false;
  if (!calibWorthSaving(r)) return false;
  best = r; found = true;
  return true;
}
