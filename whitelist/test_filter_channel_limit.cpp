#include <gtest/gtest.h>

// The daily limit for channels that are not on the whitelist: each may send a
// number of messages per day, is blocked at once when it goes over, and stays
// blocked past the daily check for as long as it keeps going over.
#include "../../examples/simple_repeater/Filter.h"

mesh::Identity::Identity() { memset(pub_key, 0, sizeof(pub_key)); }

namespace {

const uint32_t DAY = 86400;
const uint32_t NOON = 1767225600UL + 340 * DAY + 12 * 3600;   // 12:00 UTC
const char* PREFS = "/filter_prefs";

class TestClock : public mesh::RTCClock {
  uint32_t _now = NOON;
public:
  uint32_t getCurrentTime() override { return _now; }
  void setCurrentTime(uint32_t time) override { _now = time; }
};

struct LimitTest : ::testing::Test {
  ClientACL acl;
  TestClock clock;
  FsMock disk{true};
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];
  mesh::GroupChannel listed;
  uint8_t noisy, calm;

  const char* run(Filter& f, const char* cmd) {
    char buf[64];
    strncpy(buf, cmd, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    reply[0] = '\0';
    f.handleCommand(&disk, buf, reply);
    return reply;
  }
  const char* run(const char* cmd) { return run(filter, cmd); }

  bool send(Filter& f, uint8_t hash) {
    mesh::Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_GRP_TXT << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 0);
    memset(p.payload, 0, sizeof(p.payload));
    uint8_t plain[16] = { 0x00, 0xF1, 0x53, 0x65, 0x00, 'a', ':', ' ', 'h', 'i' };
    p.payload[0] = hash;
    p.payload_len = PATH_HASH_SIZE + mesh::Utils::encryptThenMAC(listed.secret, &p.payload[PATH_HASH_SIZE], plain, sizeof(plain));
    return f.allowPacketForward(&p);
  }
  // sends n messages, returns how many were forwarded
  int burst(uint8_t hash, int n) {
    int passed = 0;
    for (int i = 0; i < n; i++) passed += send(filter, hash);
    return passed;
  }
  void advance(uint32_t secs) {
    clock.setCurrentTime(clock.getCurrentTime() + secs);
    g_mock_millis += secs * 1000;
  }

  void SetUp() override {
    g_mock_millis = 1000;
    ASSERT_TRUE(filter.load(&disk));
    ASSERT_TRUE(Filter::getChannelHash("#listed", &listed));
    noisy = (uint8_t)(listed.hash[0] + 1);
    calm = (uint8_t)(listed.hash[0] + 2);
    run("filter on");
    run("filter rate 5 0 0");   // the per-minute limit is not what is tested here
    run("filter whitelist add #listed");
    run("filter whitelist on");
  }
};

}  // namespace

TEST_F(LimitTest, OffByDefaultKeepsTheStrictWhitelist) {
  EXPECT_STREQ("> Filter: limit off", run("filter whitelist limit"));
  EXPECT_EQ(0, burst(noisy, 3));
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 3 dropped", run("filter whitelist"));
}

TEST_F(LimitTest, BlocksFromTheFirstMessageOverTheLimit) {
  EXPECT_STREQ("> Filter: limit 50/day per unlisted channel, check 03:00 UTC, 0 blocked",
               run("filter whitelist limit 50"));
  EXPECT_EQ(50, burst(noisy, 50));
  EXPECT_EQ(0, burst(noisy, 10));
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 10 dropped, unlisted max 50/day", run("filter whitelist"));
  EXPECT_NE(nullptr, strstr(run("filter whitelist limit"), ", 1 blocked")) << reply;
}

TEST_F(LimitTest, EveryChannelHasItsOwnBudget) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(noisy, 20));
  EXPECT_EQ(5, burst(calm, 5));
}

