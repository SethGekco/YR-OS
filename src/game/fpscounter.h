#pragma once

// The frame-rate measurement and the detail-reduction threshold (YRpp
// FPSCounter.h): globals and the static functions on them. Only the
// fields the converted functions touch are declared.
class FPSCounter
{
public:
	static unsigned CurrentFrameRate;  // 0xABCD44  frames processed in the last second
	static bool ReducedEffects;        // 0xABCD50  the rate was judged too low
};

class Detail
{
public:
	static unsigned MinFrameRate;      // 0x829FF4  the lowest acceptable rate
	static unsigned BufferZoneWidth;   // 0x829FF8  hysteresis above it

	// (?) Setters for the two (one argument in ECX each). Named by
	// behavior.
	static void SetMinFrameRate(unsigned rate);
	static void SetBufferZoneWidth(unsigned width);

	// The threshold the current rate must reach, with hysteresis: while
	// effects are reduced it is MinFrameRate + BufferZoneWidth, otherwise
	// MinFrameRate; crossing it flips ReducedEffects and the sum is
	// answered on the way down, the plain rate on the way up.
	static unsigned GetMinFrameRate();
};
