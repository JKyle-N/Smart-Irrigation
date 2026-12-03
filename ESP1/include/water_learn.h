#pragma once
/* =====================================================================================================================
 *  WATER LEARNING   (2 Dec 2026; SHADOW MODE -- it reports, it does not water)
 *
 *  The owner, 2 Dec 2026: "since water calibration is based on the run, would it be possible for the system to
 *  constantly adjust or learn how much water needed based on soil probe. Learning could last for days or a week but it
 *  would be fine."
 *
 *  Every finished run already carries a calibration sample, at no extra sensing cost:
 *      litres delivered (run.waterGot, measured as the mixing tank's own fall)
 *      the column's moisture before the run           (p_before)
 *      the column's moisture two hours after it       (p_after, once the water has spread)
 *  so   k_obs = litres / (p_after - p_before)         litres per moisture point, this column's whole calibration.
 *  The amount that column then wants is k * (p_FC - p), exactly the formula in
 *  Moisture_Water_Budget_Calibration.docx -- this header is that document's section 8, level 3, learned instead of
 *  measured by hand.
 *
 *  WHY THIS IS NOT A PLAIN AVERAGE, and the one way it could hurt the crop
 *  ----------------------------------------------------------------------
 *  A moisture reading SATURATES at field capacity: past that, water drains below the roots and the probes stop rising.
 *  So a run that overshoots counts all its litres in V while the rise is truncated, and k_obs comes out too LARGE.
 *  Since the amount is k * (p_FC - p), the next run is larger still, and the one after that larger again: an
 *  unguarded learner walks itself into permanent overwatering, leaching the nutrients past the root zone on the way.
 *  That feedback path is the whole reason for the gates below, and the reason this header exists as pure arithmetic
 *  with host tests (test/test_water_learn) rather than as code only the rig can exercise.
 *
 *  Three defences, all of them here:
 *    1. A sample that landed within WL_FC_MARGIN_PCT of field capacity is DISCARDED (WL_REJ_AT_FC) -- those are
 *       precisely the biased ones.
 *    2. The firmware aims WL_AIM_BELOW_FC_PCT under field capacity, so runs normally land in the unbiased band and
 *       the learner keeps being fed. Without this a well-calibrated rig would hit p_FC every time, every sample
 *       would be discarded by (1), and the learner would starve.
 *    3. The learned k can never leave WL_K_CLAMP_LO_PCT..WL_K_CLAMP_HI_PCT of the hand-measured k0, and one wild
 *       sample is dropped outright (WL_REJ_OUTLIER). The operator's figure stays the anchor; the learner trims it.
 *
 *  The estimator is a least-squares slope through the origin, Sum(V*dp) / Sum(dp*dp), NOT a mean of k_obs values.
 *  A mean of ratios is dominated by its smallest denominators -- one 1-point rise would swamp ten good samples --
 *  while the slope weights each sample by dp, which is exactly how little noise it carries. Both sums are multiplied
 *  by WL_FORGET per accepted sample, so the estimate TRACKS the season (roots grow; k grows with them) instead of
 *  averaging a whole season into one number. Two floats and a count per column; nothing accumulates without bound.
 *
 *  What cannot be fixed in software: THERE IS NO RAIN SENSOR ON THIS RIG. Rain raises the moisture with no litres
 *  behind it, so k_obs comes out small and the column would afterwards be underwatered. The outlier gate and the
 *  clamp bound how far one wet afternoon can move the estimate, but they cannot remove the bias, and in the wet
 *  season the learner is better frozen (k0 alone) or fed by a rain gauge.
 *
 *  Pure C++: no Arduino calls, no millis() of its own, every time comparison a wrap-safe unsigned difference.
 *  The caller owns the clock and the persistence; this header owns the policy.
 * ===================================================================================================================== */
#include <stdint.h>

/* ---- timing ------------------------------------------------------------------------------------------------------ */
#ifndef WL_LAG_MS
#define WL_LAG_MS 7200000UL        // 2 h from the run to the "after" reading: long enough for the water to spread
#endif                             // through the root zone, short enough that transpiration has not undone it
#ifndef WL_AVG_BIN_MS
#define WL_AVG_BIN_MS 120000UL     // readings are averaged in 2-minute bins; a mean spans the last two bins
#endif