TEST_F(LimitTest, ListedChannelsAreNeverLimited) {
  run("filter whitelist limit 5");
  EXPECT_EQ(100, burst(listed.hash[0], 100));
  EXPECT_STREQ("None", run("filter whitelist limit list"));
}

TEST_F(LimitTest, CheckKeepsNoisyChannelsOutAndFreesTheOthers) {
  run("filter whitelist limit 5");
  burst(noisy, 6);
  burst(calm, 5);
  advance(15 * 3600 - 1);            // 02:59:59
  EXPECT_FALSE(send(filter, calm));  // sixth message of the day
  EXPECT_FALSE(send(filter, noisy));
  advance(1);                        // 03:00:00
  EXPECT_EQ(0, burst(noisy, 1));
  EXPECT_EQ(0, burst(calm, 1)) << "went over just before the check";
  advance(DAY);                      // both sent one message: back in
  EXPECT_EQ(5, burst(noisy, 6));
  EXPECT_EQ(5, burst(calm, 5));
}

TEST_F(LimitTest, AChannelExactlyAtTheLimitIsNotHeld) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(noisy, 5));
  advance(DAY);
  EXPECT_EQ(5, burst(noisy, 5));
}

// Without counting while blocked it would be free again every other day.
TEST_F(LimitTest, AChannelThatStaysNoisyStaysBlocked) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(noisy, 20));
  for (int day = 0; day < 5; day++) {
    advance(DAY);
    EXPECT_EQ(0, burst(noisy, 20)) << "day " << day;
  }
}

TEST_F(LimitTest, AWholeQuietDayFreesAChannel) {
  run("filter whitelist limit 5");
  burst(noisy, 20);
  advance(3 * DAY);   // nothing heard at all in between
  EXPECT_EQ(5, burst(noisy, 20));
}

TEST_F(LimitTest, AClockCorrectionDoesNotFreeAnybody) {
  run("filter whitelist limit 5");
  burst(noisy, 20);
  clock.setCurrentTime(NOON + 30 * DAY);   // jumps, uptime does not
  EXPECT_EQ(0, burst(noisy, 6));
  clock.setCurrentTime(NOON);              // and back
  EXPECT_EQ(0, burst(noisy, 1));
}

TEST_F(LimitTest, UnsetClockFallsBackToUptime) {
  clock.setCurrentTime(1715770351);
  EXPECT_NE(nullptr, strstr(run("filter whitelist limit 5"), "(clock not set)")) << reply;
  burst(noisy, 6);
  burst(calm, 3);
  advance(DAY - 1);
  EXPECT_EQ(2, burst(calm, 2));
  advance(1);
  EXPECT_EQ(0, burst(noisy, 1));
  EXPECT_EQ(5, burst(calm, 5));
  clock.setCurrentTime(NOON);   // the clock is set: nobody is released by that
  EXPECT_EQ(0, burst(noisy, 1));
}

TEST_F(LimitTest, CheckHourCanBeSet) {
  run("filter whitelist limit 5");
  EXPECT_STREQ("> Filter: limit check at 14:00 UTC", run("filter whitelist limit hour 14"));
  EXPECT_EQ(5, burst(calm, 5));
  advance(2 * 3600);   // 14:00
  EXPECT_EQ(5, burst(calm, 5));
  EXPECT_STREQ("> Filter: error <hour> range is 0-23 (UTC)", run("filter whitelist limit hour 24"));
  EXPECT_STREQ("> Filter: error <hour> range is 0-23 (UTC)", run("filter whitelist limit hour"));
}

TEST_F(LimitTest, BlocksAndSettingsSurviveAReboot) {
  run("filter whitelist limit 5");
  run("filter whitelist limit hour 4");
  burst(noisy, 6);
  advance(DAY);
  EXPECT_FALSE(send(filter, noisy));   // the check ran and stored the block
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&disk));
  EXPECT_STREQ("> Filter: limit 5/day per unlisted channel, check 04:00 UTC, 1 blocked",
               run(again, "filter whitelist limit"));
  EXPECT_FALSE(send(again, noisy));
  EXPECT_TRUE(send(again, calm));
}

