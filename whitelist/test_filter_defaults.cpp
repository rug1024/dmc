#include <gtest/gtest.h>

// Community defaults of a repeater without saved settings: block list,
// whitelist, filter switches and regions. The firmware applies them only when
// it is built with -DDMC_BOOT_DEFAULTS and only on the first start; these
// tests call the functions directly.
#include "../../examples/simple_repeater/Filter.h"
#include "../../examples/simple_repeater/DmcDefaults.h"

mesh::Identity::Identity() { memset(pub_key, 0, sizeof(pub_key)); }

namespace {

class TestClock : public mesh::RTCClock {
  uint32_t _now = 1797000000;
public:
  uint32_t getCurrentTime() override { return _now; }
  void setCurrentTime(uint32_t time) override { _now = time; }
};

struct DefaultsTest : ::testing::Test {
  ClientACL acl;
  TestClock clock;
  FsMock fs;
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];

  const char* run(Filter& f, const char* cmd) {
    char buf[64];
    strncpy(buf, cmd, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    reply[0] = '\0';
    f.handleCommand(&fs, buf, reply);
    return reply;
  }
  const char* run(const char* cmd) { return run(filter, cmd); }

  bool group(Filter& f, uint8_t type, const char* channel, uint8_t hash_size) {
    mesh::GroupChannel gc;
    Filter::getChannelHash(channel, &gc);
    mesh::Packet p;
    p.header = ROUTE_TYPE_FLOOD | (type << PH_TYPE_SHIFT);
    p.setPathHashSizeAndCount(hash_size, 0);
    memset(p.payload, 0, sizeof(p.payload));
    uint8_t plain[16] = { 0x01, 0x00, 0x04, 0xFF, 0xFE, 0x00, 0x80 };
    p.payload[0] = gc.hash[0];
    p.payload_len = PATH_HASH_SIZE + mesh::Utils::encryptThenMAC(gc.secret, &p.payload[PATH_HASH_SIZE], plain, sizeof(plain));
    return f.allowPacketForward(&p);
  }

  void SetUp() override {
    g_mock_millis = 1000;
    ASSERT_TRUE(filter.load(&fs));   // no file: nothing is seeded without the build flag
  }
};

TEST_F(DefaultsTest, SeedsBlockListAndWhitelist) {
  filter.seedBootDefaults(&fs);
  const char* list = run("filter channel list");
  EXPECT_NE(nullptr, strstr(list, "#test")) << list;
  EXPECT_NE(nullptr, strstr(list, "#ping")) << list;
  EXPECT_NE(nullptr, strstr(list, "#wardriving")) << list;
  const char* wl = run("filter whitelist list");
  EXPECT_NE(nullptr, strstr(wl, "Public")) << wl;
  EXPECT_NE(nullptr, strstr(wl, "#bochum")) << wl;
  EXPECT_NE(nullptr, strstr(wl, "#nrw")) << wl;
  const char* st = run("filter stats whitelist");
  EXPECT_NE(nullptr, strstr(st, "on, 3 channels")) << st;
}

TEST_F(DefaultsTest, SeedsSwitches) {
  filter.seedBootDefaults(&fs);
  EXPECT_STREQ("> Filter: minimal 2 bytes path hash size", run("filter hash"));
  EXPECT_STREQ("> Filter: malformed text scan on", run("filter malformed"));
}

TEST_F(DefaultsTest, FilterIsOnAndDecidesAboutChannels) {
  filter.seedBootDefaults(&fs);
  run("filter rate 5 0 0");   // no minute limit in this test
  EXPECT_TRUE(group(filter, PAYLOAD_TYPE_GRP_DATA, "#bochum", 2));
  EXPECT_TRUE(group(filter, PAYLOAD_TYPE_GRP_DATA, "#nrw", 2));
  EXPECT_FALSE(group(filter, PAYLOAD_TYPE_GRP_DATA, "#test", 2));          // block list
  EXPECT_FALSE(group(filter, PAYLOAD_TYPE_GRP_DATA, "#somethingelse", 2)); // not on the whitelist
  EXPECT_FALSE(group(filter, PAYLOAD_TYPE_GRP_DATA, "#bochum", 1));        // 1-byte path hash
}

TEST_F(DefaultsTest, IsSavedAndLoadedAgain) {
  filter.seedBootDefaults(&fs);
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&fs));
  const char* st = run(again, "filter stats whitelist");
  EXPECT_NE(nullptr, strstr(st, "on, 3 channels")) << st;
  EXPECT_STREQ("> Filter: minimal 2 bytes path hash size", run(again, "filter hash"));
}

TEST_F(DefaultsTest, ChangesSurviveAReload) {
  filter.seedBootDefaults(&fs);
  run("filter whitelist remove #nrw");
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&fs));
  const char* st = run(again, "filter stats whitelist");
  EXPECT_NE(nullptr, strstr(st, "on, 2 channels")) << st;
}

TEST(DefaultRegions, HierarchyAndFlags) {
  TransportKeyStore ks;
  RegionMap rm{ks};
  DmcDefaults::seedRegions(rm);

  EXPECT_TRUE(rm.getWildcard().flags & REGION_DENY_FLOOD);
  RegionEntry* de = rm.findByName("de");
  RegionEntry* nw = rm.findByName("de-nw");
  RegionEntry* ruhr = rm.findByName("ruhrgebiet");
  ASSERT_NE(nullptr, de);
  ASSERT_NE(nullptr, nw);
  ASSERT_NE(nullptr, ruhr);

  EXPECT_EQ(0, de->parent);
  EXPECT_EQ(de->id, nw->parent);
  EXPECT_EQ(nw->id, ruhr->parent);

  EXPECT_TRUE(de->flags & REGION_DENY_FLOOD);
  EXPECT_FALSE(nw->flags & REGION_DENY_FLOOD);
  EXPECT_FALSE(ruhr->flags & REGION_DENY_FLOOD);

  EXPECT_EQ(ruhr, rm.getDefaultRegion());
  EXPECT_EQ(3, rm.getCount());   // de, de-nw, ruhrgebiet (the wildcard is separate)
}

}  // namespace
