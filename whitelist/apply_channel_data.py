#!/usr/bin/env python3
"""Makes the channel filters cover group data (GRP_DATA) too.

Run from the root of a Dutch-MeshCore/MeshCore checkout, after
apply_whitelist.py. Group data is what apps send over a channel instead of
text. It starts with the same channel hash and MAC as a group text, but DMC
only checks group text. With this patch the block list, the whitelist and the
daily limit decide about a channel as a whole. The malformed scan, the age
limit and the sender/text rules read a message and stay with group text.
"""
import sys

from apply_whitelist import C, sub_once


def main():
    c = C.read_text(encoding="utf-8")
    if "_wl_drops" not in c:
        sys.exit("apply_channel_data: run apply_whitelist.py first")
    if "is_text" in c:
        print("apply_channel_data: already applied")
        return

    # like group text, group data is rate limited last, so dropped channels
    # do not use up the budget of the allowed ones
    c = sub_once(c, r"if \(type != PAYLOAD_TYPE_GRP_TXT && overRateLimit\(type\)\)",
        "if (type != PAYLOAD_TYPE_GRP_TXT && type != PAYLOAD_TYPE_GRP_DATA && overRateLimit(type))",
        "early rate limit")
    c = sub_once(c, r"  // channels\n  if \(type == PAYLOAD_TYPE_GRP_TXT\) \{\n",
        "  // channels; dmc-wl: group data carries the same channel hash and MAC as group text\n"
        "  if (type == PAYLOAD_TYPE_GRP_TXT || type == PAYLOAD_TYPE_GRP_DATA) {\n"
        "    bool is_text = type == PAYLOAD_TYPE_GRP_TXT;   // only text has content to check\n",
        "channels section")
    c = sub_once(c, r"bool want_malformed = _prefs\.filter_malformed &&",
        "bool want_malformed = is_text && _prefs.filter_malformed &&", "want_malformed")
    c = sub_once(c, r"bool want_rules = hasContentRules\(\);",
        "bool want_rules = is_text && hasContentRules();", "want_rules")
    c = sub_once(c, r"bool want_content = want_rules \|\| _prefs\.age_mins > 0;",
        "bool want_content = want_rules || (is_text && _prefs.age_mins > 0);", "want_content")

    C.write_text(c, encoding="utf-8")
    print("apply_channel_data: patched Filter.cpp")


if __name__ == "__main__":
    main()
