/* Host tests for include/fb_slots.h -- the three Firebase device accounts on one board (3 Dec 2026).
 *
 * What matters on the rig: slot 1 is tried first after every boot; a slot Google refuses hands over to the next one;
 * a network failure does NOT walk through the slots (every slot would fail the same way, and the walk would hide the
 * real cause); and an empty slot is never tried.
 */
#include <unity.h>
#include "fb_slots.h"

void setUp(void) {}
void tearDown(void) {}

void test_a_slot_needs_an_email_and_something_to_sign_in_with(void) {
  TEST_ASSERT_TRUE(fbSlotUsable(true, true, false));        // just provisioned: the password
  TEST_ASSERT_TRUE(fbSlotUsable(true, false, true));        // password forgotten, refresh token kept
  TEST_ASSERT_TRUE(fbSlotUsable(true, true, true));
  TEST_ASSERT_FALSE(fbSlotUsable(true, false, false));      // signed out: nothing to exchange
  TEST_ASSERT_FALSE(fbSlotUsable(false, true, true));       // no account named at all
}

void test_slots_are_tried_from_the_active_one_round_in_order(void) {
  uint8_t o[FB_SLOTS];
  TEST_ASSERT_EQUAL(3, fbSlotOrder(0, 0x7, o));
  TEST_ASSERT_EQUAL(0, o[0]); TEST_ASSERT_EQUAL(1, o[1]); TEST_ASSERT_EQUAL(2, o[2]);
  TEST_ASSERT_EQUAL(3, fbSlotOrder(1, 0x7, o));             // slot 2 in use: 2, 3, then back to 1
  TEST_ASSERT_EQUAL(1, o[0]); TEST_ASSERT_EQUAL(2, o[1]); TEST_ASSERT_EQUAL(0, o[2]);
  TEST_ASSERT_EQUAL(3, fbSlotOrder(2, 0x7, o));
  TEST_ASSERT_EQUAL(2, o[0]); TEST_ASSERT_EQUAL(0, o[1]); TEST_ASSERT_EQUAL(1, o[2]);
}

void test_an_empty_slot_is_never_tried(void) {
  uint8_t o[FB_SLOTS];
  TEST_ASSERT_EQUAL(2, fbSlotOrder(0, 0x5, o));             // slots 1 and 3 set, 2 empty
  TEST_ASSERT_EQUAL(0, o[0]); TEST_ASSERT_EQUAL(2, o[1]);
  // The active slot was emptied (FBASE,SLOT2,CLEAR while it was in use): start from the next one that is set.
  TEST_ASSERT_EQUAL(2, fbSlotOrder(1, 0x5, o));
  TEST_ASSERT_EQUAL(2, o[0]); TEST_ASSERT_EQUAL(0, o[1]);
  TEST_ASSERT_EQUAL(0, fbSlotOrder(0, 0x0, o));             // nothing set: nothing tried
}

void test_today_s_single_account_board_behaves_exactly_as_before(void) {
  // Flashed onto a board provisioned before 3 Dec: slot 1 only. One slot, tried alone, whatever the active index says.
  uint8_t o[FB_SLOTS];
  TEST_ASSERT_EQUAL(1, fbSlotOrder(0, 0x1, o)); TEST_ASSERT_EQUAL(0, o[0]);
  TEST_ASSERT_EQUAL(1, fbSlotOrder(2, 0x1, o)); TEST_ASSERT_EQUAL(0, o[0]);
}

void test_an_out_of_range_active_slot_starts_from_slot_1(void) {
  uint8_t o[FB_SLOTS];
  TEST_ASSERT_EQUAL(3, fbSlotOrder(7, 0x7, o));
  TEST_ASSERT_EQUAL(0, o[0]);
}

void test_only_a_refusal_moves_on_to_the_next_slot(void) {
  TEST_ASSERT_TRUE(fbSlotFailOver(false, true));            // Google said no to this account: try the next
  TEST_ASSERT_FALSE(fbSlotFailOver(false, false));          // no answer at all: the network -- stay, retry soon
  TEST_ASSERT_FALSE(fbSlotFailOver(true, false));           // it worked
}

void test_slot_words_from_an_sms(void) {
  TEST_ASSERT_EQUAL(0, fbSlotFromWord("SLOT1"));
  TEST_ASSERT_EQUAL(1, fbSlotFromWord("slot2"));
  TEST_ASSERT_EQUAL(2, fbSlotFromWord("Slot3"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("SLOT4"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("SLOT0"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("SLOT12"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("SLOT"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("SLOTS"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord("AUTH,"));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord(""));
  TEST_ASSERT_EQUAL(-1, fbSlotFromWord(0));
}

void test_slot_counts(void) {
  TEST_ASSERT_EQUAL(0, fbSlotCount(0x0));
  TEST_ASSERT_EQUAL(1, fbSlotCount(0x4));
  TEST_ASSERT_EQUAL(3, fbSlotCount(0x7));
  TEST_ASSERT_EQUAL(3, fbSlotCount(0xFF));                  // bits past the third slot are not slots
}

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(test_a_slot_needs_an_email_and_something_to_sign_in_with);
  RUN_TEST(test_slots_are_tried_from_the_active_one_round_in_order);
  RUN_TEST(test_an_empty_slot_is_never_tried);
  RUN_TEST(test_today_s_single_account_board_behaves_exactly_as_before);
  RUN_TEST(test_an_out_of_range_active_slot_starts_from_slot_1);
  RUN_TEST(test_only_a_refusal_moves_on_to_the_next_slot);
  RUN_TEST(test_slot_words_from_an_sms);
  RUN_TEST(test_slot_counts);
  return UNITY_END();
}
