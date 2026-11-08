#pragma once

// Game-wide variables the converted functions read. Addresses are the
// executable's; names are YRpp's (Fundamentals.h, Unsorted.h).

namespace Unsorted {

// The logic frame counter.
extern int CurrentFrame; // 0xA8ED84

} // namespace Unsorted

namespace Game {

// Set while a game is in progress (as opposed to the menus).
extern bool IsActive; // 0xA8E9A0

} // namespace Game
