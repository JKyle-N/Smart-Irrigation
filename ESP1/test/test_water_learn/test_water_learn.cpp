// Host tests for include/water_learn.h (2 Dec 2026): learning litres-per-moisture-point from finished runs.
// The test that matters most is test_an_overshooting_rig_can_never_run_away: a learner fed saturated samples must
// not raise k, because raising it would make the next overshoot worse.
//     pio test -e native -f test_water_learn
#include <unity.h>
#include <math.h>
#include "water_learn.h"

void setUp(void) {}
void tearDown(void) {}

static const float K0 = 0.25f;   // the worked example in Moisture_Water_Budget_Calibration.docx
static const int   FC = 75;      // field capacity, probe percent

// One run offered to the learner, with everything healthy unless a test says otherwise.
static WlVerdict offer(WaterLearn &w, float litres, int pBefore, int pAfter) {
  return wlOffer(w, litres, /*metered*/true, /*multiCol*/false, /*disturbed*/false, pBefore, pAfter, FC, K0);
}

/* ---- the averager ------------------------------------------------------------------------------------------------ */

void test_the_averager_smooths_probe_noise(void) {
  WlAvg a; wlAvgReset(a);
  // Readings scattered +-2 points around 40 inside one bin: the mean is the truth, not the last sample.
  int noisy[] = { 38, 42, 39, 41, 40 };
  for (int i = 0; i < 5; i++) wlAvgAdd(a, noisy[i], 1000 + i * 100);
  TEST_ASSERT_EQUAL(40, wlAvgMean(a));
}

void test_the_averager_reports_nothing_when_it_has_nothing(void) {
  WlAvg a; wlAvgReset(a);
  TEST_ASSERT_EQUAL(-1, wlAvgMean(a));
  // A column with no usable probes sends -1; that must not be averaged in as "very dry".
  wlAvgAdd(a, -1, 5000);
  TEST_ASSERT_EQUAL(-1, wlAvgMean(a));
  wlAvgAdd(a, 50, 5100);
  TEST_ASSERT_EQUAL(50, wlAvgMean(a));
}

void test_the_averager_spans_two_bins_then_forgets(void) {
  WlAvg a; wlAvgReset(a);
  wlAvgAdd(a, 30, 0);
  wlAvgAdd(a, 30, 1000);
  // Roll into a second bin: both bins count, so the mean straddles them.
  wlAvgAdd(a, 50, 1 + WL_AVG_BIN_MS);
  wlAvgAdd(a, 50, 2 + WL_AVG_BIN_MS);
  TEST_ASSERT_EQUAL(40, wlAvgMean(a));
  // Roll twice more and the old bin is gone: only the newest readings remain.
  wlAvgAdd(a, 60, 1 + 2 * WL_AVG_BIN_MS);
  wlAvgAdd(a, 60, 1 + 3 * WL_AVG_BIN_MS);
  TEST_ASSERT_EQUAL(60, wlAvgMean(a));
}

void test_the_averager_survives_the_millis_wrap(void) {
  WlAvg a; wlAvgReset(a);
  uint32_t late = 0xFFFFFF00u;          // ~1 minute before the 49.7-day wrap
  wlAvgAdd(a, 44, late);
  wlAvgAdd(a, 44, late + 100);
  TEST_ASSERT_EQUAL(44, wlAvgMean(a));
  // Straight across the wrap: an unsigned difference still reads as 2 minutes, so the bin rolls once, not never.
  // (If it failed to roll, all three would sit in one bin and the mean would be the same 49 -- so prove the roll
  // happened by rolling again, which must now discard the two 44s and leave only the 60.)
  wlAvgAdd(a, 60, late + (uint32_t)WL_AVG_BIN_MS + 1);
  TEST_ASSERT_EQUAL(49, wlAvgMean(a));                        // both bins: (44 + 44 + 60) / 3 = 49.3
  wlAvgAdd(a, 60, late + 2 * (uint32_t)WL_AVG_BIN_MS + 2);    // rolls again, across the wrap itself
  TEST_ASSERT_EQUAL(60, wlAvgMean(a));                        // the 44s are gone: the roll really did happen
}

/* ---- the estimator ----------------------------------------------------------------------------------------------- */

