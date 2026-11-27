#pragma once

// Not a game function: the switch for fixes that differ from gamemd.
//
// OpenYR is a carbon copy of the executable (the owner's rule of
// 2026-11-27): the default build does what gamemd does, quirks included, so
// mods of every generation behave as they do in the game. A fix that makes
// the game do something else (a guard against a fault, a bound the
// executable does not check, a corrected quirk) is kept for others to pick,
// never applied by default:
//
//     if constexpr (Fixes::Enabled) {
//         // FIX <name>: what the executable does, what this does instead.
//         ...
//     }
//     ... the executable's own path ...
//
// Each fix is listed in docs/FIXES.md. Configure with -DOPENYR_FIXES=ON to
// build with all of them.

#ifndef OPENYR_FIXES
#define OPENYR_FIXES 0
#endif

namespace Fixes {

inline constexpr bool Enabled = OPENYR_FIXES != 0;

} // namespace Fixes
