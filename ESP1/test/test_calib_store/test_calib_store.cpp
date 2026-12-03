// Host tests for include/calib_store.h (2 Dec 2026): the calibration backup format, its validation, and the rule
// that decides whether a card copy may take charge. The point of the whole header is that a wrong erase_flash must
// not cost a morning of measurement and a week of learning, so the tests lean on the corruption cases.
//     pio test -e native -f test_calib_store
#include <unity.h>
#include <math.h>
#include <string.h>
#include "calib_store.h"

void setUp(void) {}
void tearDown(void) {}

static CalibRecord rec(char tag = 'A', float k0 = 0.25f, int fc = 75,
                       float sVp = 7.5f, float sPP = 25.0f, uint16_t n = 5, uint32_t day = 20261202) {
  CalibRecord r; r.tag = tag; r.k0 = k0; r.fcPct = (int16_t)fc; r.sVp = sVp; r.sPP = sPP; r.n = n; r.day = day;
  return r;
}

/* ---- round trip --------------------------------------------------------------------------------------------- */

void test_a_record_survives_the_round_trip(void) {
  char line[CALIB_LINE_MAX];
  CalibRecord in = rec(), out;
  TEST_ASSERT_TRUE(calibFormat(line, sizeof(line), in) > 0);
  TEST_ASSERT_TRUE(calibParse(line, out));
  TEST_ASSERT_EQUAL('A', out.tag);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.25f, out.k0);
  TEST_ASSERT_EQUAL(75, out.fcPct);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.5f, out.sVp);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 25.0f, out.sPP);
  TEST_ASSERT_EQUAL(5, out.n);
  TEST_ASSERT_EQUAL(20261202, out.day);
}

void test_the_line_is_readable_by_a_person(void) {
  // Someone retyping this off the card or the dashboard is a supported recovery path, so the format must stay
  // legible and start with something recognisable.
  char line[CALIB_LINE_MAX];
  TEST_ASSERT_TRUE(calibFormat(line, sizeof(line), rec()) > 0);
  TEST_ASSERT_EQUAL_STRING_LEN("CAL,1,A,0.250,75,7.500,25.000,5,20261202,*", line, 41);
  TEST_ASSERT_TRUE(strlen(line) < CALIB_LINE_MAX);
}

void test_an_unknown_clock_still_writes_a_record(void) {
  // The RTC is not always trusted at boot. A record with day 0 is still worth keeping -- losing the calibration
  // because the clock was unsure would defeat the purpose.
  char line[CALIB_LINE_MAX];
  CalibRecord out;
  TEST_ASSERT_TRUE(calibFormat(line, sizeof(line), rec('B', 0.22f, 72, 0, 0, 0, 0)) > 0);
  TEST_ASSERT_TRUE(calibParse(line, out));
  TEST_ASSERT_EQUAL(0, out.day);
  TEST_ASSERT_EQUAL(0, out.n);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.22f, out.k0);
}

/* ---- corruption, which is the whole reason for the checksum ------------------------------------------------- */

void test_a_torn_last_line_is_refused(void) {
  // A power cut partway through an append. Because the journal is append-only, the previous record is still intact
  // a few bytes earlier -- but this line must be rejected, not half-read.
  char line[CALIB_LINE_MAX];
  calibFormat(line, sizeof(line), rec());
  CalibRecord out;
  for (size_t cut = 1; cut < strlen(line); cut++) {
    char partial[CALIB_LINE_MAX];
    memcpy(partial, line, cut); partial[cut] = 0;
    TEST_ASSERT_FALSE_MESSAGE(calibParse(partial, out), partial);
  }
}

void test_a_single_flipped_character_is_caught(void) {
  char line[CALIB_LINE_MAX];
  calibFormat(line, sizeof(line), rec());
  CalibRecord out;
  // Change the k0 digits without fixing the checksum: exactly the silent corruption that would put a wrong
  // number in charge of the watering.
  char *p = strstr(line, "0.250");
  TEST_ASSERT_NOT_NULL(p);
  p[2] = '9';                                    // 0.250 -> 0.950
  TEST_ASSERT_FALSE(calibParse(line, out));
}

