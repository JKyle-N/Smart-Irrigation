// Host tests for include/fb_link.h (27 Nov 2026, "link fix 2"):  pio test -e native -f test_fb_link
#include <unity.h>
#include "fb_link.h"

void setUp() {}
void tearDown() {}

// Only a refusal climbs the credential ladder; a cut-off 200, 408 and server errors are tried again soon.
void test_verdicts() {
  TEST_ASSERT_EQUAL(FBA_NET, fbAuthVerdict(-1));
  TEST_ASSERT_EQUAL(FBA_NET, fbAuthVerdict(-11));          // read timeout
  TEST_ASSERT_EQUAL(FBA_NET, fbAuthVerdict(0));
  TEST_ASSERT_EQUAL(FBA_SOON, fbAuthVerdict(200));         // a 200 whose reply would not parse
  TEST_ASSERT_EQUAL(FBA_SOON, fbAuthVerdict(408));
  TEST_ASSERT_EQUAL(FBA_SOON, fbAuthVerdict(500));
  TEST_ASSERT_EQUAL(FBA_SOON, fbAuthVerdict(503));
  TEST_ASSERT_EQUAL(FBA_REFUSED, fbAuthVerdict(400));      // INVALID_REFRESH_TOKEN, TOKEN_EXPIRED, ...
  TEST_ASSERT_EQUAL(FBA_REFUSED, fbAuthVerdict(403));
  TEST_ASSERT_EQUAL(FBA_REFUSED, fbAuthVerdict(429));      // rate limit: back off
}

void test_worse() {
  TEST_ASSERT_EQUAL(FBA_REFUSED, fbAuthWorse(FBA_REFUSED, FBA_NET));   // refresh refused, password never got through
  TEST_ASSERT_EQUAL(FBA_REFUSED, fbAuthWorse(FBA_NET, FBA_REFUSED));
  TEST_ASSERT_EQUAL(FBA_SOON, fbAuthWorse(FBA_NET, FBA_SOON));
  TEST_ASSERT_EQUAL(FBA_NET, fbAuthWorse(FBA_NET, FBA_NET));
}

void test_retry_soon_ladder() {
  TEST_ASSERT_EQUAL_UINT32(10000UL, fbAuthRetryMs(FBA_NET, 0, 0));
  TEST_ASSERT_EQUAL_UINT32(20000UL, fbAuthRetryMs(FBA_SOON, 1, 0));
  TEST_ASSERT_EQUAL_UINT32(40000UL, fbAuthRetryMs(FBA_SOON, 2, 0));
  TEST_ASSERT_EQUAL_UINT32(60000UL, fbAuthRetryMs(FBA_SOON, 3, 0));
  TEST_ASSERT_EQUAL_UINT32(60000UL, fbAuthRetryMs(FBA_NET, 200, 3));   // stays at a minute, whatever came before
}

void test_retry_refused_ladder_ends_at_10_min() {
  TEST_ASSERT_EQUAL_UINT32(30000UL, fbAuthRetryMs(FBA_REFUSED, 0, 0));
  TEST_ASSERT_EQUAL_UINT32(120000UL, fbAuthRetryMs(FBA_REFUSED, 0, 1));
  TEST_ASSERT_EQUAL_UINT32(300000UL, fbAuthRetryMs(FBA_REFUSED, 0, 2));
  TEST_ASSERT_EQUAL_UINT32(600000UL, fbAuthRetryMs(FBA_REFUSED, 0, 3));
  TEST_ASSERT_EQUAL_UINT32(600000UL, fbAuthRetryMs(FBA_REFUSED, 0, 4));
  TEST_ASSERT_EQUAL_UINT32(600000UL, fbAuthRetryMs(FBA_REFUSED, 3, 250));
}

// A one-hour token: renewed after 50 min, used until 59 min -> 9 min of retries with a token that still works.
void test_token_windows() {
  TEST_ASSERT_EQUAL_UINT32(3000UL, fbTokenRenewAfterS(3600UL));
  TEST_ASSERT_EQUAL_UINT32(3540UL, fbTokenUsableForS(3600UL));
  TEST_ASSERT_TRUE(fbTokenUsableForS(3600UL) - fbTokenRenewAfterS(3600UL) >= 540UL);
  // A short or odd lifetime still renews before it stops being used.
  TEST_ASSERT_TRUE(fbTokenRenewAfterS(300UL) <= fbTokenUsableForS(300UL));
  TEST_ASSERT_TRUE(fbTokenRenewAfterS(60UL) <= fbTokenUsableForS(60UL));
  TEST_ASSERT_TRUE(fbTokenRenewAfterS(721UL) <= fbTokenUsableForS(721UL));
}

void test_db_denied() {
  TEST_ASSERT_TRUE(fbDbDenied("{\n  \"error\" : \"Permission denied\"\n}\n"));
  TEST_ASSERT_TRUE(fbDbDenied("{\"error\":\"permission denied\"}"));
  TEST_ASSERT_FALSE(fbDbDenied("{\n  \"error\" : \"Auth token is expired\"\n}\n"));
  TEST_ASSERT_FALSE(fbDbDenied("{\"error\":\"Could not parse auth token.\"}"));
  TEST_ASSERT_FALSE(fbDbDenied(""));
  TEST_ASSERT_FALSE(fbDbDenied(nullptr));
}

// The key range really holds the four small nodes and none of the others (Firebase orders string keys like strcmp).
void test_small_range() {
  const char *in[] = { "logRequest", "manual", "testHold", "viewer" };
  const char *out[] = { "commands", "config", "live" };
  for (const char *k : in) {
    TEST_ASSERT_TRUE(strcmp(k, "logRequest") >= 0);
    TEST_ASSERT_TRUE(strcmp(k, "viewer") <= 0);
  }
  for (const char *k : out) TEST_ASSERT_TRUE(strcmp(k, "logRequest") < 0);
  TEST_ASSERT_NOT_NULL(strstr(FB_SMALL_QUERY, "startAt=%22logRequest%22"));
  TEST_ASSERT_NOT_NULL(strstr(FB_SMALL_QUERY, "endAt=%22viewer%22"));
  TEST_ASSERT_NOT_NULL(strstr(FB_SMALL_QUERY, "orderBy=%22%24key%22"));
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_verdicts);
  RUN_TEST(test_worse);
  RUN_TEST(test_retry_soon_ladder);
  RUN_TEST(test_retry_refused_ladder_ends_at_10_min);
  RUN_TEST(test_token_windows);
  RUN_TEST(test_db_denied);
  RUN_TEST(test_small_range);
  return UNITY_END();
}
