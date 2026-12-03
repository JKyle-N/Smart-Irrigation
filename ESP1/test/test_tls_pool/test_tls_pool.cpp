// Host tests for include/tls_pool.h (20 Nov 2026, link fix): which mbedTLS requests the two reserved record buffers
// serve, and that a slot only ever goes back to the pool, never to the heap.   pio test -e native -f test_tls_pool
#include <unity.h>
#include <string.h>
#include "tls_pool.h"

void setUp(void) {}
void tearDown(void) {}

static const size_t REC = 16717;                       // MBEDTLS_SSL_IN/OUT_BUFFER_LEN on Arduino core 2.0.17
static uint8_t slotA[REC + 256], slotB[REC + 256];

static TlsPool makePool(bool a = true, bool b = true) {
  TlsPool p;
  memset(&p, 0, sizeof(p));
  p.base[0] = a ? slotA : nullptr;
  p.base[1] = b ? slotB : nullptr;
  p.cap = REC + 256;
  p.minReq = 16384;
  return p;
}

void test_only_record_buffers_fit(void) {
  TlsPool p = makePool();
  TEST_ASSERT_FALSE(tlsPoolFits(&p, 0));
  TEST_ASSERT_FALSE(tlsPoolFits(&p, 1500));            // a certificate, a key, a context: the heap's
  TEST_ASSERT_FALSE(tlsPoolFits(&p, 16383));
  TEST_ASSERT_TRUE(tlsPoolFits(&p, 16384));
  TEST_ASSERT_TRUE(tlsPoolFits(&p, REC));              // the record buffers themselves
  TEST_ASSERT_TRUE(tlsPoolFits(&p, REC + 256));
  TEST_ASSERT_FALSE(tlsPoolFits(&p, REC + 257));       // bigger than a slot: the heap's (as before the pool)
  TlsPool none;
  memset(&none, 0, sizeof(none));
  TEST_ASSERT_FALSE(tlsPoolFits(&none, REC));          // before tlsPoolBegin(): nothing fits
}

void test_one_connection_takes_both_slots(void) {
  TlsPool p = makePool();
  TEST_ASSERT_EQUAL_INT(2, tlsPoolCountFree(&p));
  int in = tlsPoolTake(&p, REC), out = tlsPoolTake(&p, REC);
  TEST_ASSERT_EQUAL_INT(0, in);
  TEST_ASSERT_EQUAL_INT(1, out);
  TEST_ASSERT_EQUAL_INT(0, tlsPoolCountFree(&p));
  TEST_ASSERT_EQUAL_UINT32(2, p.hits);
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolTake(&p, REC));     // a second connection at once: the heap serves it
  TEST_ASSERT_EQUAL_UINT32(1, p.misses);
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolTake(&p, 2000));    // small request: not even counted as a miss
  TEST_ASSERT_EQUAL_UINT32(1, p.misses);
}

void test_free_recognises_the_slots_only(void) {
  TlsPool p = makePool();
  TEST_ASSERT_EQUAL_INT(0, tlsPoolSlotOf(&p, slotA));
  TEST_ASSERT_EQUAL_INT(1, tlsPoolSlotOf(&p, slotB));
  TEST_ASSERT_EQUAL_INT(0, tlsPoolSlotOf(&p, slotA + 100));        // inside a slot is still the slot
  TEST_ASSERT_EQUAL_INT(1, tlsPoolSlotOf(&p, slotB + REC + 255));  // its last byte
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolSlotOf(&p, nullptr));
  uint8_t other[16];
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolSlotOf(&p, other));             // a heap block: goes back to the heap
}

void test_closing_gives_the_slots_back(void) {
  TlsPool p = makePool();
  int in = tlsPoolTake(&p, REC), out = tlsPoolTake(&p, REC);
  tlsPoolGive(&p, tlsPoolSlotOf(&p, p.base[in]));
  tlsPoolGive(&p, tlsPoolSlotOf(&p, p.base[out]));
  TEST_ASSERT_EQUAL_INT(2, tlsPoolCountFree(&p));
  // The next connection gets the very same two blocks: nothing to find in a fragmented heap.
  TEST_ASSERT_EQUAL_INT(0, tlsPoolTake(&p, REC));
  TEST_ASSERT_EQUAL_INT(1, tlsPoolTake(&p, REC));
  tlsPoolGive(&p, -1);                                 // "not ours" is ignored
  tlsPoolGive(&p, 7);
  TEST_ASSERT_EQUAL_INT(0, tlsPoolCountFree(&p));
}

void test_a_slot_that_could_not_be_reserved_is_never_handed_out(void) {
  TlsPool p = makePool(true, false);
  TEST_ASSERT_EQUAL_INT(1, tlsPoolCountReserved(&p));
  TEST_ASSERT_EQUAL_INT(1, tlsPoolCountFree(&p));
  TEST_ASSERT_EQUAL_INT(0, tlsPoolTake(&p, REC));
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolTake(&p, REC));     // the other buffer comes from the heap, as before
  TEST_ASSERT_EQUAL_INT(-1, tlsPoolSlotOf(&p, slotB)); // and slotB isn't the pool's
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_only_record_buffers_fit);
  RUN_TEST(test_one_connection_takes_both_slots);
  RUN_TEST(test_free_recognises_the_slots_only);
  RUN_TEST(test_closing_gives_the_slots_back);
  RUN_TEST(test_a_slot_that_could_not_be_reserved_is_never_handed_out);
  return UNITY_END();
}
