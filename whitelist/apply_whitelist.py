#!/usr/bin/env python3
"""Adds a channel whitelist to the DutchMeshCore repeater packet filter.

Run from the root of a Dutch-MeshCore/MeshCore checkout (branch dmc-dev).
Every change is anchored on existing code; if an anchor is missing (because
upstream changed), the script stops with an error instead of patching blindly.

New CLI:
  filter whitelist                       status (on/off, entries, dropped)
  filter whitelist on | off
  filter whitelist add [hash] <#name|Public>
  filter whitelist remove <#name|Public>
  filter whitelist list [page]           8 entries per page

With the whitelist on and at least one entry, a GRP_TXT (channel message) is
only forwarded when its channel is on the list. An empty list never blocks.
The block list (filter channel) still applies first. Dry-run is honoured.
Direct messages, adverts, group data etc. are not touched.
"""
import re
import sys
from pathlib import Path

H = Path("examples/simple_repeater/Filter.h")
C = Path("examples/simple_repeater/Filter.cpp")


def sub_once(text, pattern, repl, what):
    # repl is literal C code; only the marker \1 stands for the matched anchor
    # (a callable keeps re from reading C escapes such as '\0' as its own)
    new, n = re.subn(pattern, lambda m: repl.replace("\\1", m.group(1) if m.re.groups else m.group(0)), text, count=1, flags=re.S)
    if n != 1 or len(re.findall(pattern, text, flags=re.S)) != 1:
        sys.exit(f"apply_whitelist: anchor not found exactly once: {what}")
    return new