/* ---- sample gates ------------------------------------------------------------------------------------------------ */
#ifndef WL_MIN_RISE_PCT
#define WL_MIN_RISE_PCT 5          // under a 5-point rise, probe noise (+-2..3 points) is most of what we measured
#endif
#ifndef WL_FC_MARGIN_PCT
#define WL_FC_MARGIN_PCT 3         // a sample must land at least this far UNDER field capacity to be unbiased
#endif
#ifndef WL_MIN_SAMPLES
#define WL_MIN_SAMPLES 3           // fewer than this: report the fit, but keep offering k0
#endif

/* ---- the estimator ----------------------------------------------------------------------------------------------- */
// Forgetting factor, as a fraction: both sums are scaled by this before each new sample is added. 9/10 gives the last
// sample about a tenth of the weight and the estimate a memory of roughly ten samples -- about a fortnight at one run
// a day, which is the "days or a week" the owner asked for, and short enough to follow a growing root zone.
#ifndef WL_FORGET_NUM
#define WL_FORGET_NUM 9
#endif
#ifndef WL_FORGET_DEN
#define WL_FORGET_DEN 10
#endif

/* ---- the guard rails --------------------------------------------------------------------------------------------- */
// The learned k may never leave this band around the hand-measured k0. Half to double is wide enough for a real
// season's drift and narrow enough that no run can be wildly wrong even if every gate above were defeated.
#ifndef WL_K_CLAMP_LO_PCT
#define WL_K_CLAMP_LO_PCT 50
#endif
#ifndef WL_K_CLAMP_HI_PCT
#define WL_K_CLAMP_HI_PCT 200
#endif
// One sample whose own k_obs lies outside this (wider) band around k0 is thrown away rather than averaged in: that is
// rain, a probe coming loose, or a mis-metered run, not soil drift. Wider than the clamp on purpose -- genuine drift
// must still be learnable, or the learner would only ever confirm k0.
#ifndef WL_OUTLIER_LO_PCT
#define WL_OUTLIER_LO_PCT 25
#endif
#ifndef WL_OUTLIER_HI_PCT
#define WL_OUTLIER_HI_PCT 400
#endif
// How far under field capacity a run aims. Keeps samples in the unbiased band (defence 2 above), leaves headroom for
// rain, and stops nutrients being flushed past the roots on every watering.
#ifndef WL_AIM_BELOW_FC_PCT
#define WL_AIM_BELOW_FC_PCT 5
#endif
// Below this an amount is inside the rig's own delivery error (+-1 L measured on 18 Nov): there is nothing to be
// gained by running the pumps for it, so the column waits and is watered once, properly.
#ifndef WL_MIN_USEFUL_L
#define WL_MIN_USEFUL_L 1.5f
#endif

/* "No sample has been judged yet", which is NOT a verdict and must never be confused with one. WL_OK is 0, so a
 * counter left at its zero-initialised value would report every fresh column as though its last sample had been
 * accepted. The firmware starts wlLastWhy at this value and leaves the report field out entirely until a real
 * verdict exists, so an absent learnWhy means "no run has completed its two hours yet". */
#define WL_WHY_NONE 0xFFu

/* Why a sample was or was not used. Numbered for the log and the report: never renumber, only append. */
enum WlVerdict : uint8_t {
  WL_OK            = 0,   // accepted and folded into the estimate
  WL_REJ_NO_CAL    = 1,   // this column has no hand calibration yet (k0 <= 0 or p_FC unknown): learner dormant
  WL_REJ_NO_BEFORE = 2,   // no usable moisture reading before the run
  WL_REJ_NO_AFTER  = 3,   // no usable moisture reading at the two-hour mark
  WL_REJ_NO_LITRES = 4,   // the run delivered nothing measurable
  WL_REJ_ESTIMATED = 5,   // litres were TIMED, not metered (ESP2's ",EST") -- a guess cannot calibrate anything
  WL_REJ_MULTI_COL = 6,   // multi-column forced run: the per-column split is plumbing, not measurement
  WL_REJ_SMALL_RISE= 7,   // the rise was under WL_MIN_RISE_PCT, so it is mostly noise
  WL_REJ_AT_FC     = 8,   // it reached field capacity: the surplus drained, the rise is truncated, k would inflate
  WL_REJ_DISTURBED = 9,   // more water arrived before the two hours were up, or the run faulted
  WL_REJ_OUTLIER   = 10   // k_obs implausible against k0 (rain, a loose probe, a mis-metered run)
};