void test_a_clean_run_recovers_the_true_k(void) {
  WaterLearn w; wlReset(w);
  // 5.3 L raised the column 21 points: the document's worked example, k = 0.252.
  TEST_ASSERT_EQUAL(WL_OK, offer(w, 5.3f, 31, 52));
  TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.252f, wlKraw(w));
}

void test_it_keeps_offering_the_hand_figure_until_it_has_enough_samples(void) {
  WaterLearn w; wlReset(w);
  TEST_ASSERT_TRUE(wlWarmingUp(w));
  TEST_ASSERT_EQUAL_FLOAT(K0, wlK(w, K0));              // nothing learned yet -> the operator's number
  offer(w, 6.0f, 30, 50);                                // k_obs = 0.30
  TEST_ASSERT_EQUAL_FLOAT(K0, wlK(w, K0));
  offer(w, 6.0f, 30, 50);
  TEST_ASSERT_EQUAL_FLOAT(K0, wlK(w, K0));              // still only 2 samples
  offer(w, 6.0f, 30, 50);
  TEST_ASSERT_FALSE(wlWarmingUp(w));
  TEST_ASSERT_FLOAT_WITHIN(0.005f, 0.30f, wlK(w, K0));  // 3 samples: now it speaks
}

void test_it_converges_within_a_week_or_two_of_daily_runs(void) {
  WaterLearn w; wlReset(w);
  // The truth is 0.32 while the operator measured 0.25. Ten daily runs, each sized by the CURRENT estimate --
  // the real feedback loop, not an open-loop replay.
  const float truth = 0.32f;
  for (int day = 0; day < 10; day++) {
    float k = wlK(w, K0);
    float litres = wlTargetL(k, 33, FC);                // what the rig would deliver today
    int rise = (int)(litres / truth + 0.5f);            // what the soil actually does with it
    int after = 33 + rise;
    if (after > FC) after = FC;                         // physics: the reading cannot pass field capacity
    offer(w, litres, 33, after);
  }
  TEST_ASSERT_FLOAT_WITHIN(0.02f, truth, wlK(w, K0));
}

void test_the_slope_is_not_a_mean_of_ratios(void) {
  WaterLearn w; wlReset(w);
  // One big, quiet sample (0.25) and one barely-above-the-gate sample whose ratio is wild (1.0 L / 5 pts = 0.20...
  // but make it 0.5 to be clearly off). A mean of ratios would land midway; the slope stays near the big sample,
  // because dp weights it.
  offer(w, 10.0f, 30, 70 - 10);   // 10 L over 30 points -> 0.333; rise 30
  offer(w, 2.5f,  30, 35);        // 2.5 L over 5 points  -> 0.5;  rise 5
  float slope = wlKraw(w);
  float meanOfRatios = (0.3333f + 0.5f) / 2.0f;
  TEST_ASSERT_TRUE(slope < meanOfRatios);               // pulled toward the better-conditioned sample
  TEST_ASSERT_FLOAT_WITHIN(0.03f, 0.345f, slope);
}

void test_it_converges_from_cold_in_three_runs(void) {
  // Convergence from a cold start is NOT limited by the forgetting factor: the sums begin empty, so three
  // identical samples give the slope exactly. The "days or a week" is set by WL_MIN_SAMPLES, not by the decay.
  WaterLearn w; wlReset(w);
  for (int i = 0; i < WL_MIN_SAMPLES; i++) offer(w, 0.32f * 25.0f, 30, 55);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.32f, wlKraw(w));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.32f, wlK(w, 0.30f));   // inside the clamp band, so used as-is
}

