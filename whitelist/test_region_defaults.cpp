#include <gtest/gtest.h>
#include "helpers/RegionMap.h"
#include "../../examples/simple_repeater/DmcDefaults.h"

// Regions of a repeater without a saved region file (DmcDefaults::seedRegions).
// Lives in test_region_gating/ and shares its main().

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