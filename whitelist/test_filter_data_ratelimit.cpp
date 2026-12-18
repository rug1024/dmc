#include <gtest/gtest.h>

// Group data is rate limited after the channel lists, like group text: data
// that the block list or the whitelist drops must not use up the per-minute
// budget of an allowed channel (apply_data_ratelimit.py).
#include "../../examples/simple_repeater/Filter.h"

mesh::Identity::Identity() { memset(pub_key, 0, sizeof(pub_key)); }

namespace {

class TestClock : public mesh::RTCClock {
  uint32_t _now = 1797000000;
public:
  uint32_t getCurrentTime() override { return _now; }
  void setCurrentTime(uint32_t time) override { _now = time; }
};

struct DataRateTest : ::testing::Test {
  ClientACL acl;
  TestClock clock;
  FsMock fs;
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];

  const char* run(const char* cmd) {
    char buf[64];
    strncpy(buf, cmd, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    reply[0] = '\0';
    filter.handleCommand(&fs, buf, reply);
    return reply;
  }

  bool data(const char* channel) {
    mesh::GroupChannel gc;
    Filter::getChannelHash(channel, &gc);
    mesh::Packet p;
    p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_GRP_DATA << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(1, 0);
    memset(p.payload, 0, sizeof(p.payload));
    uint8_t plain[16] = { 0x01, 0x00, 0x04, 0xFF, 0xFE, 0x00, 0x80 };
    p.payload[0] = gc.hash[0];
    p.payload_len = PATH_HASH_SIZE + mesh::Utils::encryptThenMAC(gc.secret, &p.payload[PATH_HASH_SIZE], plain, sizeof(plain));
    return filter.allowPacketForward(&p);
  }

  void SetUp() override {
    g_mock_millis = 1000;
    ASSERT_TRUE(filter.load(&fs));
    run("filter on");
    run("filter rate 6 2 60");   // group data: 2 per minute
  }
};

TEST_F(DataRateTest, WhitelistDropsDoNotUseUpTheBudget) {
  run("filter whitelist add #listed");
  run("filter whitelist on");
  for (int i = 0; i < 10; i++) EXPECT_FALSE(data("#unlisted"));
  EXPECT_TRUE(data("#listed"));
  EXPECT_TRUE(data("#listed"));
}

TEST_F(DataRateTest, BlockListDropsDoNotUseUpTheBudget) {
  run("filter channel add #spam");
  for (int i = 0; i < 10; i++) EXPECT_FALSE(data("#spam"));
  EXPECT_TRUE(data("#fine"));
  EXPECT_TRUE(data("#fine"));
}

TEST_F(DataRateTest, AllowedDataIsStillLimited) {
  run("filter whitelist add #listed");
  run("filter whitelist on");
  EXPECT_TRUE(data("#listed"));
  EXPECT_TRUE(data("#listed"));
  EXPECT_FALSE(data("#listed"));   // third one within the minute
}

TEST_F(DataRateTest, DryRunCountsButForwards) {
  run("filter dryrun on");
  EXPECT_TRUE(data("#anything"));
  EXPECT_TRUE(data("#anything"));
  EXPECT_TRUE(data("#anything"));  // over the limit, but dry-run still relays
}

}  // namespace

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