void test_it_tracks_a_season_instead_of_averaging_it(void) {
  WaterLearn w; wlReset(w);
  // Early crop: k really is 0.20. Fifteen runs settle the estimate there.
  for (int i = 0; i < 15; i++) offer(w, 0.20f * 25.0f, 30, 55);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.20f, wlKraw(w));
  // Roots deepen and k steps to 0.35 -- the WORST case, since a real root zone ramps rather than steps.
  // With a 0.9 decay the estimate is about 1 - 0.9^n of the way after n runs, so after 10 it is most of the
  // way but not there: assert what the maths actually gives, rather than a figure that flatters it.
  for (int i = 0; i < 10; i++) offer(w, 0.35f * 25.0f, 30, 55);
  float after10 = wlKraw(w);
  TEST_ASSERT_TRUE(after10 > 0.20f + 0.65f * (0.35f - 0.20f));   // >=65% of the way
  TEST_ASSERT_TRUE(after10 < 0.35f);                              // and honestly not yet arrived
  // Another fortnight of runs and it is there.
  for (int i = 0; i < 15; i++) offer(w, 0.35f * 25.0f, 30, 55);
  TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.35f, wlKraw(w));
}

/* ---- the gates --------------------------------------------------------------------------------------------------- */

void test_an_uncalibrated_column_leaves_the_learner_dormant(void) {
  WaterLearn w; wlReset(w);
  // No k0 yet: nothing is learned and nothing is offered, so the rig keeps its fixed budget.
  TEST_ASSERT_EQUAL(WL_REJ_NO_CAL, wlOffer(w, 5.0f, true, false, false, 31, 52, FC, 0.0f));
  TEST_ASSERT_EQUAL(0, w.n);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlK(w, 0.0f));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.0f, 30, FC));
  // ...and with no field capacity either, same answer.
  TEST_ASSERT_EQUAL(WL_REJ_NO_CAL, wlOffer(w, 5.0f, true, false, false, 31, 52, -1, K0));
}

void test_a_timed_run_is_never_used_to_calibrate(void) {
  WaterLearn w; wlReset(w);
  // ESP2 marks a flow-blind stage ",EST": those litres are a guess from the pump rate, and a guess
  // cannot calibrate anything.
  TEST_ASSERT_EQUAL(WL_REJ_ESTIMATED, wlOffer(w, 5.3f, /*metered*/false, false, false, 31, 52, FC, K0));
  TEST_ASSERT_EQUAL(0, w.n);
}

void test_a_multi_column_run_is_never_used_to_calibrate(void) {
  WaterLearn w; wlReset(w);
  // One tank, one outlet: the per-column split is set by plumbing resistance and the firmware marks it SPLIT=EST.
  TEST_ASSERT_EQUAL(WL_REJ_MULTI_COL, wlOffer(w, 10.0f, true, /*multiCol*/true, false, 31, 52, FC, K0));
  TEST_ASSERT_EQUAL(0, w.n);
}

void test_a_small_rise_is_rejected_as_noise(void) {
  WaterLearn w; wlReset(w);
  TEST_ASSERT_EQUAL(WL_REJ_SMALL_RISE, offer(w, 1.0f, 40, 44));   // 4 points: under the gate
  TEST_ASSERT_EQUAL(WL_OK,             offer(w, 1.25f, 40, 45));  // 5 points: just enough
  // A column that did not move at all, or dried out during the two hours, cannot be a sample either.
  TEST_ASSERT_EQUAL(WL_REJ_SMALL_RISE, offer(w, 5.0f, 40, 40));
  TEST_ASSERT_EQUAL(WL_REJ_SMALL_RISE, offer(w, 5.0f, 40, 35));
}

void test_a_missing_reading_is_rejected_not_guessed(void) {
  WaterLearn w; wlReset(w);
  TEST_ASSERT_EQUAL(WL_REJ_NO_BEFORE, offer(w, 5.0f, -1, 52));
  TEST_ASSERT_EQUAL(WL_REJ_NO_AFTER,  offer(w, 5.0f, 31, -1));
  TEST_ASSERT_EQUAL(WL_REJ_NO_LITRES, offer(w, 0.0f, 31, 52));
  TEST_ASSERT_EQUAL(0, w.n);
}

void test_more_water_within_the_two_hours_spoils_the_sample(void) {
  WaterLearn w; wlReset(w);
  // A second window, or a forced run, landed before the after-reading: the rise belongs to both runs.
  TEST_ASSERT_EQUAL(WL_REJ_DISTURBED, wlOffer(w, 5.0f, true, false, /*disturbed*/true, 31, 52, FC, K0));
  TEST_ASSERT_EQUAL(0, w.n);
}

