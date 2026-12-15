#pragma once

#include <stdint.h>
#include <string.h>

// Daily message budget per channel hash byte, for channels that are not on the
// whitelist. A channel over its budget is blocked at once. At the daily check
// every channel that went over stays blocked until the next check; all others
// start again at zero. Messages of a blocked channel keep counting, so a
// channel only comes back after a day within its budget.
//
// The repeater has no key for these channels, so the hash byte is all it knows:
// channels that share one share a budget.
//
// Pure logic, clocks are passed in. The check runs at `hour` UTC. While the
// clock is not set it runs every 24 hours of uptime instead.
class ChannelDayLimit {
public:
  static const uint32_t DAY_SECS = 86400UL;
  static const uint32_t DAY_MS = 86400000UL;
  // An unset clock starts in the past (2024); anything before 2026 is not set.
  static const uint32_t CLOCK_VALID_FROM = 1767225600UL;
  static const uint16_t MAX_LIMIT = 65534;   // counters saturate at 65535
  static const int HELD_BYTES = 32;

private:
  uint16_t _count[256];
  uint8_t _held[HELD_BYTES];   // one bit per hash byte: blocked by the last check
  uint32_t _day;
  uint32_t _last_ms;           // uptime of the last check
  bool _have_day;
  bool _started;

  // `quiet`: a whole day without any channel message has passed since
  void check(uint32_t limit, bool quiet, uint32_t now_ms) {
    for (int i = 0; i < 256; i++) {
      uint8_t bit = (uint8_t)(1 << (i & 7));
      if (!quiet && _count[i] > limit) _held[i >> 3] |= bit;
      else _held[i >> 3] &= (uint8_t)~bit;
      _count[i] = 0;
    }
    _last_ms = now_ms;
  }

public:
  ChannelDayLimit() { clear(); }

  void clear() {
    memset(_count, 0, sizeof(_count));
    memset(_held, 0, sizeof(_held));
    _day = 0;
    _last_ms = 0;
    _have_day = false;
    _started = false;
  }

  static bool clockValid(uint32_t now) { return now >= CLOCK_VALID_FROM; }

  // The check hour changed: take the current day as the new starting point.
  void resync() { _have_day = false; }

  // Call before every use. True when the daily check ran.
  bool tick(uint32_t now, uint32_t now_ms, uint8_t hour, uint32_t limit) {
    if (!_started) {
      _started = true;
      _last_ms = now_ms;
    }
    if (!clockValid(now)) {
      _have_day = false;
      if (now_ms - _last_ms < DAY_MS) return false;
      check(limit, false, now_ms);
      return true;
    }
    uint32_t day = (now - (uint32_t)hour * 3600UL) / DAY_SECS;
    if (!_have_day || day < _day) {   // clock was just set, or stepped back
      _have_day = true;
      _day = day;
      return false;
    }
    if (day == _day) return false;
    // A day was skipped. Only believe that when the uptime agrees; otherwise
    // the clock was corrected, which must not release anybody.
    bool quiet = day - _day > 1 && now_ms - _last_ms > DAY_MS;
    _day = day;
    check(limit, quiet, now_ms);
    return true;
  }

  // Counts one message; true when it may be forwarded.
  bool record(uint8_t hash, uint32_t limit) {
    if (_count[hash] < 0xFFFF) _count[hash]++;
    return !blocked(hash, limit);
  }

  bool held(uint8_t hash) const { return (_held[hash >> 3] >> (hash & 7)) & 1; }
  bool blocked(uint8_t hash, uint32_t limit) const { return held(hash) || _count[hash] > limit; }
  uint16_t count(uint8_t hash) const { return _count[hash]; }

  int blockedCount(uint32_t limit) const {
    int n = 0;
    for (int i = 0; i < 256; i++) {
      if (blocked((uint8_t)i, limit)) n++;
    }
    return n;
  }

  const uint8_t* heldBits() const { return _held; }
  void setHeldBits(const uint8_t* bits) { memcpy(_held, bits, sizeof(_held)); }
};
