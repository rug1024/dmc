#include <gtest/gtest.h>

#include <stddef.h>

// Daily limit for channels that are not on the whitelist
// (`filter whitelist limit`, whitelist/apply_channel_limit.py). Without a
// limit an unlisted channel is dropped as in DMC; with one it may send that many
// messages per day. Listed channels are never limited.
#include "../../examples/simple_repeater/Filter.h"

mesh::Identity::Identity() { memset(pub_key, 0, sizeof(pub_key)); }

namespace {

class FixedClock : public mesh::RTCClock {
  uint32_t _now = 1700000000;
public:
  uint32_t getCurrentTime() override { return _now; }
  void setCurrentTime(uint32_t time) override { _now = time; }
};

mesh::Packet groupText(uint8_t hash, const uint8_t* secret) {
  mesh::Packet p;
  p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_GRP_TXT << PH_TYPE_SHIFT);
  p.setPathHashSizeAndCount(1, 0);
  memset(p.payload, 0, sizeof(p.payload));
  uint8_t plain[16] = { 0x00, 0xF1, 0x53, 0x65, 0x00, 'a', ':', ' ', 'h', 'i' };
  p.payload[0] = hash;
  int len = mesh::Utils::encryptThenMAC(secret, &p.payload[PATH_HASH_SIZE], plain, sizeof(plain));
  p.payload_len = PATH_HASH_SIZE + len;
  return p;
}

const char* command(Filter& filter, FILESYSTEM& fs, const char* cmd, char* reply) {
  char buf[80];
  strncpy(buf, cmd, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  reply[0] = '\0';
  filter.handleCommand(&fs, buf, reply);
  return reply;
}

struct LimitTest : ::testing::Test {
  ClientACL acl;
  FixedClock clock;
  FsMock fs{true};
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];
  mesh::GroupChannel listed;
  uint8_t other_hash;
  uint8_t other_secret[PUB_KEY_SIZE];

  void SetUp() override {
    ASSERT_TRUE(filter.load(&fs));
    command(filter, fs, "filter on", reply);
    ASSERT_TRUE(Filter::getChannelHash("#listed", &listed));
    // The native SHA256 mock gives every #name the same first hash byte, so the
    // unlisted channel gets a byte of its own.
    other_hash = (uint8_t)(listed.hash[0] ^ 0x5A);
    memset(other_secret, 0x77, sizeof(other_secret));
  }

  void listChannel() {
    command(filter, fs, "filter whitelist add #listed", reply);
    command(filter, fs, "filter whitelist on", reply);
  }
  bool sendListed() {
    mesh::Packet p = groupText(listed.hash[0], listed.secret);
    return filter.allowPacketForward(&p);
  }
  bool sendOther() {
    mesh::Packet p = groupText(other_hash, other_secret);
    return filter.allowPacketForward(&p);
  }
};

TEST_F(LimitTest, WithoutLimitUnlistedChannelsAreDropped) {
  listChannel();
  EXPECT_FALSE(sendOther());
  EXPECT_TRUE(sendListed());
  EXPECT_STREQ("> Filter: limit off", command(filter, fs, "filter whitelist limit", reply));
}

TEST_F(LimitTest, UnlistedChannelMaySendUpToTheLimit) {
  listChannel();
  command(filter, fs, "filter whitelist limit 3", reply);
  EXPECT_TRUE(sendOther());
  EXPECT_TRUE(sendOther());
  EXPECT_TRUE(sendOther());
  EXPECT_FALSE(sendOther()) << "the fourth message of the day is over the limit";
}

TEST_F(LimitTest, ListedChannelsAreNeverLimited) {
  listChannel();
  command(filter, fs, "filter whitelist limit 1", reply);
  for (int i = 0; i < 5; i++) EXPECT_TRUE(sendListed()) << i;
}

TEST_F(LimitTest, LimitAlsoWorksWithAnEmptyWhitelist) {
  command(filter, fs, "filter whitelist on", reply);
  command(filter, fs, "filter whitelist limit 2", reply);
  EXPECT_TRUE(sendOther());
  EXPECT_TRUE(sendOther());
  EXPECT_FALSE(sendOther());
}

TEST_F(LimitTest, OffRestoresTheFullBlock) {
  listChannel();
  command(filter, fs, "filter whitelist limit 3", reply);
  EXPECT_TRUE(sendOther());
  command(filter, fs, "filter whitelist limit off", reply);
  EXPECT_FALSE(sendOther());
}

TEST_F(LimitTest, StatusAndListShowTheLimit) {
  listChannel();
  const char* st = command(filter, fs, "filter whitelist limit 3", reply);
  EXPECT_NE(nullptr, strstr(st, "limit 3/day")) << st;
  for (int i = 0; i < 4; i++) sendOther();
  char want[16];
  snprintf(want, sizeof(want), "%02x:4!", (unsigned)other_hash);
  st = command(filter, fs, "filter whitelist limit list", reply);
  EXPECT_NE(nullptr, strstr(st, want)) << st;
  st = command(filter, fs, "filter stats whitelist", reply);
  EXPECT_NE(nullptr, strstr(st, "unlisted max 3/day")) << st;
}

TEST_F(LimitTest, ResetClearsTheCounters) {
  listChannel();
  command(filter, fs, "filter whitelist limit 1", reply);
  EXPECT_TRUE(sendOther());
  EXPECT_FALSE(sendOther());
  command(filter, fs, "filter whitelist limit reset", reply);
  EXPECT_TRUE(sendOther());
}

TEST_F(LimitTest, SettingsSurviveAReload) {
  listChannel();
  command(filter, fs, "filter whitelist limit 50", reply);
  command(filter, fs, "filter whitelist limit hour 5", reply);
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&fs));
  const char* st = command(again, fs, "filter whitelist limit", reply);
  EXPECT_NE(nullptr, strstr(st, "limit 50/day")) << st;
  EXPECT_NE(nullptr, strstr(st, "05:00 UTC")) << st;
  st = command(again, fs, "filter stats whitelist", reply);
  EXPECT_NE(nullptr, strstr(st, "1 channel")) << st;
}

TEST_F(LimitTest, RejectsBadValues) {
  EXPECT_NE(nullptr, strstr(command(filter, fs, "filter whitelist limit 0", reply), "filter whitelist limit ["));
  EXPECT_NE(nullptr, strstr(command(filter, fs, "filter whitelist limit 70000", reply), "filter whitelist limit ["));
  EXPECT_NE(nullptr, strstr(command(filter, fs, "filter whitelist limit hour 24", reply), "range is 0-23"));
  EXPECT_STREQ("> Filter: limit off", command(filter, fs, "filter whitelist limit", reply));
}

}  // namespace

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
