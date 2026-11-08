#pragma once

// Game-wide variables the converted functions read. Addresses are the
// executable's; names are YRpp's (Fundamentals.h, Unsorted.h).

namespace Unsorted {

// The logic frame counter.
extern int CurrentFrame; // 0xA8ED84

// Set by the audio loader around its reads: a failed read of an audio file
// is given up on quietly instead of being reported through CDCheck.
// RawFileClass::ReadBytes clears it.
extern bool IsReadingAudioFile; // 0xB04BEC

} // namespace Unsorted

namespace Game {

// Set while a game is in progress (as opposed to the menus).
extern bool IsActive; // 0xA8E9A0

} // namespace Game
