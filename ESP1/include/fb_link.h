#pragma once
/* =====================================================================================================================
 *  FIREBASE LINK DECISIONS   (27 Nov 2026, "link fix 2"; NOT FLASHED until the owner does it)
 *
 *  Pure C++ (no Arduino), so the decisions are unit-tested on a PC: test/test_fb_link. main.cpp does the requests.
 *
 *  1. What a failed sign-in renewal means for the next try (fbAuthVerdict, fbAuthRetryMs).
 *     Until today any answer from Google that wasn't a usable 200 -- a refusal, but also a reply cut off on a weak link
 *     (a 200 whose JSON would not parse) or a Google server error (5xx) -- climbed the credential ladder
 *     30 s -> 2 min -> 8 min -> 30 min. The token stops working 1 min before it expires and the renewal started only 5 min
 *     before, so four such answers in a row meant ~8 min, then ~30 min, with no token at all: no report, no command read.
 *     Now only a refusal (HTTP 4xx except 408: Google read the request and said no) climbs the ladder, which also ends at
 *     10 min instead of 30. Everything else is tried again soon: 10 s, 20 s, 40 s, then every minute.
 *
 *  2. A 401 from the database (fbDbDenied). Firebase answers 401 for a token it no longer takes ("Auth token is expired",
 *     "Could not parse auth token") AND for a read or write the security rules refuse ("Permission denied"). Every 401
 *     used to throw the token away and renew it, so one path the deployed rules refuse renewed the token every few
 *     seconds -- two new secure connections each time -- until Google said no, and then the ladder above. Only the first
 *     kind is a reason to renew now.
 *
 *  3. The four small nodes in one request (FB_SMALL_QUERY). Firebase sorts a node's children by key:
 *       commands < config < live < logRequest < manual < testHold < viewer
 *     so the key range logRequest..viewer on irrigation returns exactly those four (~200 B), never live or commands.
 * ===================================================================================================================== */
#include <stdint.h>
#include <string.h>

// ---- 1. sign-in renewal ---------------------------------------------------------------------------------------------
enum FbAuthVerdict : uint8_t {
  FBA_NET     = 0,   // no answer at all: no Wi-Fi, DNS, TLS, or a timeout (HTTP code <= 0)
  FBA_SOON    = 1,   // an answer that is no use, but no refusal: a 200 cut off on the way, 408, a Google server error
  FBA_REFUSED = 2    // Google read the request and refused it (4xx): the credentials, or a rate limit (429)
};

// code: the HTTP status (<= 0 = HTTPClient's own error). A 200 only ever gets here when its reply was not usable.
static inline FbAuthVerdict fbAuthVerdict(int code) {
  if (code <= 0) return FBA_NET;
  if (code >= 400 && code < 500 && code != 408) return FBA_REFUSED;
  return FBA_SOON;                                  // 200 (unusable reply), 1xx/3xx, 408, 5xx
}

// The worse of two verdicts (refresh, then the password): a refusal on either decides.
static inline FbAuthVerdict fbAuthWorse(FbAuthVerdict a, FbAuthVerdict b) { return a > b ? a : b; }

#define FB_AUTH_LADDER_N 4
static const unsigned long FB_AUTH_SOON_MS[FB_AUTH_LADDER_N]    = { 10000UL, 20000UL, 40000UL, 60000UL };
static const unsigned long FB_AUTH_REFUSED_MS[FB_AUTH_LADDER_N] = { 30000UL, 120000UL, 300000UL, 600000UL };

// How long to wait before the next try. soonFails / refusedFails: failures of that kind in a row before this one.
static inline unsigned long fbAuthRetryMs(FbAuthVerdict v, uint8_t soonFails, uint8_t refusedFails) {
  if (v == FBA_REFUSED) return FB_AUTH_REFUSED_MS[refusedFails < FB_AUTH_LADDER_N ? refusedFails : FB_AUTH_LADDER_N - 1];
  return FB_AUTH_SOON_MS[soonFails < FB_AUTH_LADDER_N ? soonFails : FB_AUTH_LADDER_N - 1];
}

// When to renew a token that lasts expSec, in seconds after it was issued, and until when it is still used (1 min before
// it runs out). Renewing 10 min early (5 min before 27 Nov) leaves 9 min of retries with a token that still works.
#define FB_TOKEN_RENEW_EARLY_S 600UL
static inline unsigned long fbTokenRenewAfterS(unsigned long expSec) {
  return expSec > FB_TOKEN_RENEW_EARLY_S + 120UL ? expSec - FB_TOKEN_RENEW_EARLY_S : expSec / 2;
}
static inline unsigned long fbTokenUsableForS(unsigned long expSec) {
  return expSec > 120UL ? expSec - 60UL : expSec / 2;
}

// ---- 2. a 401 from the database -------------------------------------------------------------------------------------
// True when the 401's body is the rules refusing the request (keep the token), false when it is about the token itself.
static inline bool fbDbDenied(const char *body) {
  return body && strstr(body, "ermission denied") != nullptr;   // {"error" : "Permission denied"}
}

// ---- 3. the four small nodes in one request -------------------------------------------------------------------------
// After "/irrigation.json?auth=<token>". The rule on irrigation in firebase-rules.json allows exactly this query (the
// device account, by key, from logRequest to viewer), nothing else.
#define FB_SMALL_QUERY "&orderBy=%22%24key%22&startAt=%22logRequest%22&endAt=%22viewer%22"
#define FB_SMALL_MAX_BYTES 1024U        // the four nodes are ~200 B (their rules refuse any other key); anything bigger is not them
