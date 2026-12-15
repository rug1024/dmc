#!/usr/bin/env python3
"""Adds a daily message limit for channels that are not on the whitelist.

Run from the root of a Dutch-MeshCore/MeshCore checkout, after
apply_whitelist.py. Off by default: without `filter whitelist limit <n>` the
whitelist works exactly as before and drops every unlisted channel.

New CLI:
  filter whitelist limit                 status
  filter whitelist limit <1-65534>       messages per day and unlisted channel
  filter whitelist limit off
  filter whitelist limit hour <0-23>     hour of the daily check, UTC (default 3)
  filter whitelist limit list            blocked and busiest channels
  filter whitelist limit reset           clear all counters and blocks
"""
import shutil
import sys
from pathlib import Path

from apply_whitelist import C, H, sub_once


def main():
    h = H.read_text(encoding="utf-8")
    c = C.read_text(encoding="utf-8")
    if "wl_channels" not in h:
        sys.exit("apply_channel_limit: run apply_whitelist.py first")
    if "wl_limit" in h:
        print("apply_channel_limit: already applied")
        return

    # ---------- Filter.h ----------
    h = sub_once(h, r'(#include "ChannelKey\.h"\n)', '#include "ChannelDayLimit.h"\n\\1', "ChannelKey.h include")
    # 32 bit on purpose: it starts past the padding at the end of the older
    # struct, so load() never takes padding bytes of an older file for a limit.
    h = sub_once(h, r"(  uint8_t wl_enabled = false;\n)",
        "\\1"
        "  // dmc-wl: messages per day for each channel not on the whitelist, 0 = none pass.\n"
        "  // 32 bit so it lies past the end padding of files written without it.\n"
        "  uint32_t wl_limit = 0;\n"
        "  uint32_t wl_limit_hour = 3;   // dmc-wl: hour of the daily check, UTC\n",
        "wl_enabled field")
    h = sub_once(h, r"(  uint32_t _wl_drops = 0;[^\n]*\n)",
        "\\1"
        "  ChannelDayLimit _day_limit;   // dmc-wl\n"
        "  FILESYSTEM *_limit_fs = nullptr;   // dmc-wl: where the daily check keeps its blocks\n"
        "\n"
        "  // dmc-wl: daily limit of unlisted channels\n"
        "  bool limitAllows(uint8_t channel_hash);\n"
        "  void limitTick(void);\n"
        "  void limitClear(void);\n"
        "  void saveLimitBlocks(void);\n"
        "  void loadLimitBlocks(void);\n"
        "  void limitStatus(char *reply);\n"
        "  void limitList(char *reply);\n"
        "  void limitCommand(FILESYSTEM *fs, const char **parts, int n, char *reply);\n",
        "_wl_drops member")
    h = sub_once(h, r"(    _advert\.clear\(\);\n)", "\\1    _day_limit.clear();   // dmc-wl\n", "resetPrefs")

    # ---------- Filter.cpp: forwarding decision ----------
    c = sub_once(c, r"if \(_prefs\.wl_enabled && whitelistCount\(\) > 0\) \{",
        "if (_prefs.wl_enabled && (whitelistCount() > 0 || _prefs.wl_limit > 0)) {",
        "whitelist condition")
    c = sub_once(c, r"      if \(!listed\) \{\n        _wl_drops\+\+;",
        "      if (!listed && !limitAllows(channel_hash)) {\n        _wl_drops++;",
        "whitelist drop")

    # ---------- Filter.cpp: CLI ----------
    c = sub_once(c, r"(_prefs\.wl_enabled \? \"on\" : \"off\", whitelistCount\(\), \(unsigned long\)_wl_drops,\n\s*whitelistState\(\)\);\n)",
        "\\1"
        "      if (_prefs.wl_limit > 0) {\n"
        "        size_t len = strlen(reply);\n"
        "        snprintf(reply + len, FILTER_REPLY_SIZE - len, \", unlisted max %lu/day\", (unsigned long)_prefs.wl_limit);\n"
        "      }\n",
        "whitelist status")
    c = sub_once(c, r"(      \} else if \(strcmp\(parts\[2\], \"list\"\) == 0\) \{\n        int page = \(n >= 4\))",
        "      } else if (strcmp(parts[2], \"limit\") == 0) {\n"
        "        limitCommand(fs, parts, n, reply);\n"
        "\\1",
        "whitelist list command")
    c = sub_once(c, r"\| remove <name>\]\"\);\n      \}\n",
        "| remove <name> | limit]\");\n      }\n",
        "whitelist usage")
    c = sub_once(c, r"(if \(whitelistCount\(\) == 0\)) return \" \(inactive: empty\)\";",
        "if (whitelistCount() == 0 && _prefs.wl_limit == 0) return \" (inactive: empty)\";",
        "whitelistState empty")

    # ---------- Filter.cpp: load() ----------
    c = sub_once(c, r"(  if \(fs == nullptr \|\| !fs->exists\(FILTER_PREFS_FILE\)\) return true;\n)",
        "  _limit_fs = fs;   // dmc-wl\n\\1", "start of load()")
    c = sub_once(c, r"(  if \(!FilterStat::fieldLoaded\(got, offsetof\(FilterPrefs, wl_enabled\), sizeof\(_prefs\.wl_enabled\)\)\) \{\n)",
        "  if (!FilterStat::fieldLoaded(got, offsetof(FilterPrefs, wl_limit), sizeof(_prefs.wl_limit))) {\n"
        "    _prefs.wl_limit = 0;\n"
        "  }\n"
        "  if (!FilterStat::fieldLoaded(got, offsetof(FilterPrefs, wl_limit_hour), sizeof(_prefs.wl_limit_hour))) {\n"
        "    _prefs.wl_limit_hour = 3;\n"
        "  }\n"
        "  if (_prefs.wl_limit > ChannelDayLimit::MAX_LIMIT) _prefs.wl_limit = 0;\n"
        "  if (_prefs.wl_limit_hour > 23) _prefs.wl_limit_hour = 3;\n"
        "\\1",
        "wl_enabled default in load()")
    c = sub_once(c, r"(  file\.close\(\);\n)(?=  return true;\n\}\n\nbool Filter::save\()",
        "\\1  loadLimitBlocks();   // dmc-wl\n", "end of load()")

    # ---------- Filter.cpp: new methods ----------
    c += r'''
// ---------------------------------------------------------------------------
// dmc-wl: daily limit for channels that are not on the whitelist
// ---------------------------------------------------------------------------

// Only the blocks of the last daily check are kept, 32 bytes at most once a
// day. They have their own file so a write cut short by a power loss cannot
// damage the filter settings. The running counters start again after a reboot.
static const char LIMIT_BLOCKS_FILE[] = "/filter_wlheld";

void Filter::saveLimitBlocks(void) {
  if (_limit_fs == nullptr) return;
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  _limit_fs->remove(LIMIT_BLOCKS_FILE);
  File file = _limit_fs->open(LIMIT_BLOCKS_FILE, FILE_O_WRITE);
#elif defined(RP2040_PLATFORM)
  File file = _limit_fs->open(LIMIT_BLOCKS_FILE, "w");
#else
  File file = _limit_fs->open(LIMIT_BLOCKS_FILE, "w", true);
#endif
  if (!file) return;
  file.write(_day_limit.heldBits(), ChannelDayLimit::HELD_BYTES);
  file.close();
}

void Filter::loadLimitBlocks(void) {
  if (_prefs.wl_limit == 0 || _limit_fs == nullptr || !_limit_fs->exists(LIMIT_BLOCKS_FILE)) return;
#if defined(RP2040_PLATFORM)
  File file = _limit_fs->open(LIMIT_BLOCKS_FILE, "r");
#else
  File file = _limit_fs->open(LIMIT_BLOCKS_FILE);
#endif
  if (!file) return;
  uint8_t bits[ChannelDayLimit::HELD_BYTES];
  if (file.read(bits, sizeof(bits)) == (int)sizeof(bits)) _day_limit.setHeldBits(bits);
  file.close();
}

// Runs the daily check when it is due.
void Filter::limitTick(void) {
  if (_prefs.wl_limit == 0) return;
  uint8_t before[ChannelDayLimit::HELD_BYTES];
  memcpy(before, _day_limit.heldBits(), sizeof(before));
  if (_day_limit.tick(_rtc->getCurrentTime(), millis(), (uint8_t)_prefs.wl_limit_hour, _prefs.wl_limit)
      && memcmp(before, _day_limit.heldBits(), sizeof(before)) != 0) {
    saveLimitBlocks();
  }
}

void Filter::limitClear(void) {
  _day_limit.clear();
  saveLimitBlocks();
}

bool Filter::limitAllows(uint8_t channel_hash) {
  if (_prefs.wl_limit == 0) return false;
  limitTick();
  return _day_limit.record(channel_hash, _prefs.wl_limit);
}

void Filter::limitStatus(char* reply) {
  if (_prefs.wl_limit == 0) {
    strcpy(reply, "> Filter: limit off");
    return;
  }
  limitTick();
  snprintf(reply, FILTER_REPLY_SIZE, "> Filter: limit %lu/day per unlisted channel, check %02u:00 UTC, %d blocked%s%s",
           (unsigned long)_prefs.wl_limit, (unsigned)_prefs.wl_limit_hour, _day_limit.blockedCount(_prefs.wl_limit),
           ChannelDayLimit::clockValid(_rtc->getCurrentTime()) ? "" : " (clock not set)",
           _prefs.wl_enabled ? whitelistState() : " (inactive: whitelist off)");
}

// "3c:120!" = hash byte, messages since the last check, ! = blocked.
// Blocked channels first, then by count; as many as fit one reply.
void Filter::limitList(char* reply) {
  limitTick();
  FilterStat::Buf b(reply, FILTER_REPLY_SIZE);
  uint8_t shown[ChannelDayLimit::HELD_BYTES] = {};
  int listed = 0;
  while (listed < 14) {
    int best = -1;
    uint32_t best_rank = 0;
    for (int i = 0; i < 256; i++) {
      if ((shown[i >> 3] >> (i & 7)) & 1) continue;
      uint32_t rank = _day_limit.count((uint8_t)i);
      if (_day_limit.blocked((uint8_t)i, _prefs.wl_limit)) rank += 0x10000UL;
      if (rank > best_rank) {
        best = i;
        best_rank = rank;
      }
    }
    if (best < 0) break;
    shown[best >> 3] |= (uint8_t)(1 << (best & 7));
    b.add("%s%02x:%u%s", listed > 0 ? " " : "", (unsigned)best, (unsigned)_day_limit.count((uint8_t)best),
          best_rank >= 0x10000UL ? "!" : "");
    listed++;
  }
  if (listed == 0) b.add("None");
  b.markTruncated("..");
}

void Filter::limitCommand(FILESYSTEM* fs, const char** parts, int n, char* reply) {
  _limit_fs = fs;
  limitTick();   // a check that is due still runs with the old hour and limit
  if (n <= 3) {
    limitStatus(reply);
  } else if (strcmp(parts[3], "off") == 0) {
    _prefs.wl_limit = 0;
    limitClear();
    save(fs);
    limitStatus(reply);
  } else if (strcmp(parts[3], "reset") == 0) {
    limitClear();
    strcpy(reply, "> Filter: limit counters and blocks cleared");
  } else if (strcmp(parts[3], "list") == 0) {
    if (_prefs.wl_limit == 0) limitStatus(reply);
    else limitList(reply);
  } else if (strcmp(parts[3], "hour") == 0) {
    long hour = n >= 5 ? cliNumber(parts[4]) : -1;
    if (hour < 0 || hour > 23) {
      strcpy(reply, "> Filter: error <hour> range is 0-23 (UTC)");
      return;
    }
    _prefs.wl_limit_hour = (uint32_t)hour;
    save(fs);
    snprintf(reply, FILTER_REPLY_SIZE, "> Filter: limit check at %02u:00 UTC", (unsigned)hour);
  } else {
    long limit = cliNumber(parts[3]);
    if (limit < 1 || limit > (long)ChannelDayLimit::MAX_LIMIT) {
      strcpy(reply, "> filter whitelist limit [<1-65534 per day> | off | hour <0-23> | list | reset]");
      return;
    }
    if (_prefs.wl_limit == 0) limitClear();   // a stale block must not come back
    _prefs.wl_limit = (uint32_t)limit;
    save(fs);
    limitStatus(reply);
  }
}
'''

    H.write_text(h, encoding="utf-8")
    C.write_text(c, encoding="utf-8")
    shutil.copy(Path(__file__).resolve().parent / "ChannelDayLimit.h", H.parent / "ChannelDayLimit.h")
    print("apply_channel_limit: patched Filter.h and Filter.cpp")


if __name__ == "__main__":
    main()
