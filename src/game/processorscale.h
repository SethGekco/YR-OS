#pragma once

// (?) `value` scaled for the machine (0x68B8A0): times 0.8 (chopped to an
// integer, _ftol) on a family 6 or later processor (Game::IdentifyProcessor),
// then times 200 and over the speed of the performance counter in whole
// MHz (MillisecondTimerClass::PerformanceFrequency, its two halves joined
// as unsigned, times 1e-06, chopped), chopped. Every step is the x87's in
// 53 bits with chop rounding. Without a counter (frequency 0) the speed
// is 0 and the last division is a float division by zero: the answer is
// _ftol's 0 for the infinity or NaN. A __fastcall (`value` in ECX). No
// caller in the executable. Named by behavior.
namespace Game {

int ProcessorScaled(int value);

} // namespace Game
