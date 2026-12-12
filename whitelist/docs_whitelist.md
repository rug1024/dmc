### Channel whitelist (GRP_TXT)
**Usage:**
- `filter whitelist`
- `filter whitelist on|off`
- `filter whitelist list [page]`
- `filter whitelist add <#name | Public>`
- `filter whitelist add hash <#name | Public>`
- `filter whitelist remove <#name | Public>`

**Parameters:**
- `name`: Channel name to allow, starting with `#`, or `Public`. Any other name is refused.
- `page`: Page of the list, 8 channels per page (default 1).

**Default:** `off`, empty

**Note:** With the whitelist on and at least one channel listed, group-text packets are only forwarded when their channel is on the list; an empty list never blocks. Matching works as for `filter channel`: a plain `add` checks the MAC under the channel's key, `add hash` passes on the hash byte alone (needed for private channels, whose key the repeater does not know). The block list is checked first and dry-run is honoured. Other packet types are not affected. `filter whitelist` shows the state, the number of channels and the drops since the last `clear stats`. Up to 16 channels.

---

