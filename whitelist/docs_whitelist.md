### Channel whitelist (GRP_TXT)
**Usage:**
- `filter whitelist`
- `filter whitelist on|off`
- `filter whitelist list [page]`
- `filter whitelist add <#name | Public | 0xNN>`
- `filter whitelist add hash <#name | Public | 0xNN>`
- `filter whitelist remove <#name | Public | 0xNN>`

**Parameters:**
- `name`: Channel name to allow, starting with `#`, or `Public`.
- `0xNN`: A channel hash byte as two hex digits, e.g. `0x3c`, for a private channel whose key the repeater does not know. Always matches on the byte alone.
- `page`: Page of the list; pages are cut to fit the reply (default 1).

**Default:** `off`, empty

**Note:** With the whitelist on and at least one channel listed, group-text packets are only forwarded when their channel is on the list; an empty list never blocks. A plain `add` of a name checks the MAC under the channel's key, so only that channel passes. `add hash` and `0xNN` pass every channel with that hash byte, including other channels that share it (about one in 256 per entry). The block list is checked first; the whitelist only acts while `filter` is on, and in dry-run it counts but forwards. `filter whitelist` shows the state, the number of channels, the drops since the last `clear stats`, and why it does not act (`inactive: filter off`, `inactive: empty`, `dry-run`). Other packet types are not affected. Up to 16 channels.

---

