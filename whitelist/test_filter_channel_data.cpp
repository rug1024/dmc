#include <gtest/gtest.h>

// Block list, whitelist and daily limit decide about a channel as a whole:
// group data (GRP_DATA) is treated like group text. The checks that read a
// message (malformed, age, text rules) stay with group text.
#include "../../examples/simple_repeater/Filter.h"

mesh::Identity::Identity() { memset(pub_key, 0, sizeof(pub_key)); }

namespace {

class TestClock : public mesh::RTCClock {
  uint32_t _now = 1797000000;
public:
  uint32_t getCurrentTime() override { return _now; }
  void setCurrentTime(uint32_t time) override { _now = time; }
};

struct ChannelDataTest : ::testing::Test {
  ClientACL acl;
  TestClock clock;
  FsMock fs;
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];
  mesh::GroupChannel listed;
  uint8_t other_secret[PUB_KEY_SIZE] = {};
  uint8_t foreign;

  const char* run(const char* cmd) {
    char buf[64];
    strncpy(buf, cmd, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    reply[0] = '\0';
    filter.handleCommand(&fs, buf, reply);
    return reply;
  }
  bool send(uint8_t type, uint8_t hash, const uint8_t* secret) {
    mesh::Packet p;
    p.header = ROUTE_TYPE_FLOOD | (type << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 0);
    memset(p.payload, 0, sizeof(p.payload));
    uint8_t plain[16] = { 0x01, 0x00, 0x04, 0xFF, 0xFE, 0x00, 0x80 };   // not valid text
    p.payload[0] = hash;
    p.payload_len = PATH_HASH_SIZE + mesh::Utils::encryptThenMAC(secret, &p.payload[PATH_HASH_SIZE], plain, sizeof(plain));
    return filter.allowPacketForward(&p);
  }
  bool data(uint8_t hash, const uint8_t* secret) { return send(PAYLOAD_TYPE_GRP_DATA, hash, secret); }

  void SetUp() override {
    g_mock_millis = 1000;
    ASSERT_TRUE(filter.load(&fs));
    ASSERT_TRUE(Filter::getChannelHash("#listed", &listed));
    foreign = (uint8_t)(listed.hash[0] + 1);
    for (int i = 0; i < 16; i++) other_secret[i] = (uint8_t)(0x40 + i);
    run("filter on");
    run("filter rate 6 0 0");
    run("filter rate 5 0 0");
  }
};

}  // namespace

TEST_F(ChannelDataTest, PassesWhileNoChannelFilterIsSet) {
  EXPECT_TRUE(data(foreign, other_secret));
}

TEST_F(ChannelDataTest, WhitelistDropsDataOfUnlistedChannels) {
  run("filter whitelist add #listed");
  run("filter whitelist on");
  EXPECT_TRUE(data(listed.hash[0], listed.secret));
  EXPECT_FALSE(data(foreign, other_secret));
  EXPECT_FALSE(data(listed.hash[0], other_secret)) << "same hash byte, other key";
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 2 dropped", run("filter whitelist"));
}

TEST_F(ChannelDataTest, BlockListDropsDataOfThatChannelOnly) {
  run("filter channel add #listed");
  EXPECT_FALSE(data(listed.hash[0], listed.secret));
  EXPECT_TRUE(data(listed.hash[0], other_secret));
  EXPECT_TRUE(data(foreign, other_secret));
}

TEST_F(ChannelDataTest, TextAndDataShareTheDailyLimit) {
  run("filter whitelist on");
  run("filter whitelist limit 3");
  EXPECT_TRUE(data(foreign, other_secret));
  EXPECT_TRUE(send(PAYLOAD_TYPE_GRP_TXT, foreign, other_secret));
  EXPECT_TRUE(data(foreign, other_secret));
  EXPECT_FALSE(data(foreign, other_secret));
  EXPECT_FALSE(send(PAYLOAD_TYPE_GRP_TXT, foreign, other_secret));
}

TEST_F(ChannelDataTest, ContentChecksStayWithText) {
  run("filter malformed on");
  run("filter age 10");
  run("filter text add hi");
  EXPECT_TRUE(data(PUBLIC_CHANNEL_HASH, PUBLIC_CHANNEL_SECRET));
}

TEST_F(ChannelDataTest, RateLimitStillAppliesAndIsNotUsedUpByDroppedChannels) {
  run("filter whitelist add #listed");
  run("filter whitelist on");
  run("filter rate 6 2 60");
  for (int i = 0; i < 10; i++) EXPECT_FALSE(data(foreign, other_secret));
  EXPECT_TRUE(data(listed.hash[0], listed.secret));
  EXPECT_TRUE(data(listed.hash[0], listed.secret));
  EXPECT_FALSE(data(listed.hash[0], listed.secret));
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
