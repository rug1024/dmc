#!/usr/bin/env python3
"""Community defaults for a repeater that has no saved settings yet.

Run from the root of a Dutch-MeshCore/MeshCore checkout (dmc-dev, with the
channel whitelist of DMC #130). Nothing changes unless the firmware is built with
-DDMC_BOOT_DEFAULTS (the build workflow sets it). Even then it only applies on
the first start, when the setting files do not exist yet: a repeater that
already has settings keeps them.

With the flag:
  settings   flood.advert.interval 48, advert.interval 240, flood.max 7,
             flood.max.unscoped 1, flood.max.advert 4, cad on,
             loop.detect moderate, path.hash.mode 1 (2 bytes)
  filter     on, hash 2, malformed on, whitelist on
             block list: #test #ping #wardriving
             whitelist:  Public #bochum #nrw
  regions    * and de not forwarded, de-nw and ruhrgebiet forwarded,
             ruhrgebiet is the default region
  radio      -DLORA_CR=8 (together with the 869.618 / 62.5 / SF8 that DMC
             already uses) is set by the build workflow
"""
import re
import shutil
import sys
from pathlib import Path

H = Path("examples/simple_repeater/Filter.h")
C = Path("examples/simple_repeater/Filter.cpp")


def sub_once(text, pattern, repl, what):
    # repl is literal C code; only the marker \1 stands for the matched anchor
    new, n = re.subn(pattern, lambda m: repl.replace("\\1", m.group(1) if m.re.groups else m.group(0)), text, count=1, flags=re.S)
    if n != 1 or len(re.findall(pattern, text, flags=re.S)) != 1:
        sys.exit(f"apply_defaults: anchor not found exactly once: {what}")
    return new

M = Path("examples/simple_repeater/MyMesh.cpp")

SEED = '''
// dmc-wl: lists and switches of a repeater without a /filter_prefs file. Only
// called when the firmware is built with -DDMC_BOOT_DEFAULTS.
void Filter::seedBootDefaults(FILESYSTEM* fs) {
  addChannel("#test");
  addChannel("#ping");
  addChannel("#wardriving");
  addWhitelist("Public");
  addWhitelist("#bochum");
  addWhitelist("#nrw");
  _prefs.whitelist_enabled = true;
  _prefs.filter_enabled = true;
  _prefs.filter_malformed = true;
  _prefs.minimal_hash_bytes = 2;
  if (fs != nullptr) save(fs);
}
'''

NODE_DEFAULTS = '''\\1#ifdef DMC_BOOT_DEFAULTS
  // dmc-wl: community defaults, used only while no prefs file exists
  _prefs.flood_advert_interval = 48;    // hours
  _prefs.advert_interval = 240 / 2;     // minutes, stored halved
  _prefs.flood_max = 7;
  _prefs.flood_max_unscoped = 1;
  _prefs.flood_max_advert = 4;
  _prefs.cad_enabled = 1;
  _prefs.loop_detect = LOOP_DETECT_MODERATE;
  _prefs.path_hash_mode = 1;            // 2 bytes
#endif
'''

REGIONS = '''#ifdef DMC_BOOT_DEFAULTS
  const bool dmc_first_regions = !_fs->exists("/regions2");
#endif
  region_map.load(_fs);
#ifdef DMC_BOOT_DEFAULTS
  if (dmc_first_regions) {
    DmcDefaults::seedRegions(region_map);
    region_map.save(_fs);
  }
#endif
'''


def main():
    h = H.read_text(encoding="utf-8")
    c = C.read_text(encoding="utf-8")
    m = M.read_text(encoding="utf-8")
    if "whitelist_channels" not in h:
        sys.exit("apply_defaults: this DMC version has no channel whitelist (needs dmc-dev from 2026-12-18)")
    if "seedBootDefaults" in h:
        print("apply_defaults: already applied")
        return

    h = sub_once(h, r"bool load\(FILESYSTEM \*fs\);",
        "\\1\n  void seedBootDefaults(FILESYSTEM *fs);   // dmc-wl: first start only", "Filter::load declaration")
    c = sub_once(c, r"  if \(fs == nullptr \|\| !fs->exists\(FILTER_PREFS_FILE\)\) return true;\n",
        "  if (fs == nullptr || !fs->exists(FILTER_PREFS_FILE)) {\n"
        "#ifdef DMC_BOOT_DEFAULTS\n"
        "    seedBootDefaults(fs);\n"
        "#endif\n"
        "    return true;\n"
        "  }\n", "filter first start")
    c = c.rstrip("\n") + "\n" + SEED

    m = sub_once(m, r'#include "MyMesh\.h"\n', '\\1#include "DmcDefaults.h"\n', "MyMesh.h include")
    m = sub_once(m, r"  _prefs\.loop_detect = LOOP_DETECT_MINIMAL;\n", NODE_DEFAULTS.replace("\\1", "  _prefs.loop_detect = LOOP_DETECT_MINIMAL;\n"), "node defaults")
    m = sub_once(m, r"  region_map\.load\(_fs\);\n", REGIONS, "region load")

    H.write_text(h, encoding="utf-8")
    C.write_text(c, encoding="utf-8")
    M.write_text(m, encoding="utf-8")
    shutil.copy(Path(__file__).resolve().parent / "DmcDefaults.h", H.parent / "DmcDefaults.h")
    print("apply_defaults: patched Filter.h, Filter.cpp, MyMesh.cpp")


if __name__ == "__main__":
    main()