/* ---------------------------------------------------------------------------------------------------------------------
 *  A short rolling mean of one column's moisture.
 *
 *  Each reading the Nano sends is already a 64-sample mean, but a single one still carries a couple of points of
 *  noise, and k divides BY that noise. Two 2-minute bins, reported together, give a mean over the last 2-4 minutes
 *  for the price of four integers -- the machine equivalent of the document's "three readings, middle value".
 *  Integer sums: percents are whole numbers, so nothing is lost and there is no float drift.
 * ------------------------------------------------------------------------------------------------------------------ */
struct WlAvg {
  int32_t  curSum;  uint16_t curN;
  int32_t  prevSum; uint16_t prevN;
  uint32_t binMs;                   // when the current bin opened (caller's millis())
};

static inline void wlAvgReset(WlAvg &a) {
  a.curSum = 0; a.curN = 0; a.prevSum = 0; a.prevN = 0; a.binMs = 0;
}

// One moisture reading, 0..100. pct < 0 (no usable reading) is ignored rather than counted as dry.
static inline void wlAvgAdd(WlAvg &a, int pct, uint32_t now) {
  if ((uint32_t)(now - a.binMs) >= WL_AVG_BIN_MS) {      // roll: the current bin becomes the previous one
    a.prevSum = a.curSum; a.prevN = a.curN;
    a.curSum = 0; a.curN = 0;
    a.binMs = now;
  }
  if (pct < 0 || pct > 100) return;
  a.curSum += pct;
  if (a.curN < 0xFFFF) a.curN++;
}

// The mean over the two bins, rounded, or -1 when neither holds a reading.
static inline int wlAvgMean(const WlAvg &a) {
  int32_t  s = a.curSum + a.prevSum;
  uint32_t n = (uint32_t)a.curN + (uint32_t)a.prevN;
  if (!n) return -1;
  return (int)((s + (int32_t)(n / 2)) / (int32_t)n);
}

/* ---------------------------------------------------------------------------------------------------------------------
 *  The estimate. Sum(V*dp) and Sum(dp*dp), both decayed by WL_FORGET per accepted sample.
 * ------------------------------------------------------------------------------------------------------------------ */
struct WaterLearn {
  float    sVp;     // Sum( litres * rise )
  float    sPP;     // Sum( rise * rise )
  uint16_t n;       // accepted samples ever (saturates; only compared against WL_MIN_SAMPLES)
};

static inline void wlReset(WaterLearn &w) { w.sVp = 0.0f; w.sPP = 0.0f; w.n = 0; }

// Is this stored state usable? Guards against NVS returning something that is not a number, which would otherwise
// poison every later k. (A NaN fails every comparison, including against itself -- that is what is tested here.)
static inline bool wlStateOk(const WaterLearn &w) {
  if (!(w.sVp == w.sVp) || !(w.sPP == w.sPP)) return false;   // NaN
  if (w.sVp < 0.0f || w.sPP < 0.0f) return false;             // both are sums of squares/products of positives
  if (w.sVp > 1.0e9f || w.sPP > 1.0e9f) return false;         // far beyond anything the forgetting factor allows
  return true;
}

// Fold one ACCEPTED sample in. `rise` must be > 0 (wlJudge has already established that).
static inline void wlUpdate(WaterLearn &w, float litres, int rise) {
  if (rise <= 0) return;
  const float f = (float)WL_FORGET_NUM / (float)WL_FORGET_DEN;
  float dp = (float)rise;
  w.sVp = w.sVp * f + litres * dp;
  w.sPP = w.sPP * f + dp * dp;
  if (w.n < 0xFFFF) w.n++;
}

// The raw least-squares slope, or 0 when there is nothing to divide by. Unclamped: the report shows this beside the
// clamped value, so a k pinned against a guard rail is visible rather than silently flattering the estimate.
static inline float wlKraw(const WaterLearn &w) {
  if (!wlStateOk(w) || !(w.sPP > 0.0f)) return 0.0f;
  return w.sVp / w.sPP;
}

