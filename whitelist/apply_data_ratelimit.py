#!/usr/bin/env python3
"""Rate limit for group data after the channel check, like group text.

Run from the root of a Dutch-MeshCore/MeshCore checkout (dmc-dev, with the
channel whitelist of DMC #130).

DMC applies the per-type rate limit to group data (GRP_DATA) before it looks at
the channel lists, so data of a channel that is blocked or not whitelisted still
uses up the budget (default 5 per minute) and can push out data of an allowed
channel, for example fleet jobs. Group text is limited last for exactly this
reason. This patch does the same for group data: the limit is checked after the
block list and the whitelist.
"""
import re
import sys
from pathlib import Path

C = Path("examples/simple_repeater/Filter.cpp")


def sub_once(text, pattern, repl, what):
    new, n = re.subn(pattern, lambda m: repl, text, count=1, flags=re.S)
    if n != 1 or len(re.findall(pattern, text, flags=re.S)) != 1:
        sys.exit(f"apply_data_ratelimit: anchor not found exactly once: {what}")
    return new


def main():
    c = C.read_text(encoding="utf-8")
    if "whitelist_enabled" not in c:
        sys.exit("apply_data_ratelimit: this DMC version has no channel whitelist")
    if "dmc-wl: group data rate limit" in c:
        print("apply_data_ratelimit: already applied")
        return

    c = sub_once(c, r"if \(type != PAYLOAD_TYPE_GRP_TXT && overRateLimit\(type\)\) \{",
        "if (type != PAYLOAD_TYPE_GRP_TXT && type != PAYLOAD_TYPE_GRP_DATA && overRateLimit(type)) {",
        "early rate limit")
    c = sub_once(c,
        r"  if \(type == PAYLOAD_TYPE_GRP_DATA && packet->payload_len > PATH_HASH_SIZE \+ CIPHER_MAC_SIZE\) \{\n"
        r"    if \(channelListsDrop\(packet, packet->payload\[0\]\)\) return drop\(packet\);\n"
        r"  \}\n",
        "  if (type == PAYLOAD_TYPE_GRP_DATA) {\n"
        "    if (packet->payload_len > PATH_HASH_SIZE + CIPHER_MAC_SIZE &&\n"
        "        channelListsDrop(packet, packet->payload[0])) return drop(packet);\n"
        "    // dmc-wl: group data rate limit, after the channel lists like group text, so\n"
        "    // data the lists drop never uses up the budget of an allowed channel\n"
        "    if (overRateLimit(type)) {\n"
        "      FilterStat::recordRate(_cnt, type);\n"
        "      return drop(packet);\n"
        "    }\n"
        "  }\n",
        "group data block")
    C.write_text(c, encoding="utf-8")
    print("apply_data_ratelimit: patched Filter.cpp")


if __name__ == "__main__":
    main()