TEST_F(LimitTest, ResetAndOffClearStoredBlocksToo) {
  for (const char* cmd : { "filter whitelist limit reset", "filter whitelist limit off" }) {
    run("filter whitelist limit 5");
    burst(noisy, 6);
    advance(DAY);
    EXPECT_FALSE(send(filter, noisy));
    run(cmd);
    run("filter whitelist limit 5");
    EXPECT_TRUE(send(filter, noisy)) << cmd;
    Filter again{acl, clock};
    ASSERT_TRUE(again.load(&disk));
    EXPECT_TRUE(send(again, noisy)) << cmd;
    run("filter whitelist limit reset");
  }
}

// A settings file of the whitelist firmware without the limit, with garbage in
// the padding at its end, must load as "limit off" and keep the whitelist.
TEST_F(LimitTest, OlderSettingsFileLoadsWithTheLimitOff) {
  std::vector<uint8_t>& file = disk.raw(PREFS);
  ASSERT_EQ(sizeof(FilterPrefs), file.size());
  file.resize(offsetof(FilterPrefs, wl_limit));
  for (size_t i = offsetof(FilterPrefs, wl_enabled) + 1; i < file.size(); i++) file[i] = 0xA5;
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&disk));
  EXPECT_STREQ("> Filter: limit off", run(again, "filter whitelist limit"));
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 0 dropped", run(again, "filter whitelist"));
  EXPECT_FALSE(send(again, noisy));
  EXPECT_STREQ("> Filter: limit 7/day per unlisted channel, check 03:00 UTC, 0 blocked",
               run(again, "filter whitelist limit 7"));
}

TEST_F(LimitTest, ListShowsBlockedFirst) {
  run("filter whitelist limit 5");
  burst(calm, 4);
  burst(noisy, 7);
  char expected[32];
  snprintf(expected, sizeof(expected), "%02x:7! %02x:4", noisy, calm);
  EXPECT_STREQ(expected, run("filter whitelist limit list"));
}

TEST_F(LimitTest, WorksWithAnEmptyWhitelist) {
  run("filter whitelist remove #listed");
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(noisy, 9));
}

TEST_F(LimitTest, SaysWhenTheWhitelistIsOff) {
  run("filter whitelist off");
  EXPECT_NE(nullptr, strstr(run("filter whitelist limit 5"), "(inactive: whitelist off)")) << reply;
  EXPECT_EQ(9, burst(noisy, 9));
}

TEST_F(LimitTest, DryRunForwardsButCounts) {
  run("filter whitelist limit 5");
  run("filter dryrun on");
  EXPECT_EQ(9, burst(noisy, 9));
  EXPECT_NE(nullptr, strstr(run("filter whitelist"), "4 dropped (dry-run)")) << reply;
}

// A foreign channel with the same hash byte uses up the budget of that byte;
// the listed channel is told apart by its key and keeps passing.
TEST_F(LimitTest, ABlockedChannelWithTheSameHashDoesNotBlockTheListedOne) {
  uint8_t other_secret[PUB_KEY_SIZE] = {};
  for (int i = 0; i < 16; i++) other_secret[i] = (uint8_t)(0x40 + i);
  uint8_t own_secret[PUB_KEY_SIZE];
  memcpy(own_secret, listed.secret, sizeof(own_secret));
  auto burstWith = [&](Filter& f, const uint8_t* secret, int n) {
    memcpy(listed.secret, secret, PUB_KEY_SIZE);   // send() signs with this key
    int passed = 0;
    for (int i = 0; i < n; i++) passed += send(f, listed.hash[0]);
    return passed;
  };
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burstWith(filter, other_secret, 20));
  EXPECT_EQ(20, burstWith(filter, own_secret, 20));
  advance(DAY);
  EXPECT_EQ(0, burstWith(filter, other_secret, 20));   // held by the daily check
  EXPECT_EQ(20, burstWith(filter, own_secret, 20));
  Filter again{acl, clock};                            // and after a reboot
  ASSERT_TRUE(again.load(&disk));
  EXPECT_EQ(0, burstWith(again, other_secret, 5));
  EXPECT_EQ(20, burstWith(again, own_secret, 20));
}

