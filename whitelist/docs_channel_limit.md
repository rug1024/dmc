### Daily limit for channels that are not on the whitelist (GRP_TXT, GRP_DATA)
**Usage:**
- `filter whitelist limit`
- `filter whitelist limit <n>`
- `filter whitelist limit off`
- `filter whitelist limit hour <hour>`
- `filter whitelist limit list`
- `filter whitelist limit reset`

**Parameters:**
- `n`: Messages per day for each channel that is not on the whitelist (1-65534).
- `hour`: Hour of the daily check in UTC (0-23).

**Default:** `off`, hour `3`

**Note:** With the limit off, the whitelist drops every unlisted channel. With a limit, each unlisted channel may send `n` messages; from the next one on it is blocked at once. At the daily check, channels that went over stay blocked until the next check and all others start again at zero. Messages of a blocked channel keep counting, so it only comes back after a day within its limit. Group text and group data count together. A message counts when it reaches the limit, even if a later rule (malformed, age, text rules, rate) drops it: the limit is about how busy a channel is, not about how much of it was forwarded. Listed channels are never limited.

The limit needs `filter on` and `filter whitelist on`. Unlike the plain whitelist it also acts on an empty list: then every channel is limited. The repeater has no key for unlisted channels, so it cannot tell public and private ones apart, and channels that share a hash byte (256 values) share a budget. Senders cannot be told apart either. While the clock is not set, the check runs every 24 hours of uptime. A corrected clock does not release channels early: two checks are at least 6 hours apart, and a check hour that a correction skipped is made up at the latest 30 hours after the last check.

`list` shows hash byte and message count since the last check for up to 14 channels, blocked ones first, `!` marks a blocked channel, e.g. `3c:120! 7f:12`. `reset` clears all counters and blocks. Blocks of the last check survive a reboot, the running counters do not.
