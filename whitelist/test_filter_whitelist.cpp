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
  EXPECT_NE(nullptr, strstr(reply, "(inactive: empty)")) << reply;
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
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 1 dropped (dry-run)", reply);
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
  EXPECT_STREQ("> Filter: error channel is #name, Public or 0xNN", reply);
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_STREQ("None", reply);
}

TEST_F(WhitelistTest, ShortNamesShareOnePage) {
  char cmd[64];
  for (int i = 0; i < 9; i++) {
    snprintf(cmd, sizeof(cmd), "filter whitelist add #wl%d", i);
    command(filter, fs, cmd, reply);
  }
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_EQ(0, strncmp(reply, "1/1 #wl0 (", 10)) << reply;
  EXPECT_NE(nullptr, strstr(reply, "#wl8 (")) << reply;
}

// Long names are cut into pages by length: every entry shows up exactly once,
// and no page is truncated.
TEST_F(WhitelistTest, LongNamesAreSplitIntoPagesWithoutLoss) {
  char cmd[64];
  for (int i = 0; i < 16; i++) {
    snprintf(cmd, sizeof(cmd), "filter whitelist add hash #a-rather-long-channel-%02d", i);
    command(filter, fs, cmd, reply);
  }
  command(filter, fs, "filter whitelist list", reply);
  int page = 0, pages = 0;
  ASSERT_EQ(2, sscanf(reply, "%d/%d ", &page, &pages)) << reply;
  ASSERT_GT(pages, 1);
  int seen[16] = {};
  for (int p = 1; p <= pages; p++) {
    snprintf(cmd, sizeof(cmd), "filter whitelist list %d", p);
    command(filter, fs, cmd, reply);
    EXPECT_LT(strlen(reply), (size_t)FILTER_REPLY_SIZE);
    EXPECT_EQ(nullptr, strstr(reply, "..")) << reply;
    for (int i = 0; i < 16; i++) {
      char name[40];
      snprintf(name, sizeof(name), "#a-rather-long-channel-%02d (", i);
      if (strstr(reply, name) != nullptr) seen[i]++;
    }
  }
  for (int i = 0; i < 16; i++) EXPECT_EQ(1, seen[i]) << "entry " << i;
}

TEST_F(WhitelistTest, StatusSaysWhenTheFilterIsOff) {
  command(filter, fs, "filter whitelist add #listed", reply);
  command(filter, fs, "filter whitelist on", reply);
  command(filter, fs, "filter off", reply);
  command(filter, fs, "filter whitelist", reply);
  EXPECT_STREQ("> Filter: whitelist on, 1 channels, 0 dropped (inactive: filter off)", reply);
  mesh::Packet p = groupText((uint8_t)(listed.hash[0] + 1), listed.secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, HashByteEntryPassesOnlyThatByte) {
  command(filter, fs, "filter whitelist add hash 0x7F", reply);
  EXPECT_STREQ("> Filter: whitelist 0x7F added (hash only)", reply);
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_NE(nullptr, strstr(reply, "0x7f (")) << reply;
  EXPECT_NE(nullptr, strstr(reply, " hash)")) << reply;
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet ok = groupText(0x7f, other_secret);
  mesh::Packet other = groupText(0x80, other_secret);
  EXPECT_TRUE(filter.allowPacketForward(&ok));
  EXPECT_FALSE(filter.allowPacketForward(&other));
}

TEST_F(WhitelistTest, HashByteWithoutTheKeywordIsHashOnlyToo) {
  command(filter, fs, "filter whitelist add 0x7f", reply);
  EXPECT_NE(nullptr, strstr(reply, "(hash only)")) << reply;
  command(filter, fs, "filter whitelist on", reply);
  mesh::Packet p = groupText(0x7f, other_secret);
  EXPECT_TRUE(filter.allowPacketForward(&p));
}

TEST_F(WhitelistTest, HashByteIsRemovedInAnyCase) {
  command(filter, fs, "filter whitelist add hash 0x7f", reply);
  command(filter, fs, "filter whitelist add hash 0X7F", reply);   // same entry
  command(filter, fs, "filter whitelist", reply);
  EXPECT_NE(nullptr, strstr(reply, ", 1 channels,")) << reply;
  command(filter, fs, "filter whitelist remove 0x7F", reply);
  EXPECT_NE(nullptr, strstr(reply, "removed")) << reply;
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_STREQ("None", reply);
}

TEST_F(WhitelistTest, MalformedHashBytesAreRefused) {
  const char* bad[] = { "0x7g", "0x123", "0x7", "7f", "0x" };
  char cmd[64];
  for (const char* b : bad) {
    snprintf(cmd, sizeof(cmd), "filter whitelist add hash %s", b);
    command(filter, fs, cmd, reply);
    EXPECT_STREQ("> Filter: error channel is #name, Public or 0xNN", reply) << b;
  }
  command(filter, fs, "filter whitelist list", reply);
  EXPECT_STREQ("None", reply);
}

TEST_F(WhitelistTest, HashByteSurvivesReload) {
  FsMock disk(true);
  command(filter, disk, "filter whitelist add hash 0x7f", reply);
  command(filter, disk, "filter whitelist on", reply);
  Filter again{acl, clock};
  ASSERT_TRUE(again.load(&disk));
  mesh::Packet ok = groupText(0x7f, other_secret);
  mesh::Packet other = groupText(0x80, other_secret);
  EXPECT_TRUE(again.allowPacketForward(&ok));
  EXPECT_FALSE(again.allowPacketForward(&other));
}

TEST_F(WhitelistTest, HelpListsTheWhitelist) {
  command(filter, fs, "filter help", reply);
  EXPECT_NE(nullptr, strstr(reply, "|whitelist]")) << reply;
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