void test_a_zeroed_or_junk_line_is_refused(void) {
  CalibRecord out;
  TEST_ASSERT_FALSE(calibParse("", out));
  TEST_ASSERT_FALSE(calibParse("CAL", out));
  TEST_ASSERT_FALSE(calibParse("CAL,1,A,", out));
  TEST_ASSERT_FALSE(calibParse("\x00\x00\x00", out));
  TEST_ASSERT_FALSE(calibParse("2026-12-02,ESP1,ACT,IRRIGATION|STOP", out));   // an ordinary log line
  TEST_ASSERT_FALSE(calibParse("CAL,1,A,0.250,75,7.500,25.000,5,20261202,", out));   // no checksum at all
  TEST_ASSERT_FALSE(calibParse("CAL,1,A,0.250,75,7.500,25.000,5,20261202,*ZZ", out));
}

void test_a_future_format_is_left_alone(void) {
  // A record written by a later firmware must not be guessed at by this one. Build it with a correct checksum so
  // only the version can be what rejects it.
  char line[CALIB_LINE_MAX];
  int body = snprintf(line, sizeof(line), "CAL,%d,A,0.250,75,7.500,25.000,5,20261202,", CALIB_FMT_VERSION + 1);
  snprintf(line + body, sizeof(line) - body, "*%02X", calibSum(line, (size_t)body));
  CalibRecord out;
  TEST_ASSERT_FALSE(calibParse(line, out));
}

/* ---- the bounds exist so a bad number cannot reach the valves ------------------------------------------------ */

void test_an_impossible_calibration_is_refused(void) {
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 9.0f)));                  // 9 L per point: the tank holds 17 L in all
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', -1.0f)));
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, 120)));            // field capacity over 100 %
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, -5)));
  TEST_ASSERT_FALSE(calibRecordOk(rec('?', 0.25f)));                 // not a column
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, 75, -1.0f)));      // a sum of positive products cannot be negative
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, 75, 1.0e12f)));
  TEST_ASSERT_TRUE(calibRecordOk(rec('A', 0.25f, 75)));
  TEST_ASSERT_TRUE(calibRecordOk(rec('A', CALIB_K0_MAX, 100)));      // the edges themselves are allowed
}

void test_a_nan_from_a_bad_read_is_refused(void) {
  // A card or an NVS read that comes back as nonsense must not become the calibration. NaN is the dangerous one:
  // it passes every naive range check, because every comparison against it is false.
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', NAN)));
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, 75, NAN)));
  TEST_ASSERT_FALSE(calibRecordOk(rec('A', 0.25f, 75, 7.5f, NAN)));
  char line[CALIB_LINE_MAX];
  TEST_ASSERT_EQUAL(0, calibFormat(line, sizeof(line), rec('A', NAN)));   // and is never written out either
}

void test_a_column_with_no_calibration_is_not_worth_saving(void) {
  // An uncalibrated column must never write a record: a zero-calibration line on the card would later be
  // "restored" over nothing, and worse, could overwrite a good record in a journal reader that took the last line.
  TEST_ASSERT_FALSE(calibWorthSaving(rec('A', 0.0f, -1, 0, 0, 0, 0)));
  char line[CALIB_LINE_MAX];
  TEST_ASSERT_EQUAL(0, calibFormat(line, sizeof(line), rec('A', 0.0f, -1, 0, 0, 0, 0)));
  // k0 alone is enough to be worth keeping, even before any sample has been learned.
  TEST_ASSERT_TRUE(calibWorthSaving(rec('A', 0.25f, 75, 0, 0, 0, 0)));
}

/* ---- which copy wins ---------------------------------------------------------------------------------------- */

void test_a_live_flash_copy_is_always_kept(void) {
  // A normal firmware upload leaves NVS alone, so if k0 is in flash it is current -- the card must not override it.
  TEST_ASSERT_EQUAL(CALIB_KEEP_NVS, calibChoose(rec('A', 0.25f), rec('A', 0.40f, 70, 100, 250, 99, 20261201)));
  // Even when the card record is newer-dated. A card can outlive the board it was calibrated on.
  TEST_ASSERT_EQUAL(CALIB_KEEP_NVS, calibChoose(rec('A', 0.25f, 75, 7.5f, 25, 5, 20261101),
                                                rec('A', 0.40f, 70, 100, 250, 99, 20261231)));
}

void test_a_wiped_flash_is_restored_from_the_card(void) {
  CalibRecord blank; calibClear(blank);
  TEST_ASSERT_EQUAL(CALIB_RESTORE, calibChoose(blank, rec()));
}

