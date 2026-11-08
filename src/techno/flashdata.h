#pragma once

// The flashing of a selected or damaged object (YRpp TechnoClass.h, struct
// FlashData): a countdown whose parity says whether the object is drawn
// lit this frame.
struct FlashData
{
	// Counts one frame down; FlashingNow follows the count's parity. False
	// (and nothing changes) once the count is out.
	bool Update();

	int DurationRemaining = 0;  // +0x00
	bool FlashingNow = false;   // +0x04
};
