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

	// (?) GetTimeLeft on the system clock (SystemTimer::GetTime, in 16 ms
	// ticks, asked with the Clock word as its object) instead of the frame
	// counter: TimeLeft less the ticks since StartTime, 0 once those have
	// used it up; TimeLeft as it is for a timer that was never started.
	// Named by behavior.
	int GetSystemTimeLeft() const;

	// The no-init constructor run by the loaders (AnimClass, FactoryClass,
	// TeamClass, TechnoClass) over a timer they have just read: `mov eax,
	// ecx`, the words stay as loaded.
	void ConstructNoInit();

	int StartTime = -1; // +0x00
	int Clock = 0;      // +0x04 YRpp: the clock object; carries no data of its own
	int TimeLeft = 0;   // +0x08
};

// (?) A busy wait of `ticks` system timer ticks (16 ms each;
// NullModemClass::Hangup_Modem): a countdown on SystemTimer (the
// CDTimerClass arithmetic inlined over a stack copy) started now and
// polled until its time left is 0. Named by behavior; the count comes in
// ECX (fastcall). The executable's clock never reads -1 (timeGetTime >> 4);
// if it did, the wait would end only for 0 ticks, as here.
void Delay_Ticks(int ticks);
