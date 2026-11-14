#pragma once

// The sidebar's drawer (YRpp FileSystem.h: SIDEBAR_PAL): the sidebar's
// pieces and the power bar are drawn through it. The sidebar's loader
// (0x6A5840, not converted) builds it over the primary surface;
// null until then. It lives here until the file system's globals have a
// home (MERGE, beside FileSystem::x_PAL).

class ConvertClass;
struct SHPStruct;

namespace FileSystem {

extern ConvertClass * SIDEBAR_PAL; // 0x87F6CC

// YRpp FileSystem::CAMEO_PAL: the drawer the sidebar's cameos are drawn
// through (StripClass::Draw). Made where the art is loaded (not
// converted); null until then.
extern ConvertClass * CAMEO_PAL; // 0x87F6B0

// (?) The drawer the sidebar's loader (0x6A5840, not converted) makes
// from OBSERVER.PAL over the primary surface: the observer's strip draws
// the sides' backgrounds and the countries' flags (all but Yuri's)
// through it. Null until then. Named by behavior.
extern ConvertClass * OBSERVER_PAL; // 0x87F6D0

// YRpp FileSystem::DARKEN_SHP and GCLOCK2_SHP: the sidebar's overlays, the
// darkening drawn over a cameo that cannot be built now (and flashed over
// one that flashes) and the build clock (GCLOCK2.SHP, which the sidebar's
// loader 0x6A5840 loads). Null until loaded (not converted).
extern SHPStruct * DARKEN_SHP;  // 0xB07BC0
extern SHPStruct * GCLOCK2_SHP; // 0xB0B484

} // namespace FileSystem