void test_rain_and_other_wild_samples_are_discarded(void) {
  WaterLearn w; wlReset(w);
  // No rain sensor on this rig: rain raises the moisture with no litres behind it, so k_obs collapses.
  // 5 L with a 40-point rise is k_obs = 0.125, half of k0 -- under the 25% outlier floor? No: 0.125 is 50% of
  // 0.25, so it passes. Make it unmistakable: a downpour giving a 45-point rise on 1.5 L.
  TEST_ASSERT_EQUAL(WL_REJ_OUTLIER, offer(w, 1.5f, 25, 70 - 5));
  // And the opposite: a probe pulled loose reads almost no rise for a lot of water (k_obs = 20 L / 6 = 3.33).
  TEST_ASSERT_EQUAL(WL_REJ_OUTLIER, offer(w, 20.0f, 30, 36));
  TEST_ASSERT_EQUAL(0, w.n);
  // Genuine drift, though, must still be learnable -- the outlier band is wider than the clamp on purpose.
  TEST_ASSERT_EQUAL(WL_OK, offer(w, 0.40f * 20.0f, 30, 50));   // k_obs = 0.40, 1.6x k0
}

/* ---- the runaway, which is the whole point ----------------------------------------------------------------------- */

void test_a_sample_that_reached_field_capacity_is_discarded(void) {
  WaterLearn w; wlReset(w);
  // 30 L on a column that only needed 11: the reading stops at field capacity, so the rise is truncated and
  // k_obs would read 30/44 = 0.68, nearly three times the truth.
  TEST_ASSERT_EQUAL(WL_REJ_AT_FC, offer(w, 30.0f, 31, FC));
  TEST_ASSERT_EQUAL(0, w.n);
  // The margin, not just the exact value: landing 2 points short of field capacity is still inside the bias.
  TEST_ASSERT_EQUAL(WL_REJ_AT_FC, offer(w, 30.0f, 31, FC - 2));
  // Three points clear, and it counts.
  TEST_ASSERT_EQUAL(WL_OK, offer(w, 10.0f, 31, FC - 3));
}

void test_an_overshooting_rig_can_never_run_away(void) {
  // THE test. Simulate the feedback loop with a rig that overshoots every single time -- a wrongly low p_FC, or a
  // k0 set far too high. Each run saturates the probe. If the learner believed those samples, k would climb every
  // day and the overwatering would compound. It must not move at all.
  WaterLearn w; wlReset(w);
  float kStart = wlK(w, K0);
  for (int day = 0; day < 30; day++) {
    float litres = wlTargetL(wlK(w, K0), 30, FC) * 3.0f;   // three times what is needed, every day
    offer(w, litres, 30, FC);                              // the probe pins at field capacity
  }
  TEST_ASSERT_EQUAL(0, w.n);                               // not one sample accepted
  TEST_ASSERT_EQUAL_FLOAT(kStart, wlK(w, K0));             // and k never budged
}

void test_the_clamp_binds_even_if_every_other_gate_were_defeated(void) {
  WaterLearn w; wlReset(w);
  // Force the estimate far out by hand (as a corrupted NVS or a defeated gate might), then check wlK still
  // refuses to leave the band. This is the last line of defence, so it is tested without relying on the gates.
  w.sVp = 1000.0f; w.sPP = 100.0f; w.n = 50;               // raw fit = 10.0 L per point, absurd
  TEST_ASSERT_EQUAL_FLOAT(10.0f, wlKraw(w));
  TEST_ASSERT_EQUAL_FLOAT(K0 * 2.0f, wlK(w, K0));          // clamped to 2x the hand figure
  w.sVp = 1.0f; w.sPP = 100.0f;                            // raw fit = 0.01, absurdly low
  TEST_ASSERT_EQUAL_FLOAT(K0 * 0.5f, wlK(w, K0));          // clamped to half
}

void test_corrupt_stored_state_is_refused_rather_than_trusted(void) {
  WaterLearn w; wlReset(w);
  w.n = 50;
  w.sPP = 100.0f; w.sVp = NAN;                             // NVS gave back nonsense
  TEST_ASSERT_FALSE(wlStateOk(w));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlKraw(w));
  TEST_ASSERT_EQUAL_FLOAT(K0, wlK(w, K0));                 // falls back to the operator's figure, not to NaN
  w.sVp = -5.0f; TEST_ASSERT_FALSE(wlStateOk(w));          // a sum of positive products can never be negative
  w.sVp = 1.0e12f; TEST_ASSERT_FALSE(wlStateOk(w));        // beyond anything the forgetting factor permits
  wlReset(w); TEST_ASSERT_TRUE(wlStateOk(w));
}

