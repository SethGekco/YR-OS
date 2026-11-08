#pragma once

// The wall-clock timer the game's menus and network code run on (as opposed
// to the frame counter). Name from YRpp's Timer.h.
struct SystemTimer
{
	// The system millisecond clock in units of 16 ms.
	static unsigned GetTime();
};
