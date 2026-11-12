#pragma once

// The screen effect of the chronosphere (YRpp SuperClass.h, class
// ChronoScreenEffect): globals and static functions.
class ChronoScreenEffect
{
public:
	static int Status;  // 0xA9FAB0  non-zero while the effect runs

	// Status != 0. The executable has two entries with this body, four
	// bytes apart; the second (0x53BAE0) is IsActive (?), named by
	// behavior.
	static bool Active();
	static bool IsActive();

	// One logic frame of the effect.
	static void Update();
};
