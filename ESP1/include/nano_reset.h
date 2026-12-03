#pragma once
/* =====================================================================================================================
 *  NANO HARDWARE RESET -- the third recovery rung, restored  (2 Dec 2026; NOT FLASHED until the owner does it)
 *
 *  The owner, 2 Dec 2026, on cloud firmware updates: "tell me the appropriate gpio to reset nano".
 *
 *  BACKGROUND. The ladder used to have three rungs. The third -- a real RESET pulse on the Nano's pin -- was
 *  REMOVED when PCF8575 P17 was repurposed from "Nano RESET" to the master actuator-power cutoff (spec sec.19.4.8),
 *  leaving (1) the Nano's own WDT and (2) the software RESET_REQ over UART. Spec sec.18.9.5.1 called that reduction
 *  deliberate: if RESET_REQ failed, ESP1 logged a Major fault and carried on with the last valid data, for good.
 *
 *  WHY IT COMES BACK. Two reasons, and the second is the one that matters:
 *    1. A Nano that is alive but spewing garbage cannot be fixed by its own WDT (the WDT sees a running loop) and
 *       need not answer RESET_REQ (the command arrives on the same UART whose output is already nonsense). With no
 *       third rung that rig runs blind on stale sensor data until somebody drives out to it.
 *    2. The Nano's serial BOOTLOADER is the only way to reflash it, and it is entered by a RESET pulse -- nothing
 *       else. A software self-reset does NOT work: Optiboot checks MCUSR, sees the watchdog flag (WDRF) and jumps
 *       straight to the application, deliberately skipping itself. So no RESET line means no remote Nano update,
 *       ever. This header is the prerequisite for that, as well as a recovery rung in its own right.
 *
 *  THE PIN: GPIO32 on ESP1.  ESP1 drives 0 1 2 3 4 5 12 13 15 16 17 18 19 21 22 23 25 26 27 34 35 and 33; with the
 *  flash pins (6-11) and the input-only pins (36-39) excluded, only GPIO32 and GPIO14 are left. GPIO32 is the better
 *  of the two: it is not a strapping pin (unlike 0/2/12/15, which this board spends on buttons), it is on ADC1 (so
 *  still usable with WiFi up, unlike ADC2), and unlike GPIO14 it emits no pulse while the ESP32 boots.
 *  GPIO14 is kept free as the alternate, and is where ESP2's EN reset goes.
 *
 *  THE CIRCUIT -- the Nano's RESET sits at 5 V through its on-board 10k, and ESP32 pins are NOT 5 V tolerant, so
 *  GPIO32 must NEVER be wired straight to it. Low-side switch:
 *
 *      GPIO32 --[1k]--+-- gate (2N7000/BSS138)  |  base (2N3904)
 *                     |
 *                   [10k]      drain/collector --- Nano RESET
 *                     |        source/emitter  --- GND (shared with the Nano, as the UART already is)
 *                    GND
 *
 *  So: GPIO32 HIGH -> transistor conducts -> RESET pulled LOW -> the Nano resets. GPIO32 LOW -> RESET floats up on
 *  its own pull-up. The 10k gate pulldown is NOT optional: between power-on and pinMode() GPIO32 is high-impedance,
 *  and without it a floating gate could hold the Nano in reset for the whole of ESP1's boot.
 *  (Check the board first: sec.19.4.8 says the old path was P17 -> transistor -> Nano RESET and only P17's
 *  ASSIGNMENT was repurposed. If that driver transistor is still fitted, re-routing its input to GPIO32 is the
 *  whole job.)
 *
 *  Pure C++, no Arduino calls, so the ladder is unit-tested on a PC (test/test_nano_reset). Times are millis()
 *  differences, computed by the caller, so a 49.7-day wrap cannot confuse it.
 * ===================================================================================================================== */
#include <stdint.h>

/* A hardware reset is heavier than a RESET_REQ and must stay rare: a rig that hardware-resets its sensor board
 * every few minutes is broken in a way a reset will not fix, and the resets themselves then hide the real fault. */
#ifndef NANO_HW_RESET_PULSE_MS
#define NANO_HW_RESET_PULSE_MS 10U        // the ATmega needs >2.5 us; 10 ms is the usual DTR-style pulse
#endif
#ifndef NANO_HW_RESET_SETTLE_MS
#define NANO_HW_RESET_SETTLE_MS 2500U     // the Nano's ~2 s boot, plus margin, before judging the result
#endif
#ifndef NANO_HW_RESET_MAX_PER_DAY
#define NANO_HW_RESET_MAX_PER_DAY 3U      // then stop and let the Major fault stand
#endif

enum NanoRecovery : uint8_t {
  NANO_REC_WAIT    = 0,   // a rung is in flight and its verdict is not due yet: do nothing
  NANO_REC_DEFER   = 1,   // a pump or a servo move is running: a reset would blind the level watch. Try later.
  NANO_REC_SOFT    = 2,   // rung 2: send RESET_REQ over the UART
  NANO_REC_HARD    = 3,   // rung 3: pulse GPIO32 (this header's reason to exist)
  NANO_REC_GIVE_UP = 4    // out of rungs (or over the daily cap): Major fault, carry on with the last valid data
};

/* The next rung to take. The caller owns the state and the clock:
 *   softInFlight / hardInFlight : a rung has been taken and its result is still being waited on
 *   busy                        : levelRelayActive() || servoReqActive -- a reset must not land mid-fill
 *   sinceSoftMs / sinceHardMs   : millis() since that rung was taken (wrap-safe difference, caller-computed)
 *   hardToday                   : hardware resets already done today (reset at midnight with the other counters)
 *
 * Deliberately, `busy` does NOT defer the verdict on a rung already in flight -- only the taking of a new one.
 * Otherwise a long fill would park the ladder mid-escalation and the Major fault would never be raised. */
static inline NanoRecovery nanoRecoveryNext(bool softInFlight, bool hardInFlight, bool busy,
                                            uint32_t sinceSoftMs, uint32_t sinceHardMs,
                                            uint32_t softTimeoutMs, uint32_t hardTimeoutMs,
                                            uint8_t hardToday, uint8_t hardMaxPerDay) {
  if (hardInFlight) return (sinceHardMs >= hardTimeoutMs) ? NANO_REC_GIVE_UP : NANO_REC_WAIT;
  if (softInFlight) {
    if (sinceSoftMs < softTimeoutMs) return NANO_REC_WAIT;
    if (hardToday >= hardMaxPerDay)  return NANO_REC_GIVE_UP;   // cap reached: do not keep pulsing
    if (busy)                        return NANO_REC_DEFER;     // ...but never mid-fill
    return NANO_REC_HARD;
  }
  if (busy) return NANO_REC_DEFER;
  return NANO_REC_SOFT;
}