/* The k to actually use: the fit, clamped to its band around k0, and k0 itself until WL_MIN_SAMPLES samples have been
 * accepted. k0 <= 0 means this column was never hand-calibrated, and then there is no k at all -- the caller must
 * fall back to its fixed budget. The clamp is applied last, so it binds whatever the fit says. */
static inline float wlK(const WaterLearn &w, float k0) {
  if (!(k0 > 0.0f)) return 0.0f;
  float k = wlKraw(w);
  if (w.n < WL_MIN_SAMPLES || !(k > 0.0f)) return k0;
  float lo = k0 * (float)WL_K_CLAMP_LO_PCT / 100.0f;
  float hi = k0 * (float)WL_K_CLAMP_HI_PCT / 100.0f;
  if (k < lo) return lo;
  if (k > hi) return hi;
  return k;
}

// True while the learner is still deferring to the hand figure (so the report can say so plainly).
static inline bool wlWarmingUp(const WaterLearn &w) { return w.n < WL_MIN_SAMPLES; }

/* ---------------------------------------------------------------------------------------------------------------------
 *  Judging one finished run. Ordered cheapest-and-most-fundamental first, so the reason given is the real one:
 *  "not calibrated" before "no reading", "no reading" before the physical gates, the outlier test last because it is
 *  the only one that needs k0 to mean something.
 * ------------------------------------------------------------------------------------------------------------------ */
static inline WlVerdict wlJudge(float litres, bool metered, bool multiCol, bool disturbed,
                                int pBefore, int pAfter, int pFC, float k0) {
  if (!(k0 > 0.0f) || pFC <= 0 || pFC > 100)          return WL_REJ_NO_CAL;
  if (disturbed)                                      return WL_REJ_DISTURBED;
  if (multiCol)                                       return WL_REJ_MULTI_COL;
  if (!metered)                                       return WL_REJ_ESTIMATED;
  if (!(litres > 0.0f))                               return WL_REJ_NO_LITRES;
  if (pBefore < 0 || pBefore > 100)                   return WL_REJ_NO_BEFORE;
  if (pAfter  < 0 || pAfter  > 100)                   return WL_REJ_NO_AFTER;
  if (pAfter > pFC - WL_FC_MARGIN_PCT)                return WL_REJ_AT_FC;        // the runaway guard
  if (pAfter - pBefore < WL_MIN_RISE_PCT)             return WL_REJ_SMALL_RISE;
  {
    float kObs = litres / (float)(pAfter - pBefore);
    if (kObs < k0 * (float)WL_OUTLIER_LO_PCT / 100.0f) return WL_REJ_OUTLIER;
    if (kObs > k0 * (float)WL_OUTLIER_HI_PCT / 100.0f) return WL_REJ_OUTLIER;
  }
  return WL_OK;
}

// Judge, and on acceptance fold the sample in. Returns the verdict either way, so one call does both and the caller
// cannot accidentally update on a rejected sample.
static inline WlVerdict wlOffer(WaterLearn &w, float litres, bool metered, bool multiCol, bool disturbed,
                                int pBefore, int pAfter, int pFC, float k0) {
  WlVerdict v = wlJudge(litres, metered, multiCol, disturbed, pBefore, pAfter, pFC, k0);
  if (v == WL_OK) wlUpdate(w, litres, pAfter - pBefore);
  return v;
}

/* ---------------------------------------------------------------------------------------------------------------------
 *  One finished run, waiting for its two-hour reading.
 *
 *  This lives here rather than in the firmware so that the SEQUENCING is host-tested as well as the arithmetic:
 *  arming, being superseded by a second run, being spoiled by water arriving in between, and the wrap-safe due
 *  test. Those are exactly the parts that cannot be exercised on the rig without waiting two hours per attempt.
 *  The firmware keeps one of these per column, in RAM only -- a reboot loses a pending sample, which is the safe
 *  outcome: the learner gets one fewer sample instead of folding in a half-observed run.
 * ------------------------------------------------------------------------------------------------------------------ */
