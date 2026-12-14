#include "game/fpscounter.h"
#include "library/gamma7.h"
#include "library/library.h"

unsigned FPSCounter::CurrentFrameRate = 0;
unsigned FPSCounter::TotalFramesElapsed = 0;
unsigned FPSCounter::TotalTimeElapsed = 0;
bool FPSCounter::ReducedEffects = false;
// The two thresholds are initialized data in the executable (.data at
// 0x829FF4); their start values are the static initializers' business.
unsigned Detail::MinFrameRate = 0;
unsigned Detail::BufferZoneWidth = 0;

// gamemd 0x55AF40 Detail::SetMinFrameRate(unsigned) (?)
void Detail::SetMinFrameRate(unsigned rate)
{
	MinFrameRate = rate;
}

// gamemd 0x55AF50 Detail::SetBufferZoneWidth(unsigned) (?)
void Detail::SetBufferZoneWidth(unsigned width)
{
	BufferZoneWidth = width;
}

// gamemd 0x55AF60 Detail::GetMinFrameRate()
unsigned Detail::GetMinFrameRate()
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma7 (Ares 0.A): against the game speed's own rate.
		unsigned own = 0;
		if (Library::Gamma7::Speed_Min_Frame_Rate(own)) {
			return own;
		}
	}
	if (!FPSCounter::ReducedEffects) {
		// Running at full detail: the rate has to drop below the minimum
		// (signed compare in the original) to reduce effects; the answer
		// then already includes the buffer zone.
		if (static_cast<int>(FPSCounter::CurrentFrameRate) < static_cast<int>(MinFrameRate)) {
			FPSCounter::ReducedEffects = true;
			return MinFrameRate + BufferZoneWidth;
		}
		return MinFrameRate;
	}
	// Reduced: the rate has to climb back over the minimum plus the buffer
	// zone (unsigned compare) before effects return.
	unsigned const threshold = BufferZoneWidth + MinFrameRate;
	if (threshold <= FPSCounter::CurrentFrameRate) {
		FPSCounter::ReducedEffects = false;
		return MinFrameRate;
	}
	return threshold;
}
