// AccessController.h
// Hardware-independent access logic: card list, master card, enrol/remove mode,
// lockout after repeated failures. No Arduino headers here, so the same code is
// unit tested on a PC (see test/) and runs unchanged on the Uno.
#pragma once
#include <stdint.h>
#include <string.h>

static const uint8_t UID_MAX_LEN = 7;   // MIFARE UIDs are 4, 7 or 10 bytes; Classic/Ultralight use 4 or 7
static const uint8_t MAX_CARDS = 20;

struct Uid {
  uint8_t len;
  uint8_t bytes[UID_MAX_LEN];

  bool operator==(const Uid &o) const { return len == o.len && memcmp(bytes, o.bytes, len) == 0; }
};

enum class Decision : uint8_t {
  Granted,         // known card, open the door
  Denied,          // unknown card
  LockedOut,       // too many failures, ignoring cards for a while
  EnterProgram,    // master card: next card will be added or removed
  ExitProgram,     // master card again: leave programming mode
  CardAdded,
  CardRemoved,
  StoreFull,
};

// Storage interface so the logic can use EEPROM on the board and RAM in tests.
class CardStore {
 public:
  virtual ~CardStore() {}
  virtual uint8_t count() const = 0;
  virtual Uid get(uint8_t i) const = 0;
  virtual void set(uint8_t i, const Uid &uid) = 0;
  virtual void setCount(uint8_t n) = 0;
  virtual Uid master() const = 0;
};

class AccessController {
 public:
  AccessController(CardStore &store, uint8_t maxFailures = 3, uint32_t lockoutMs = 30000)
      : store_(store), maxFailures_(maxFailures), lockoutMs_(lockoutMs) {}

  Decision onCard(const Uid &uid, uint32_t nowMs) {
    if (lockedUntil_ != 0) {
      if ((int32_t)(nowMs - lockedUntil_) < 0) return Decision::LockedOut;
      lockedUntil_ = 0;
      failures_ = 0;
    }

    if (uid == store_.master()) {
      programming_ = !programming_;
      failures_ = 0;
      return programming_ ? Decision::EnterProgram : Decision::ExitProgram;
    }

    if (programming_) {
      programming_ = false;  // one card per master tap keeps the flow predictable
      int idx = find(uid);
      if (idx >= 0) {
        removeAt((uint8_t)idx);
        return Decision::CardRemoved;
      }
      if (store_.count() >= MAX_CARDS) return Decision::StoreFull;
      store_.set(store_.count(), uid);
      store_.setCount(store_.count() + 1);
      return Decision::CardAdded;
    }

    if (find(uid) >= 0) {
      failures_ = 0;
      return Decision::Granted;
    }

    if (++failures_ >= maxFailures_) {
      lockedUntil_ = nowMs + lockoutMs_;
      if (lockedUntil_ == 0) lockedUntil_ = 1;  // 0 means "not locked"
      return Decision::LockedOut;
    }
    return Decision::Denied;
  }

  bool programming() const { return programming_; }
  bool lockedOut(uint32_t nowMs) const { return lockedUntil_ != 0 && (int32_t)(nowMs - lockedUntil_) < 0; }
  uint8_t failures() const { return failures_; }

  int find(const Uid &uid) const {
    for (uint8_t i = 0; i < store_.count(); i++)
      if (store_.get(i) == uid) return i;
    return -1;
  }

 private:
  void removeAt(uint8_t idx) {
    uint8_t n = store_.count();
    for (uint8_t i = idx; i + 1 < n; i++) store_.set(i, store_.get(i + 1));
    store_.setCount(n - 1);
  }

  CardStore &store_;
  uint8_t maxFailures_;
  uint32_t lockoutMs_;
  uint8_t failures_ = 0;
  uint32_t lockedUntil_ = 0;
  bool programming_ = false;
};

// Parse "DE AD BE EF" or "DEADBEEF" into a Uid. Returns false on bad input.
inline bool parseUid(const char *s, Uid &out) {
  out.len = 0;
  int nibble = -1;
  for (; *s; s++) {
    char c = *s;
    int v;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
    else if (c == ' ' || c == ':' || c == '-') continue;
    else return false;
    if (nibble < 0) nibble = v;
    else {
      if (out.len >= UID_MAX_LEN) return false;
      out.bytes[out.len++] = (uint8_t)(nibble << 4 | v);
      nibble = -1;
    }
  }
  return nibble < 0 && (out.len == 4 || out.len == 7);
}