TEST_F(LimitTest, ChangingTheLimitTakesEffectAtOnceAndKeepsTheCounts) {
  run("filter whitelist limit 10");
  EXPECT_EQ(8, burst(noisy, 8));
  run("filter whitelist limit 5");
  EXPECT_EQ(0, burst(noisy, 1));   // ninth message
  run("filter whitelist limit 12");
  EXPECT_EQ(3, burst(noisy, 6));   // 10, 11, 12
  advance(DAY);
  EXPECT_EQ(0, burst(noisy, 1));
  run("filter whitelist limit 100");
  EXPECT_EQ(0, burst(noisy, 1)) << "held until the next check";
  run("filter whitelist limit reset");
  EXPECT_EQ(1, burst(noisy, 1));
}

TEST_F(LimitTest, PacketsThatAreNotOnAChannelAreNotCounted) {
  run("filter whitelist limit 1");
  for (int type : { PAYLOAD_TYPE_TXT_MSG, PAYLOAD_TYPE_ADVERT }) {
    mesh::Packet p;
    p.header = ROUTE_TYPE_FLOOD | (type << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 0);
    memset(p.payload, 0, sizeof(p.payload));
    p.payload[0] = noisy;
    p.payload_len = 40;
    for (int i = 0; i < 3; i++) EXPECT_TRUE(filter.allowPacketForward(&p)) << type;
  }
  EXPECT_STREQ("None", run("filter whitelist limit list"));
}

// The uptime counter wraps after 49.7 days.
TEST_F(LimitTest, KeepsWorkingWhenTheUptimeCounterWraps) {
  g_mock_millis = 0xFFFFFFFFUL - 3600000UL;   // one hour before
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(DAY);
  EXPECT_EQ(0, burst(noisy, 6));
  advance(DAY);
  EXPECT_EQ(0, burst(noisy, 1));
  advance(DAY);
  EXPECT_EQ(5, burst(noisy, 6));
}

TEST_F(LimitTest, RepliesFitWithTheLargestValues) {
  clock.setCurrentTime(1715770351);
  run("filter whitelist off");
  run("filter whitelist limit 65534");
  EXPECT_NE(nullptr, strstr(reply, "(inactive: whitelist off)")) << reply;
  EXPECT_LT(strlen(reply), (size_t)FILTER_REPLY_SIZE - 1);
  run("filter whitelist on");
  run("filter whitelist limit 100");
  for (int i = 0; i < 40; i++) burst((uint8_t)(noisy + i), 101);
  run("filter whitelist limit list");
  EXPECT_EQ(nullptr, strstr(reply, "..")) << reply;
  EXPECT_NE(nullptr, strstr(reply, ":101!")) << reply;
}

// ---- clock corrections: the check must neither run early nor twice ----------

// A block taken over by a check has no messages behind it yet, so any check
// that runs too early would release it.
TEST_F(LimitTest, AClockJumpRightAfterTheCheckKeepsTheBlocks) {
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(DAY);
  EXPECT_EQ(0, burst(noisy, 1));
  for (int32_t jump : { 30 * (int32_t)DAY, -60 * (int32_t)DAY, (int32_t)DAY, 13 * 3600, -20 * 3600 }) {
    clock.setCurrentTime(clock.getCurrentTime() + jump);
    advance(1);
    EXPECT_EQ(0, burst(noisy, 1)) << "jump " << jump;
  }
}