void test_a_zero_rise_can_never_divide_by_zero(void) {
  WaterLearn w; wlReset(w);
  wlUpdate(w, 5.0f, 0);                                     // caller error: must be a no-op, not an infinity
  wlUpdate(w, 5.0f, -3);
  TEST_ASSERT_EQUAL(0, w.n);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlKraw(w));
}

/* ---- the pending sample: the sequencing the rig would need two hours per attempt to test ------------------------- */

void test_a_pending_sample_waits_its_full_two_hours(void) {
  WlPending p; wlPendClear(p);
  TEST_ASSERT_FALSE(wlPendDue(p, 0));                       // nothing armed: never due
  TEST_ASSERT_FALSE(wlPendArm(p, 5.0f, true, false, 31, 1000));
  TEST_ASSERT_TRUE(p.armed);
  TEST_ASSERT_FALSE(wlPendDue(p, 1000));
  TEST_ASSERT_FALSE(wlPendDue(p, 1000 + (uint32_t)WL_LAG_MS - 1));
  TEST_ASSERT_TRUE(wlPendDue(p, 1000 + (uint32_t)WL_LAG_MS));
  TEST_ASSERT_TRUE(wlPendDue(p, 1000 + (uint32_t)WL_LAG_MS + 60000));   // and stays due until it is read
}

void test_a_pending_sample_keeps_what_was_only_true_at_the_time(void) {
  WlPending p; wlPendClear(p);
  wlPendArm(p, 6.25f, /*metered*/false, /*multiCol*/true, 28, 5000);
  TEST_ASSERT_EQUAL_FLOAT(6.25f, p.litres);
  TEST_ASSERT_FALSE(p.metered);                             // a TIMED total stays TIMED two hours later
  TEST_ASSERT_TRUE(p.multiCol);
  TEST_ASSERT_EQUAL(28, p.pBefore);
  TEST_ASSERT_FALSE(p.disturbed);
}

void test_a_second_run_supersedes_the_waiting_sample(void) {
  WlPending p; wlPendClear(p);
  wlPendArm(p, 5.0f, true, false, 31, 1000);
  // A second window waters the same column before the first sample was read: arming says so, so the caller can
  // count the lost one rather than letting it disappear.
  TEST_ASSERT_TRUE(wlPendArm(p, 4.0f, true, false, 44, 1000 + 60000));
  TEST_ASSERT_EQUAL_FLOAT(4.0f, p.litres);                  // the new run is what is now waiting
  TEST_ASSERT_EQUAL(44, p.pBefore);
  TEST_ASSERT_FALSE(p.disturbed);                           // the NEW sample is clean in its own right
}

void test_water_arriving_in_between_spoils_the_sample(void) {
  WlPending p; wlPendClear(p);
  wlPendArm(p, 5.0f, true, false, 31, 1000);
  wlPendSpoil(p);
  TEST_ASSERT_TRUE(p.disturbed);
  // It still becomes due, and is still refused -- so the report can say WL_REJ_DISTURBED rather than go quiet.
  TEST_ASSERT_TRUE(wlPendDue(p, 1000 + (uint32_t)WL_LAG_MS));
  WaterLearn w; wlReset(w);
  TEST_ASSERT_EQUAL(WL_REJ_DISTURBED,
                    wlOffer(w, p.litres, p.metered, p.multiCol, p.disturbed, p.pBefore, 52, FC, K0));
  TEST_ASSERT_EQUAL(0, w.n);
  // Spoiling nothing is harmless (no run is waiting).
  wlPendClear(p); wlPendSpoil(p);
  TEST_ASSERT_FALSE(p.disturbed);
}

