#pragma once
/* =====================================================================================================================
 *  THREE FIREBASE DEVICE ACCOUNTS ON ONE BOARD -- the order they are tried in   (3 Dec 2026)
 *
 *  The owner, 3 Dec 2026: "I must be able to add atleast 3 device uid the system can recognize", and chose three
 *  credential slots on the board, tried in order, each settable over the SoftAP admin page and by SMS. The database
 *  side is the `deviceUids` allow-list in firebase-rules.json: any uid listed there (and the original device uid) gets
 *  the device's access, so each slot here is one Email/Password account whose uid is on that list.
 *
 *  Slot 1 is the account the rig has always had -- NVS keys fbmail / fbpass / fbref, unchanged, so a board that is
 *  flashed with this firmware keeps signing in exactly as before and slots 2 and 3 are simply empty. Slots 2 and 3 are
 *  fbmail2/fbpass2/fbref2 and fbmail3/fbpass3/fbref3. The Web API key, the database URL and the certificate setting
 *  belong to the project, not to an account, so there is still one of each.
 *
 *  WHEN TO MOVE ON. Only when Google answered and said no to this slot (a disabled or deleted account, a revoked
 *  refresh token, a wrong password, a rate limit on this account). A request that never got an answer is the network:
 *  every slot would fail the same way, so trying the next one would only spend more handshakes and hide the real cause.
 *  And never because the DATABASE refused a request: a rules 401 keeps the token (fbDbDenied, LINK FIX 2), and moving
 *  accounts on it would flap between slots every time someone edits the rules.
 *
 *  WHERE IT STARTS. The active slot, then the ones after it, wrapping round. The active slot is slot 1 at every boot
 *  ("tried in order") and moves only when a slot is refused or a slot is provisioned (which signs in on that slot at
 *  once, so a typo in the new password is found now, not on the day slot 1 fails).
 *
 *  Pure C++ -- host-tested in test/test_fb_slots.
 * ================================================================================================================== */
#include <stdint.h>

#define FB_SLOTS 3

// A slot can be tried when it has an email and something to exchange for a token: a refresh token, or a password.
static inline bool fbSlotUsable(bool hasEmail, bool hasPassword, bool hasRefresh) {
  return hasEmail && (hasPassword || hasRefresh);
}

/* The slots to try, in order, starting from `active` and wrapping round, skipping any whose bit in `usableMask` is
 * clear. Writes at most FB_SLOTS indices to `out` and returns how many. An out-of-range `active` starts from slot 1. */
static inline uint8_t fbSlotOrder(uint8_t active, uint8_t usableMask, uint8_t out[FB_SLOTS]) {
  if (active >= FB_SLOTS) active = 0;
  uint8_t n = 0;
  for (uint8_t k = 0; k < FB_SLOTS; k++) {
    uint8_t s = (uint8_t)((active + k) % FB_SLOTS);
    if (usableMask & (1u << s)) out[n++] = s;
  }
  return n;
}

/* After one slot's attempt: go on to the next slot? Only after a refusal (see WHEN TO MOVE ON above). */
static inline bool fbSlotFailOver(bool ok, bool refused) { return !ok && refused; }

// How many slots are usable -- for the report and the STATUS text.
static inline uint8_t fbSlotCount(uint8_t usableMask) {
  uint8_t n = 0;
  for (uint8_t s = 0; s < FB_SLOTS; s++) if (usableMask & (1u << s)) n++;
  return n;
}

/* The slot number in an SMS: "SLOT1", "SLOT2", "SLOT3" (any case) -> 0, 1, 2; anything else -> -1. */
static inline int8_t fbSlotFromWord(const char *w) {
  if (!w) return -1;
  const char *k = "SLOT";
  for (int i = 0; i < 4; i++) {
    char c = w[i];
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    if (c != k[i]) return -1;
  }
  if (w[4] < '1' || w[4] > ('0' + FB_SLOTS) || w[5] != 0) return -1;
  return (int8_t)(w[4] - '1');
}
