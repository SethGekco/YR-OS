#pragma once

// A frame-counted countdown (YRpp Timer.h, CDTimerClass). StartTime is -1
// while stopped; while running, the time left is TimeLeft minus the frames
// since StartTime. Most converted functions inline their own arithmetic on
// it, as the executable does; GetTimeLeft is the one copy it keeps out of
// line.
struct CDTimerClass
{
	// The frames left: TimeLeft less the frames since StartTime, 0 once
	// those have used it up; TimeLeft as it is (negative values included)
	// for a timer that was never started.
	int GetTimeLeft() const;

	// Starts the countdown now: `duration` frames from the current frame.
	void Start(int duration);

	int StartTime = -1; // +0x00
	int Clock = 0;      // +0x04 YRpp: the clock object; carries no data of its own
	int TimeLeft = 0;   // +0x08
};
