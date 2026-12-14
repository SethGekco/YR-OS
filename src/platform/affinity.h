#pragma once

// Platform shim, not a conversion: library Gamma 11's -AFFINITY (Ares
// 2.0). SetProcessAffinityMask (KERNEL32) on the game's own process with
// `mask`, one bit per processor (the first the lowest): nonzero when the
// system took it. The handler a test installs answers first; without one,
// on Windows the real call; the host changes nothing and answers 0.
namespace Platform {

int Set_Process_Affinity(unsigned mask);
extern int (*SetAffinityHandler)(unsigned mask);

} // namespace Platform