void test_a_pending_sample_survives_the_millis_wrap(void) {
  WlPending p; wlPendClear(p);
  // Armed an hour before the 49.7-day rollover, so the two-hour mark falls on the far side of it. A plain
  // unsigned ">=" comparison would fire at once here; a plain signed cast of each side would never fire.
  uint32_t armAt = (uint32_t)(0u - 3600000u);               // 1 h before wrap
  wlPendArm(p, 5.0f, true, false, 30, armAt);
  TEST_ASSERT_FALSE(wlPendDue(p, armAt));
  TEST_ASSERT_FALSE(wlPendDue(p, armAt + 3600000u));        // 1 h in: the clock has just wrapped to 0
  TEST_ASSERT_FALSE(wlPendDue(p, (uint32_t)WL_LAG_MS - 3600001u));
  TEST_ASSERT_TRUE(wlPendDue(p, armAt + (uint32_t)WL_LAG_MS));
}

/* ---- the amount -------------------------------------------------------------------------------------------------- */

void test_the_amount_aims_below_field_capacity(void) {
  // Aiming AT field capacity is what starves the learner and leaches the nutrients; the target is short of it.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.25f * (75 - 5 - 30), wlTargetL(0.25f, 30, 75));
  // Nothing to give once the column is already where we aim, and never a negative amount.
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, 70, 75));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, 90, 75));
  TEST_ASSERT_TRUE(WL_AIM_BELOW_FC_PCT > WL_FC_MARGIN_PCT);  // or a correctly-aimed run would be rejected by its own gate
}

void test_a_column_with_no_reading_asks_for_nothing(void) {
  /* THE latent one. soilCombine returns -1 when both capacitive probes look disconnected and the NPK probe has
   * nothing either. Treated as a number, -1 is "drier than dry": the deficit would come out as p_FC - 5 + 1 and
   * the column would be handed very nearly a full tank on the strength of a dead probe. In shadow mode that is a
   * wrong number in the report; with WATER_LEARN_ACTS raised it would be a wrong number at the valves. */
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, -1, 75));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, -1000, 75));   // the SOIL_MISSING sentinel, whatever its value
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, 101, 75));     // and nonsense above 100 %
  // A real reading at the same moment still works, so the guard cannot be hiding a healthy column.
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.25f * 40.0f, wlTargetL(0.25f, 30, 75));
  // A field capacity outside 1..100 is refused too, however plausible k looks.
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, 30, 0));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, wlTargetL(0.25f, 30, 101));
}

void test_the_rigs_limits_still_bound_the_amount(void) {
  bool dropFert = false;
  // Section 7 of the document: 17 L ceiling, 6.25 L dosing floor, 1.5 L not worth running.
  TEST_ASSERT_EQUAL_FLOAT(17.0f, wlClipL(25.0f, 17.0f, 6.25f, 1.5f, false, &dropFert));
  TEST_ASSERT_EQUAL_FLOAT(0.0f,  wlClipL(1.2f,  17.0f, 6.25f, 1.5f, false, &dropFert));
  TEST_ASSERT_EQUAL_FLOAT(0.0f,  wlClipL(0.0f,  17.0f, 6.25f, 1.5f, false, &dropFert));
  // A batch too small to dose goes ahead as irrigation, rather than being refused or quietly dosed unsafely.
  TEST_ASSERT_EQUAL_FLOAT(5.0f, wlClipL(5.0f, 17.0f, 6.25f, 1.5f, /*wantFert*/true, &dropFert));
  TEST_ASSERT_TRUE(dropFert);
  TEST_ASSERT_EQUAL_FLOAT(8.0f, wlClipL(8.0f, 17.0f, 6.25f, 1.5f, true, &dropFert));
  TEST_ASSERT_FALSE(dropFert);
}

void test_no_sample_yet_is_not_a_verdict(void) {
  // WL_OK is 0, so a zero-initialised "last verdict" would report a fresh column as though its last sample had
  // been accepted. WL_WHY_NONE has to be outside the whole enum for the firmware to tell the two apart.
  const WlVerdict all[] = { WL_OK, WL_REJ_NO_CAL, WL_REJ_NO_BEFORE, WL_REJ_NO_AFTER, WL_REJ_NO_LITRES,
                            WL_REJ_ESTIMATED, WL_REJ_MULTI_COL, WL_REJ_SMALL_RISE, WL_REJ_AT_FC,
                            WL_REJ_DISTURBED, WL_REJ_OUTLIER };
  for (unsigned i = 0; i < sizeof(all) / sizeof(all[0]); i++)
    TEST_ASSERT_NOT_EQUAL(WL_WHY_NONE, (uint8_t)all[i]);
  TEST_ASSERT_EQUAL(0, (uint8_t)WL_OK);          // and WL_OK really is the 0 that made this necessary
}

