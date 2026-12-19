// Host-side unit tests for AccessController. Build and run:
//   g++ -std=c++17 -Wall -Wextra -I firmware/rfid_access_control test/test_access_controller.cpp -o test_runner && ./test_runner
#include <cstdio>
#include <cstdlib>

#include "AccessController.h"

static int failures = 0, checks = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    checks++;                                                           \
    if (!(cond)) {                                                      \
      failures++;                                                       \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
    }                                                                   \
  } while (0)

class RamStore : public CardStore {
 public:
  Uid cards[MAX_CARDS];
  uint8_t n = 0;
  Uid m;
  RamStore() { parseUid("A1 B2 C3 D4", m); }
  uint8_t count() const override { return n; }
  Uid get(uint8_t i) const override { return cards[i]; }
  void set(uint8_t i, const Uid &u) override { cards[i] = u; }
  void setCount(uint8_t c) override { n = c; }
  Uid master() const override { return m; }
};

static Uid U(const char *s) {
  Uid u;
  if (!parseUid(s, u)) {
    std::printf("bad uid in test: %s\n", s);
    std::exit(2);
  }
  return u;
}

static void test_parse() {
  Uid u;
  CHECK(parseUid("DE AD BE EF", u) && u.len == 4 && u.bytes[0] == 0xDE && u.bytes[3] == 0xEF);
  CHECK(parseUid("deadbeef", u) && u.len == 4);
  CHECK(parseUid("04:A2:3B:1C:5D:80:81", u) && u.len == 7);
  CHECK(!parseUid("DE AD BE", u));     // 3 bytes is not a valid UID length
  CHECK(!parseUid("DE AD BE E", u));   // odd number of hex digits
  CHECK(!parseUid("ZZ AD BE EF", u));  // not hex
  CHECK(!parseUid("", u));
}

static void test_unknown_card_denied() {
  RamStore s;
  AccessController a(s);
  CHECK(a.onCard(U("11 22 33 44"), 0) == Decision::Denied);
  CHECK(a.failures() == 1);
}

static void test_enrol_then_grant_then_remove() {
  RamStore s;
  AccessController a(s);
  Uid card = U("11 22 33 44");
  CHECK(a.onCard(s.master(), 0) == Decision::EnterProgram);
  CHECK(a.programming());
  CHECK(a.onCard(card, 10) == Decision::CardAdded);
  CHECK(!a.programming());
  CHECK(s.count() == 1);
  CHECK(a.onCard(card, 20) == Decision::Granted);

  CHECK(a.onCard(s.master(), 30) == Decision::EnterProgram);
  CHECK(a.onCard(card, 40) == Decision::CardRemoved);
  CHECK(s.count() == 0);
  CHECK(a.onCard(card, 50) == Decision::Denied);
}

static void test_master_twice_exits_program_mode() {
  RamStore s;
  AccessController a(s);
  CHECK(a.onCard(s.master(), 0) == Decision::EnterProgram);
  CHECK(a.onCard(s.master(), 1) == Decision::ExitProgram);
  CHECK(!a.programming());
  CHECK(a.onCard(U("11 22 33 44"), 2) == Decision::Denied);  // not enrolled by accident
}

static void test_remove_keeps_other_cards_in_order() {
  RamStore s;
  AccessController a(s);
  const char *ids[] = {"01 01 01 01", "02 02 02 02", "03 03 03 03"};
  for (auto id : ids) {
    a.onCard(s.master(), 0);
    a.onCard(U(id), 0);
  }
  CHECK(s.count() == 3);
  a.onCard(s.master(), 0);
  CHECK(a.onCard(U("02 02 02 02"), 0) == Decision::CardRemoved);
  CHECK(s.count() == 2);
  CHECK(s.get(0) == U("01 01 01 01"));
  CHECK(s.get(1) == U("03 03 03 03"));
}

static void test_lockout_and_recovery() {
  RamStore s;
  AccessController a(s, 3, 30000);
  a.onCard(s.master(), 0);
  a.onCard(U("AA AA AA AA"), 0);  // enrol a good card

  CHECK(a.onCard(U("11 11 11 11"), 1000) == Decision::Denied);
  CHECK(a.onCard(U("22 22 22 22"), 2000) == Decision::Denied);
  CHECK(a.onCard(U("33 33 33 33"), 3000) == Decision::LockedOut);
  CHECK(a.lockedOut(3001));
  // Even a valid card is ignored during lockout
  CHECK(a.onCard(U("AA AA AA AA"), 10000) == Decision::LockedOut);
  CHECK(a.onCard(s.master(), 20000) == Decision::LockedOut);
  // After 30 s the valid card works again and the counter resets
  CHECK(!a.lockedOut(33000));
  CHECK(a.onCard(U("AA AA AA AA"), 33000) == Decision::Granted);
  CHECK(a.failures() == 0);
}

static void test_success_resets_failure_count() {
  RamStore s;
  AccessController a(s, 3);
  a.onCard(s.master(), 0);
  a.onCard(U("AA AA AA AA"), 0);
  a.onCard(U("11 11 11 11"), 0);
  a.onCard(U("11 11 11 11"), 0);
  CHECK(a.onCard(U("AA AA AA AA"), 0) == Decision::Granted);
  CHECK(a.onCard(U("11 11 11 11"), 0) == Decision::Denied);  // would be LockedOut without the reset
}

static void test_lockout_survives_millis_overflow() {
  RamStore s;
  AccessController a(s, 1, 30000);
  uint32_t nearWrap = 0xFFFFFFFFu - 1000;  // millis() wraps after ~49.7 days
  CHECK(a.onCard(U("11 11 11 11"), nearWrap) == Decision::LockedOut);
  CHECK(a.lockedOut(nearWrap + 5000));     // wrapped past zero, still locked
  CHECK(!a.lockedOut(nearWrap + 31000));
}

static void test_store_full() {
  RamStore s;
  AccessController a(s);
  for (uint8_t i = 0; i < MAX_CARDS; i++) {
    Uid u = {4, {i, i, i, 0x77}};
    a.onCard(s.master(), 0);
    CHECK(a.onCard(u, 0) == Decision::CardAdded);
  }
  a.onCard(s.master(), 0);
  CHECK(a.onCard(U("FE FE FE FE"), 0) == Decision::StoreFull);
}

static void test_seven_byte_uid_is_distinct_from_four_byte_prefix() {
  RamStore s;
  AccessController a(s);
  a.onCard(s.master(), 0);
  a.onCard(U("04 A2 3B 1C 5D 80 81"), 0);
  CHECK(a.onCard(U("04 A2 3B 1C"), 0) == Decision::Denied);
  CHECK(a.onCard(U("04 A2 3B 1C 5D 80 81"), 0) == Decision::Granted);
}

int main() {
  test_parse();
  test_unknown_card_denied();
  test_enrol_then_grant_then_remove();
  test_master_twice_exits_program_mode();
  test_remove_keeps_other_cards_in_order();
  test_lockout_and_recovery();
  test_success_resets_failure_count();
  test_lockout_survives_millis_overflow();
  test_store_full();
  test_seven_byte_uid_is_distinct_from_four_byte_prefix();
  std::printf("%d checks, %d failed\n", checks, failures);
  return failures ? 1 : 0;
}
