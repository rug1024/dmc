#pragma once

#include <helpers/RegionMap.h>

// Regions of a repeater that has no saved region file yet (first start).
// Used by the firmware only when it is built with -DDMC_BOOT_DEFAULTS.
//
//   *           do not forward
//   de          do not forward
//   de-nw       forward
//   ruhrgebiet  forward, default region
namespace DmcDefaults {

  inline void seedRegions(RegionMap& map) {
    map.getWildcard().flags |= REGION_DENY_FLOOD;

    RegionEntry* de = map.putRegion("de", 0);
    if (de == NULL) return;
    de->flags |= REGION_DENY_FLOOD;

    RegionEntry* nw = map.putRegion("de-nw", de->id);
    if (nw == NULL) return;
    nw->flags &= (uint8_t)~REGION_DENY_FLOOD;

    RegionEntry* ruhr = map.putRegion("ruhrgebiet", nw->id);
    if (ruhr == NULL) return;
    ruhr->flags &= (uint8_t)~REGION_DENY_FLOOD;
    map.setDefaultRegion(ruhr);
  }

}