TEST_F(LimitTest, AClockSetBackOverTheCheckHourDoesNotCheckTwice) {
  run("filter whitelist limit 5");
  advance(15 * 3600 - 600);   // 02:50
  burst(noisy, 6);
  advance(600);               // 03:00, the check
  EXPECT_EQ(0, burst(noisy, 1));
  advance(300);               // 03:05, set back to 02:55
  clock.setCurrentTime(clock.getCurrentTime() - 600);
  EXPECT_EQ(0, burst(noisy, 1));
  advance(300);               // 03:00 again
  EXPECT_EQ(0, burst(noisy, 1));
  advance(DAY);               // the next day runs as usual
  EXPECT_EQ(5, burst(noisy, 6));
}

// Mesh sync corrects drift of some minutes; that must not lose a check.
TEST_F(LimitTest, ADriftCorrectionOverTheCheckHourStillChecks) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(calm, 5));
  advance(15 * 3600 - 60);    // 02:59
  send(filter, noisy);
  clock.setCurrentTime(clock.getCurrentTime() + 300);   // 03:04
  EXPECT_EQ(5, burst(calm, 5));
}

TEST_F(LimitTest, ACheckSkippedByALargeCorrectionIsMadeUp) {
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(DAY);               // check, blocked
  EXPECT_EQ(0, burst(noisy, 1));
  advance(14 * 3600);         // 02:00, set to 05:00
  EXPECT_EQ(0, burst(noisy, 1));
  clock.setCurrentTime(clock.getCurrentTime() + 3 * 3600);
  EXPECT_EQ(0, burst(noisy, 1));
  advance(16 * 3600);         // 30 hours after the check
  EXPECT_EQ(5, burst(noisy, 6));
}

TEST_F(LimitTest, AQuietDayFreesAChannelWithoutAClockToo) {
  clock.setCurrentTime(1715770351);
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(3 * DAY);
  EXPECT_EQ(5, burst(noisy, 6));
}

TEST_F(LimitTest, WithoutAClockOneDayStillBlocks) {
  clock.setCurrentTime(1715770351);
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(DAY + DAY / 2);
  EXPECT_EQ(0, burst(noisy, 1));
  advance(DAY / 2);           // 48 h after the start, not after the last message
  EXPECT_EQ(5, burst(noisy, 6));
}

// No message arrives between the change and the new check hour.
TEST_F(LimitTest, AChangedHourDoesNotSkipTheNextCheck) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(calm, 5));
  run("filter whitelist limit hour 14");
  advance(3 * 3600);          // 15:00
  EXPECT_EQ(5, burst(calm, 5));
}

// The check of 03:00 is due but no message has triggered it yet.
TEST_F(LimitTest, AChangeRunsADueCheckWithTheOldSettingsFirst) {
  run("filter whitelist limit 5");
  burst(noisy, 6);
  advance(DAY);
  run("filter whitelist limit 100");
  EXPECT_EQ(0, burst(noisy, 1));
}

TEST_F(LimitTest, ManyTicksAroundTheCheckHourRunItOnce) {
  run("filter whitelist limit 5");
  EXPECT_EQ(5, burst(calm, 5));
  advance(15 * 3600 - 2);
  g_mock_millis += 900;       // clock and uptime do not tick together
  for (int i = 0; i < 8; i++) {
    run("filter whitelist limit");
    g_mock_millis += 500;
    if (i % 2) clock.setCurrentTime(clock.getCurrentTime() + 1);
  }
  EXPECT_EQ(5, burst(calm, 6));
}

TEST_F(LimitTest, BadLimitsAreRefused) {  for (const char* cmd : { "filter whitelist limit 0", "filter whitelist limit -1",
                           "filter whitelist limit 65535", "filter whitelist limit abc" }) {
    EXPECT_NE(nullptr, strstr(run(cmd), "limit [<1-65534")) << cmd;
  }
  EXPECT_STREQ("> Filter: limit off", run("filter whitelist limit"));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