void test_the_constants_hold_together(void) {
  // The gates must leave a usable band, or every sample would be rejected for one reason or the other.
  TEST_ASSERT_TRUE(WL_MIN_RISE_PCT >= 3);
  TEST_ASSERT_TRUE(WL_FC_MARGIN_PCT >= 1);
  TEST_ASSERT_TRUE(WL_K_CLAMP_LO_PCT < 100 && WL_K_CLAMP_HI_PCT > 100);
  TEST_ASSERT_TRUE(WL_OUTLIER_LO_PCT < WL_K_CLAMP_LO_PCT);   // wider than the clamp, so drift stays learnable
  TEST_ASSERT_TRUE(WL_OUTLIER_HI_PCT > WL_K_CLAMP_HI_PCT);
  TEST_ASSERT_TRUE(WL_FORGET_NUM < WL_FORGET_DEN);           // it must actually forget
  TEST_ASSERT_TRUE(WL_LAG_MS >= 3600000UL);                  // at least an hour for the water to spread
  TEST_ASSERT_TRUE(WL_AVG_BIN_MS < WL_LAG_MS);
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_the_averager_smooths_probe_noise);
  RUN_TEST(test_the_averager_reports_nothing_when_it_has_nothing);
  RUN_TEST(test_the_averager_spans_two_bins_then_forgets);
  RUN_TEST(test_the_averager_survives_the_millis_wrap);
  RUN_TEST(test_a_clean_run_recovers_the_true_k);
  RUN_TEST(test_it_keeps_offering_the_hand_figure_until_it_has_enough_samples);
  RUN_TEST(test_it_converges_within_a_week_or_two_of_daily_runs);
  RUN_TEST(test_the_slope_is_not_a_mean_of_ratios);
  RUN_TEST(test_it_converges_from_cold_in_three_runs);
  RUN_TEST(test_it_tracks_a_season_instead_of_averaging_it);
  RUN_TEST(test_an_uncalibrated_column_leaves_the_learner_dormant);
  RUN_TEST(test_a_timed_run_is_never_used_to_calibrate);
  RUN_TEST(test_a_multi_column_run_is_never_used_to_calibrate);
  RUN_TEST(test_a_small_rise_is_rejected_as_noise);
  RUN_TEST(test_a_missing_reading_is_rejected_not_guessed);
  RUN_TEST(test_more_water_within_the_two_hours_spoils_the_sample);
  RUN_TEST(test_rain_and_other_wild_samples_are_discarded);
  RUN_TEST(test_a_sample_that_reached_field_capacity_is_discarded);
  RUN_TEST(test_an_overshooting_rig_can_never_run_away);
  RUN_TEST(test_the_clamp_binds_even_if_every_other_gate_were_defeated);
  RUN_TEST(test_corrupt_stored_state_is_refused_rather_than_trusted);
  RUN_TEST(test_a_zero_rise_can_never_divide_by_zero);
  RUN_TEST(test_a_pending_sample_waits_its_full_two_hours);
  RUN_TEST(test_a_pending_sample_keeps_what_was_only_true_at_the_time);
  RUN_TEST(test_a_second_run_supersedes_the_waiting_sample);
  RUN_TEST(test_water_arriving_in_between_spoils_the_sample);
  RUN_TEST(test_a_pending_sample_survives_the_millis_wrap);
  RUN_TEST(test_the_amount_aims_below_field_capacity);
  RUN_TEST(test_a_column_with_no_reading_asks_for_nothing);
  RUN_TEST(test_the_rigs_limits_still_bound_the_amount);
  RUN_TEST(test_no_sample_yet_is_not_a_verdict);
  RUN_TEST(test_the_constants_hold_together);
  return UNITY_END();
}
