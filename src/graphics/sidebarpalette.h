#pragma once

// The sidebar's drawer (YRpp FileSystem.h: SIDEBAR_PAL): the sidebar's
// pieces and the power bar are drawn through it. The sidebar's loader
// (0x6A5840, not converted) builds it over the primary surface;
// null until then. It lives here until the file system's globals have a
// home (MERGE, beside FileSystem::x_PAL).

class ConvertClass;

namespace FileSystem {

extern ConvertClass * SIDEBAR_PAL; // 0x87F6CC

} // namespace FileSystem