def main():
    h = H.read_text(encoding="utf-8")
    c = C.read_text(encoding="utf-8")
    if "wl_channels" in h:
        print("apply_whitelist: already applied")
        return

    # ---------- Filter.h ----------
    h = sub_once(h, r"(\n\};\s*\nclass Filter \{)",
        "\n  // dmc-wl: channel whitelist, appended so older /filter_prefs files load it as empty/off\n"
        "  FilterChannel wl_channels[FILTER_CHANNEL_COUNT];\n"
        "  uint8_t wl_hash_only[FILTER_CHANNEL_COUNT] = {};\n"
        "  uint8_t wl_enabled = false;\\1",
        "end of FilterPrefs")
    h = sub_once(h, r"(  uint32_t _rng_state;\n)",
        "\\1  uint32_t _wl_drops = 0;   // dmc-wl: channel messages dropped by the whitelist\n",
        "_rng_state member")
    h = sub_once(h, r"void resetStats\(void\) \{ _cnt\.reset\(\); \}",
        "void resetStats(void) { _cnt.reset(); _wl_drops = 0; }",
        "resetStats")
    h = sub_once(h, r"(  bool removeChannel\(const char \*name\);\n)",
        "\\1"
        "  bool addWhitelist(const char *name, bool hash_only = false);\n"
        "  bool removeWhitelist(const char *name);\n"
        "  int whitelistCount(void) const;\n"
        "  void listWhitelist(char *out_buf, size_t out_size, int page);\n",
        "removeChannel declaration")

    c = sub_once(c, r"(#include <limits\.h>\n)", "\\1#include <stdlib.h>   // dmc-wl: atoi\n", "limits.h include")

    # ---------- Filter.cpp: forwarding decision ----------
    c = sub_once(c, r"(FilterStat::recordChannel\(_cnt, i\);\s*return drop\(packet\);\s*\}\n)",
        "\\1"
        "\n"
        "    // dmc-wl: with the whitelist on and not empty, only listed channels pass\n"
        "    if (_prefs.wl_enabled && whitelistCount() > 0) {\n"
        "      bool listed = false;\n"
        "      for (int i=0; i<FILTER_CHANNEL_COUNT && !listed; i++) {\n"
        "        FilterChannel &wl = _prefs.wl_channels[i];\n"
        "        if (wl.name[0] == '\\0') continue;\n"
        "        if (channel_hash != wl.channel.hash[0]) continue;\n"
        "        if (!_prefs.wl_hash_only[i] && !channelKeyMatch(packet, wl.channel.secret)) continue;\n"
        "        listed = true;\n"
        "      }\n"
        "      if (!listed) {\n"
        "        _wl_drops++;\n"
        "        return drop(packet);\n"
        "      }\n"
        "    }\n",
        "block-list loop in allowPacketForward")

    # ---------- Filter.cpp: CLI, two-word form ----------
    c = sub_once(c, r"(    \} else if \(strcmp\(parts\[1\], \"allow\"\) == 0\) \{\n      strcpy\(reply, FILTER_ALLOW_HELP\);)",
        "    } else if (strcmp(parts[1], \"whitelist\") == 0) {\n"
        "      snprintf(reply, FILTER_REPLY_SIZE, \"> Filter: whitelist %s, %d channels, %lu dropped%s\",\n"
        "               _prefs.wl_enabled ? \"on\" : \"off\", whitelistCount(), (unsigned long)_wl_drops,\n"
        "               (_prefs.wl_enabled && whitelistCount() == 0) ? \" (empty: inactive)\" : \"\");\n"
        "\\1",
        "two-word 'allow' help")

    # ---------- Filter.cpp: CLI, three+ words ----------
    c = sub_once(c, r"(\n(\s*)// hash\s*\n\s*\} else if \(strcmp\(parts\[1\], \"hash\"\) == 0\) \{)",
        "\n"
        "    // dmc-wl: whitelist\n"
        "    } else if (strcmp(parts[1], \"whitelist\") == 0) {\n"
        "      if (strcmp(parts[2], \"on\") == 0 || strcmp(parts[2], \"off\") == 0) {\n"
        "        _prefs.wl_enabled = strcmp(parts[2], \"on\") == 0;\n"
        "        snprintf(reply, FILTER_REPLY_SIZE, \"> Filter: whitelist %s%s\", _prefs.wl_enabled ? \"on\" : \"off\",\n"
        "                 (_prefs.wl_enabled && whitelistCount() == 0) ? \" (empty: inactive)\" : \"\");\n"
        "        save(fs);\n"
        "      } else if (strcmp(parts[2], \"list\") == 0) {\n"
        "        int page = (n >= 4) ? atoi(parts[3]) : 1;\n"
        "        listWhitelist(reply, FILTER_REPLY_SIZE, page < 1 ? 1 : page);\n"
        "      } else if (n >= 5 && strcmp(parts[2], \"add\") == 0 && strcmp(parts[3], \"hash\") == 0) {\n"
        "        if (!validChannelName(parts[4])) {\n"
        "          strcpy(reply, FILTER_CHANNEL_NAME_ERR);\n"
        "        } else if (addWhitelist(parts[4], true)) {\n"
        "          snprintf(reply, FILTER_REPLY_SIZE, \"> Filter: whitelist %s added (hash only)\", parts[4]);\n"
        "          save(fs);\n"
        "        } else {\n"
        "          strcpy(reply, \"Failed\");\n"
        "        }\n"
        "      } else if (n >= 4 && strcmp(parts[2], \"add\") == 0) {\n"
        "        if (!validChannelName(parts[3])) {\n"
        "          strcpy(reply, FILTER_CHANNEL_NAME_ERR);\n"
        "        } else if (addWhitelist(parts[3])) {\n"
        "          snprintf(reply, FILTER_REPLY_SIZE, \"> Filter: whitelist %s added\", parts[3]);\n"
        "          save(fs);\n"
        "        } else {\n"
        "          strcpy(reply, \"Failed\");\n"
        "        }\n"
        "      } else if (n >= 4 && strcmp(parts[2], \"remove\") == 0) {\n"
        "        if (removeWhitelist(parts[3])) {\n"
        "          snprintf(reply, FILTER_REPLY_SIZE, \"> Filter: whitelist %s removed\", parts[3]);\n"
        "          save(fs);\n"
        "        } else {\n"
        "          strcpy(reply, \"Failed\");\n"
        "        }\n"
        "      } else {\n"
        "        strcpy(reply, \"> filter whitelist [on | off | list [page] | add [hash] | remove] <#name | Public>\");\n"
        "      }\n"
        "\\1",
        "'// hash' section in handleCommand")

    # ---------- Filter.cpp: load() ----------
    c = sub_once(c, r"(    _prefs\.snr_min = FILTER_SNR_OFF;\n  \}\n)",
        "\\1"
        "  // dmc-wl\n"
        "  if (!FilterStat::fieldLoaded(got, offsetof(FilterPrefs, wl_channels), sizeof(_prefs.wl_channels))) {\n"
        "    for (int i = 0; i < FILTER_CHANNEL_COUNT; i++) _prefs.wl_channels[i] = FilterChannel();\n"
        "  }\n"
        "  if (!FilterStat::fieldLoaded(got, offsetof(FilterPrefs, wl_hash_only), sizeof(_prefs.wl_hash_only))) {\n"
        "    memset(_prefs.wl_hash_only, 0, sizeof(_prefs.wl_hash_only));\n"
        "  }\n"
        "  if (!FilterStat::fieldLoaded(got, offsetof(FilterPrefs, wl_enabled), sizeof(_prefs.wl_enabled))) {\n"
        "    _prefs.wl_enabled = false;\n"
        "  }\n",
        "snr_min default in load()")
    c = sub_once(c, r"(\n  if \(_prefs\.snr_min != FILTER_SNR_OFF\) _prefs\.snr_min = constrain\()",
        "\n"
        "  // dmc-wl: sanitise, and derive every key from the stored name\n"
        "  _prefs.wl_enabled = constrain(_prefs.wl_enabled, 0, 1);\n"
        "  for (int i = 0; i < FILTER_CHANNEL_COUNT; i++) {\n"
        "    FilterChannel& wl = _prefs.wl_channels[i];\n"
        "    wl.name[sizeof(wl.name) - 1] = '\\0';\n"
        "    if (wl.name[0] != '\\0' && !validChannelName(wl.name)) wl = FilterChannel();\n"
        "    if (wl.name[0] != '\\0') getChannelHash(wl.name, &wl.channel);\n"
        "    _prefs.wl_hash_only[i] = constrain(_prefs.wl_hash_only[i], 0, 1);\n"
        "  }\\1",
        "snr_min constrain in load()")

    # ---------- Filter.cpp: new methods ----------
    c += r'''

// ---------------------------------------------------------------------------
// dmc-wl: channel whitelist
// ---------------------------------------------------------------------------

int Filter::whitelistCount(void) const {
  int count = 0;
  for (int i = 0; i < FILTER_CHANNEL_COUNT; i++) {
    if (_prefs.wl_channels[i].name[0] != '\0') count++;
  }
  return count;
}

// Adding a channel that is already listed switches its match mode.
bool Filter::addWhitelist(const char* name, bool hash_only) {
  if (!validChannelName(name) || strlen(name) >= sizeof(FilterChannel::name)) return false;

  int free_slot = -1;
  for (int i = 0; i < FILTER_CHANNEL_COUNT; i++) {
    FilterChannel &wl = _prefs.wl_channels[i];
    if (wl.name[0] == '\0') {
      if (free_slot < 0) free_slot = i;
    } else if (strncmp(wl.name, name, sizeof(wl.name) - 1) == 0) {
      _prefs.wl_hash_only[i] = hash_only;
      return true;
    }
  }
  if (free_slot < 0) return false;

  FilterChannel &wl = _prefs.wl_channels[free_slot];
  memset(wl.name, 0, sizeof(wl.name));
  strncpy(wl.name, name, sizeof(wl.name) - 1);
  getChannelHash(name, &wl.channel);
  _prefs.wl_hash_only[free_slot] = hash_only;
  return true;
}

bool Filter::removeWhitelist(const char* name) {
  if (name == nullptr || name[0] == '\0') return false;
  for (int i = 0; i < FILTER_CHANNEL_COUNT; i++) {
    FilterChannel &wl = _prefs.wl_channels[i];
    if (strcmp(wl.name, name) == 0) {
      wl = FilterChannel();
      _prefs.wl_hash_only[i] = 0;
      return true;
    }
  }
  return false;
}

void Filter::listWhitelist(char *out_buf, size_t out_size, int page) {
  if (out_buf == nullptr || out_size == 0) return;
  FilterStat::Buf b(out_buf, out_size);

  const int per_page = 8;
  int total = whitelistCount();
  if (total == 0) {
    b.add("None");
    return;
  }
  int pages = (total + per_page - 1) / per_page;
  if (page > pages) page = pages;
  b.add("%d/%d ", page, pages);

  char channel_hex[4];
  int idx = 0, listed = 0;
  for (int i = 0; i < FILTER_CHANNEL_COUNT && listed < per_page; i++) {
    const char *name = _prefs.wl_channels[i].name;
    if (name[0] == '\0') continue;
    if (idx++ < (page - 1) * per_page) continue;
    mesh::Utils::toHex(channel_hex, _prefs.wl_channels[i].channel.hash, 1);
    const char *mode = _prefs.wl_hash_only[i] ? " hash" : "";
    b.add(listed > 0 ? ",%s (%s%s)" : "%s (%s%s)", name, channel_hex, mode);
    listed++;
  }
  b.markTruncated("..");
}
'''

    H.write_text(h, encoding="utf-8")
    C.write_text(c, encoding="utf-8")
    print("apply_whitelist: patched Filter.h and Filter.cpp")


if __name__ == "__main__":
    main()