void test_neither_copy_leaves_the_learner_dormant(void) {
  CalibRecord blank; calibClear(blank);
  TEST_ASSERT_EQUAL(CALIB_NOTHING, calibChoose(blank, blank));
  // A corrupt card record is the same as no card record -- never restored.
  TEST_ASSERT_EQUAL(CALIB_NOTHING, calibChoose(blank, rec('A', 9.0f)));
  TEST_ASSERT_EQUAL(CALIB_NOTHING, calibChoose(blank, rec('A', NAN)));
}

/* ---- reading a journal -------------------------------------------------------------------------------------- */

void test_the_last_good_record_for_a_column_wins(void) {
  // A journal as it really looks after a few days: several columns interleaved, and the column's own history.
  const char *journal[] = {
    "CAL,1,A,0.250,75,0.000,0.000,0,20261202,*4F",          // deliberately wrong checksums on some lines
    "CAL,1,B,0.220,72,0.000,0.000,0,20261202,*00",
    "junk in the middle of the file",
    "",
  };
  char lines[6][CALIB_LINE_MAX];
  calibFormat(lines[0], CALIB_LINE_MAX, rec('A', 0.25f, 75, 0, 0, 0, 20261202));
  calibFormat(lines[1], CALIB_LINE_MAX, rec('B', 0.22f, 72, 0, 0, 0, 20261202));
  calibFormat(lines[2], CALIB_LINE_MAX, rec('A', 0.25f, 75, 2.5f, 10, 1, 20261203));
  calibFormat(lines[3], CALIB_LINE_MAX, rec('A', 0.25f, 75, 7.5f, 25, 5, 20261207));

  CalibRecord best; calibClear(best);
  bool found = false;
  for (int i = 0; i < 4; i++) calibScanLine(journal[i], 'A', best, found);   // the hand-written junk above
  for (int i = 0; i < 4; i++) calibScanLine(lines[i], 'A', best, found);
  TEST_ASSERT_TRUE(found);
  TEST_ASSERT_EQUAL(5, best.n);                     // the newest A record, not B's and not the earlier A ones
  TEST_ASSERT_EQUAL(20261207, best.day);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 7.5f, best.sVp);

  // Column C never appears: nothing found, and `best` is left as the caller set it.
  CalibRecord none; calibClear(none);
  bool foundC = false;
  for (int i = 0; i < 4; i++) calibScanLine(lines[i], 'C', none, foundC);
  TEST_ASSERT_FALSE(foundC);
}

void test_a_damaged_tail_does_not_lose_the_good_record(void) {
  // THE recovery case: the last append was cut short by a power cut. The good record from before it must still win.
  char good[CALIB_LINE_MAX], torn[CALIB_LINE_MAX];
  calibFormat(good, sizeof(good), rec('A', 0.25f, 75, 7.5f, 25, 5, 20261207));
  calibFormat(torn, sizeof(torn), rec('A', 0.25f, 75, 10.0f, 33, 7, 20261208));
  torn[strlen(torn) - 5] = 0;                       // cut mid-number, as a half-flushed write would
  CalibRecord best; calibClear(best);
  bool found = false;
  calibScanLine(good, 'A', best, found);
  calibScanLine(torn, 'A', best, found);
  TEST_ASSERT_TRUE(found);
  TEST_ASSERT_EQUAL(5, best.n);                     // the torn line was skipped, the good one still stands
  TEST_ASSERT_EQUAL(20261207, best.day);
}

