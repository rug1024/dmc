#include <gtest/gtest.h>

// The channel whitelist of the repeater Filter: with it on and at least one
// entry, a group text is only forwarded when its channel is listed. An entry
// matches on the MAC under the channel's key, or on the hash byte alone when
// added with `filter whitelist add hash`. The block list still wins.
// A packet with another hash byte stands for a channel that is not listed.
#include "../../examples/simple_repeater/Filter.h"

// src/Identity.cpp needs the ed25519 library, which the native env does not
// build. ClientACL only needs the default constructor.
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

void command(Filter& filter, FILESYSTEM& fs, const char* cmd, char* reply) {
  char buf[64];
  strncpy(buf, cmd, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';
  reply[0] = '\0';
  filter.handleCommand(&fs, buf, reply);
}

struct WhitelistTest : ::testing::Test {
  ClientACL acl;
  FixedClock clock;
  FsMock fs;
  Filter filter{acl, clock};
  char reply[FILTER_REPLY_SIZE];
  mesh::GroupChannel listed;
  uint8_t other_secret[PUB_KEY_SIZE];

  void SetUp() override {
    ASSERT_TRUE(filter.load(&fs));
    command(filter, fs, "filter on", reply);
    ASSERT_TRUE(Filter::getChannelHash("#listed", &listed));
    memset(other_secret, 0, sizeof(other_secret));
    for (int i = 0; i < 16; i++) other_secret[i] = (uint8_t)(0x40 + i);
  }
};

}  // namespace

TEST_F(WhitelistTest, OffByDefault) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist", reply);
  EXPECT_NE(nullptr, strstr(reply, "whitelist off")) << reply;
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, EmptyListNeverBlocks) {
  command(filter, fs, "filter whitelist on", reply);
  EXPECT_NE(nullptr, strstr(reply, "empty: inactive")) << reply;
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, OnlyListedChannelsPass) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet ok = groupText(listed.hash[0], listed.secret);
  mesh::Packet other = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&ok));
  EXPECT_FALSE(filter.allowPacketForward(&other));
}

TEST_F(WhitelistTest, KeyEntryDropsACollidingChannel) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet p = groupText(listed.hash[0], other_secret);
  EXPECT_FALSE(filter.allowPacketForward(&p)) << "same hash byte, other key";
}

TEST_F(WhitelistTest, HashEntryPassesOnTheHashByteAlone) {
  command(filter, fs, "filter whitelist add hash #listed", reply);
  EXPECT_NE(nullptr, strstr(reply, "hash only")) << reply;
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet p = groupText(listed.hash[0], other_secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, BlockListWins) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  command(filter, fs, "filter channel add #listed", reply);
  mesh::Packet p = groupText(listed.hash[0], listed.secret);
  EXPECT_FALSE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, OtherPayloadTypesAreNotTouched) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet p;
  p.header = ROUTE_TYPE_FLOOD | (PAYLOAD_TYPE_TXT_MSG << PH_TYPE_SHIFT);
  p.setPathHashSizeAndCount(1, 0);
  memset(p.payload, 0, sizeof(p.payload));
  p.payload[0] = (uint8_t)(listed.hash[0] + 1);
  p.payload_len = 32;
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, DryRunForwardsButCounts) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  command(filter, fs, "filter dryrun on", reply);
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
  command(filter, fs, "filter whitelist", reply);
  EXPECT_NE(nullptr, strstr(reply, "1 dropped")) << reply;
}

TEST_F(WhitelistTest, StatusCountsDropsAndResetClearsThem) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  filter.allowPacketForward(&p);
  command(filter, fs, "filter whitelist", reply);
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 1 dropped", reply);
  filter.resetStats();
  command(filter, fs, "filter whitelist", reply);
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 0 dropped", reply);
}

TEST_F(WhitelistTest, RemoveMakesTheListEmptyAgain) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  command(filter, fs, "filter whitelist remove #listed", reply);
  EXPECT_NE(nullptr, strstr(reply, "removed")) << reply;
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_STREQ("None", reply);
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, InvalidNameIsRefused) {
  command(filter, fs, "filter whitelist add listed", reply);
  EXPECT_STREQ("> Filter: error channel is #name or Public", reply);
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_STREQ("None", reply);
}

TEST_F(WhitelistTest, ListPagesByEight) {
  char cmd[64];
  for (int i = 0; i < 9; i++) {
    snprintf(cmd, sizeof(cmd), "filter whitelist add #wl%d", i);
    command(filter, fs, cmd, reply);
  }
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_EQ(0, strncmp(reply, "1/2 #wl0 (", 10)) << reply;
  command(filter, fs, "filter whitelist list 2", reply);
  EXPECT_EQ(0, strncmp(reply, "2/2 #wl8 (", 10)) << reply;
}

TEST_F(WhitelistTest, SurvivesReload) {
  FsMock disk(true);   // keeps what save() writes
  command(filter, disk, "filter whitelist add #listed", reply);
  command(filter, disk, "filter whitelist on", reply);
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&disk));
  command(again, disk, "filter whitelist", reply);
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 0 dropped", reply);
}

int main(int argc, char** argv) {
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
