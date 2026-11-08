#pragma once

// A frame-counted countdown (YRpp Timer.h, CDTimerClass). StartTime is -1
// while stopped; while running, the time left is TimeLeft minus the frames
// since StartTime. Only the layout is declared; the converted functions
// inline their own arithmetic on it.
struct CDTimerClass
{
	int StartTime = -1; // +0x00
	int Clock = 0;      // +0x04 YRpp: the clock object; carries no data of its own
	int TimeLeft = 0;   // +0x08
};