void test_the_card_copy_is_compared_at_the_precision_it_stores(void) {
  /* The boot-time top-up asks "does the card already hold this?" and appends if not. Comparing the live float
   * against the card's three-decimal round trip with == answers "no" for any value that does not land on three
   * decimals, so an identical-looking record would be appended on EVERY boot. */
  CalibRecord live = rec('A', 0.2345f, 75, 7.5f, 25.0f, 5, 20261202);
  char line[CALIB_LINE_MAX];
  CalibRecord fromCard;
  TEST_ASSERT_TRUE(calibFormat(line, sizeof(line), live) > 0);
  TEST_ASSERT_TRUE(calibParse(line, fromCard));
  TEST_ASSERT_TRUE(fromCard.k0 != live.k0);                      // the round trip really did lose something
  TEST_ASSERT_TRUE(calibSameStored(fromCard, live));             // ...and the comparison does not care
  // The same calibration written on a later day is still the same calibration.
  CalibRecord later = live; later.day = 20261225;
  TEST_ASSERT_TRUE(calibSameStored(live, later));
  // Real differences are still differences: one more sample, a new k0, a re-measured field capacity.
  CalibRecord more = live; more.n = 6;
  TEST_ASSERT_FALSE(calibSameStored(live, more));
  CalibRecord newK = live; newK.k0 = 0.30f;
  TEST_ASSERT_FALSE(calibSameStored(live, newK));
  CalibRecord newFc = live; newFc.fcPct = 70;
  TEST_ASSERT_FALSE(calibSameStored(live, newFc));
  CalibRecord grown = live; grown.sVp = 10.0f;
  TEST_ASSERT_FALSE(calibSameStored(live, grown));
  // A difference smaller than the file can represent is correctly called "the same".
  CalibRecord hair = live; hair.k0 = live.k0 + 0.0001f;
  TEST_ASSERT_TRUE(calibSameStored(live, hair));
}

void test_looking_for_the_card_again_can_never_undo_a_restore(void) {
  /* calibRestoreTick() re-runs the whole boot restore from the control loop, so that a card arriving after boot is
   * still found. That is only safe if running the restore twice is the same as running it once. The property it
   * rests on: the moment the flash holds a calibration, calibChoose answers KEEP_NVS and stops looking -- so a
   * second pass cannot overwrite the first, and a card that is older, newer or from another rig cannot take charge
   * of a column that is already calibrated. */
  CalibRecord blank; calibClear(blank);
  CalibRecord card = rec('A', 0.25f, 75, 7.5f, 25.0f, 5, 20261101);

  // First pass: the flash is blank, so the card is restored.
  TEST_ASSERT_EQUAL(CALIB_RESTORE, calibChoose(blank, card));
  CalibRecord nvs = card;                       // what the firmware has just written back into flash

  // Every pass after that leaves it alone -- including with a newer record, a bigger k0, or more samples on the card.
  for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL(CALIB_KEEP_NVS, calibChoose(nvs, card));
  CalibRecord newer = card; newer.day = 20261225; newer.k0 = 0.40f; newer.n = 99;
  TEST_ASSERT_EQUAL(CALIB_KEEP_NVS, calibChoose(nvs, newer));

  // And the top-up on those later passes writes nothing, because the card already holds exactly this.
  char line[CALIB_LINE_MAX];
  CalibRecord fromCard;
  TEST_ASSERT_TRUE(calibFormat(line, sizeof(line), nvs) > 0);
  TEST_ASSERT_TRUE(calibParse(line, fromCard));
  TEST_ASSERT_TRUE(calibSameStored(fromCard, nvs));

  // A column the owner never calibrated stays dormant however often it is looked at: no card, nothing to restore.
  for (int i = 0; i < 5; i++) TEST_ASSERT_EQUAL(CALIB_NOTHING, calibChoose(blank, blank));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_record_survives_the_round_trip);
  RUN_TEST(test_the_line_is_readable_by_a_person);
  RUN_TEST(test_an_unknown_clock_still_writes_a_record);
  RUN_TEST(test_a_torn_last_line_is_refused);
  RUN_TEST(test_a_single_flipped_character_is_caught);
  RUN_TEST(test_a_zeroed_or_junk_line_is_refused);
  RUN_TEST(test_a_future_format_is_left_alone);
  RUN_TEST(test_an_impossible_calibration_is_refused);
  RUN_TEST(test_a_nan_from_a_bad_read_is_refused);
  RUN_TEST(test_a_column_with_no_calibration_is_not_worth_saving);
  RUN_TEST(test_a_live_flash_copy_is_always_kept);
  RUN_TEST(test_a_wiped_flash_is_restored_from_the_card);
  RUN_TEST(test_neither_copy_leaves_the_learner_dormant);
  RUN_TEST(test_the_last_good_record_for_a_column_wins);
  RUN_TEST(test_a_damaged_tail_does_not_lose_the_good_record);
  RUN_TEST(test_the_card_copy_is_compared_at_the_precision_it_stores);
  RUN_TEST(test_looking_for_the_card_again_can_never_undo_a_restore);
  return UNITY_END();
}
