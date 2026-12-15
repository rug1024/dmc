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
//
// The clock can be corrected at any time (mesh sync, GPS, admin), and a check
// that runs too early releases channels, because it finds few messages. So the
// uptime decides how much time really passed, and the clock only says when the
// check hour is:
//  - a correction of up to CLOCK_TOLERANCE is taken as drift: a check hour it
//    skips over still counts as passed
//  - a larger one is a new clock: only the time that passed by uptime is
//    looked at, on the new clock
//  - two checks are at least MIN_GAP apart, so a clock set back over the check
//    hour does not run the check twice
//  - if a correction skipped the check hour, the check is made up after OVERDUE
class ChannelDayLimit {
public:
  static const uint32_t DAY_SECS = 86400UL;
  static const uint32_t DAY_MS = 86400000UL;
  static const uint32_t MIN_GAP_MS = 6 * 3600000UL;
  static const uint32_t OVERDUE_MS = 30 * 3600000UL;
  static const int32_t CLOCK_TOLERANCE_SECS = 900;   // mesh sync corrects up to 600 s
  // An unset clock starts in the past (2024); anything before 2026 is not set.
  static const uint32_t CLOCK_VALID_FROM = 1767225600UL;
  static const uint16_t MAX_LIMIT = 65534;   // counters saturate at 65535
  static const int HELD_BYTES = 32;

private:
  uint16_t _count[256];
  uint8_t _held[HELD_BYTES];   // one bit per hash byte: blocked by the last check
  uint32_t _seen;              // clock at the last tick
  uint32_t _seen_ms;           // uptime at the last tick
  uint32_t _last_ms;           // uptime of the last check, or of the start
  bool _started;
  bool _checked;               // a check has run since the start

  // `quiet`: a whole period without any message followed the counted one
  void check(uint32_t limit, bool quiet) {
    for (int i = 0; i < 256; i++) {
      uint8_t bit = (uint8_t)(1 << (i & 7));
      if (!quiet && _count[i] > limit) _held[i >> 3] |= bit;
      else _held[i >> 3] &= (uint8_t)~bit;
      _count[i] = 0;
    }
    _checked = true;
  }

  // Check hours passed since the last tick.
  uint32_t checkHoursPassed(uint32_t now, uint32_t elapsed_secs, uint8_t hour) const {
    uint32_t from = _seen;
    int32_t correction = (int32_t)(now - _seen - elapsed_secs);
    if (correction > CLOCK_TOLERANCE_SECS || correction < -CLOCK_TOLERANCE_SECS) from = now - elapsed_secs;
    if (from >= now) return 0;
    uint32_t offset = (uint32_t)hour * 3600UL;
    return (now - offset) / DAY_SECS - (from - offset) / DAY_SECS;
  }

public:
  ChannelDayLimit() { clear(); }

  void clear() {
    memset(_count, 0, sizeof(_count));
    memset(_held, 0, sizeof(_held));
    _seen = 0;
    _seen_ms = 0;
    _last_ms = 0;
    _started = false;
    _checked = false;
  }

  static bool clockValid(uint32_t now) { return now >= CLOCK_VALID_FROM; }

  // Call before every use, and before the hour or the limit is changed.
  // True when the daily check ran.
  bool tick(uint32_t now, uint32_t now_ms, uint8_t hour, uint32_t limit) {
    if (!_started) {
      _started = true;
      _seen = now;
      _seen_ms = now_ms;
      _last_ms = now_ms;
      return false;
    }
    uint32_t since_check = now_ms - _last_ms;
    uint32_t periods;   // since the last tick; all counts are from before the first one

    if (!clockValid(now)) {
      periods = since_check / DAY_MS;
      _last_ms += periods * DAY_MS;
    } else {
      periods = checkHoursPassed(now, (now_ms - _seen_ms) / 1000UL, hour);
      if (periods == 1 && _checked && since_check < MIN_GAP_MS) periods = 0;
      if (periods == 0 && since_check >= OVERDUE_MS) periods = 1;
      if (periods > 0) _last_ms = now_ms;
    }
    _seen = now;
    _seen_ms = now_ms;
    if (periods == 0) return false;
    check(limit, periods > 1);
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