struct WlPending {
  bool     armed;      // a run is waiting for its after-reading
  bool     disturbed;  // more water arrived before the two hours were up
  bool     metered;    // the litres were measured, not timed
  bool     multiCol;   // a multi-column forced run: the per-column split is plumbing, not measurement
  int16_t  pBefore;    // the moisture captured as the run started (-1 = none usable)
  float    litres;
  uint32_t dueMs;      // caller's millis() when the after-reading is due
};

static inline void wlPendClear(WlPending &p) {
  p.armed = false; p.disturbed = false; p.metered = false; p.multiCol = false;
  p.pBefore = -1;  p.litres = 0.0f;    p.dueMs = 0;
}

/* Arm a sample as a run finishes. Returns true if this REPLACED one that was still waiting: that earlier sample is
 * lost and the caller should count it refused (WL_REJ_DISTURBED), because one rise cannot be divided between two
 * runs. Everything that is only knowable now -- the metered flag, the column split, where the soil started -- is
 * captured here rather than re-derived two hours later. */
static inline bool wlPendArm(WlPending &p, float litres, bool metered, bool multiCol, int pBefore, uint32_t now) {
  bool superseded = p.armed;
  p.armed     = true;
  p.disturbed = false;
  p.metered   = metered;
  p.multiCol  = multiCol;
  p.pBefore   = (int16_t)pBefore;
  p.litres    = litres;
  p.dueMs     = now + WL_LAG_MS;
  return superseded;
}

// Water arrived on this column before its two hours were up; the sample survives only to be refused, so that the
// report can say why rather than the sample vanishing silently.
static inline void wlPendSpoil(WlPending &p) { if (p.armed) p.disturbed = true; }

// Is the after-reading due? A signed difference, so the 49.7-day millis() rollover can neither fire a sample early
// nor leave one waiting for ever.
static inline bool wlPendDue(const WlPending &p, uint32_t now) {
  return p.armed && (int32_t)(now - p.dueMs) >= 0;
}

/* ---------------------------------------------------------------------------------------------------------------------
 *  What to deliver. Aims WL_AIM_BELOW_FC_PCT under field capacity (defence 2), never negative.
 *  k <= 0 (no calibration) returns 0 and the caller keeps its fixed budget.
 * ------------------------------------------------------------------------------------------------------------------ */
static inline float wlTargetL(float k, int p, int pFC) {
  if (!(k > 0.0f) || pFC <= 0 || pFC > 100) return 0.0f;
  /* A column with NO usable moisture reading must ask for nothing. soilCombine returns -1 when both capacitive
   * probes look disconnected and the NPK has nothing either, and -1 would otherwise read as "drier than dry":
   * the deficit would come out as p_FC - WL_AIM_BELOW_FC_PCT + 1 and the column would be handed very nearly a
   * full tank on the strength of a dead probe. In shadow mode that is only a wrong number in the report; the day
   * WATER_LEARN_ACTS is raised it would be a wrong number at the valves, so it is refused here, at the source. */
  if (p < 0 || p > 100) return 0.0f;
  int aim = pFC - WL_AIM_BELOW_FC_PCT;
  int deficit = aim - p;
  if (deficit <= 0) return 0.0f;             // already at or above where we aim: nothing to give
  return k * (float)deficit;
}

/* The rig's own limits, from Moisture_Water_Budget_Calibration.docx section 7, as one pure function so the amount can
 * be tested against them on a PC. maxL is MIXCAP less the floor; fertMinL is the dosing floor
 * (MIXING_TANK_SAFE_MIN / (1 - FLUSH_PCT)). Returns the litres to ask for; *dropFert is set when the batch is too
 * small to dose and the run must go ahead as irrigation only. `minUsefulL` is the point below which a run is inside
 * the rig's own delivery error and is not worth making at all -- 0 is returned and the caller skips. */
static inline float wlClipL(float litres, float maxL, float fertMinL, float minUsefulL,
                            bool wantFert, bool *dropFert) {
  if (dropFert) *dropFert = false;
  if (!(litres > 0.0f)) return 0.0f;
  if (litres > maxL) litres = maxL;
  if (litres < minUsefulL) return 0.0f;
  if (wantFert && litres < fertMinL) { if (dropFert) *dropFert = true; }
  return litres;
}
