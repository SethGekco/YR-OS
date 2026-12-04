#pragma once

#include "runtime/timer.h"

// A two-state transition that takes a fixed time, used for building
// animations that open and close (YRpp TransitionTimer.h). State1 says a
// transition is running (or has run), State2 which way it goes: StartTimer11
// starts one toward state 11, StartTimer10 one toward 10; Update reverses a
// running transition. Times are given in seconds and kept in frames (900
// frames per second-unit, as the executable multiplies).
struct TransitionTimer
{
	TransitionTimer();

	// The four state tests.
	bool AreStates11() const;
	bool AreStates10() const;
	bool AreStates01() const;
	bool AreStates00() const;

	// Whether a started transition has used up its frames (true as well
	// for one started with no frames at all); false before any start.
	bool IsTimerFinished() const;

	// Starts (or restarts) a transition of `time` toward the named state;
	// does nothing when already heading for 01 / 00 respectively.
	void StartTimer11(double time);
	void StartTimer10(double time);

	// Reverses a running transition: the frames left become the frames
	// done, and the target state flips.
	void Update();

	// The fraction done, 0.0 to 1.0; 1.0 when nothing is running.
	double PercentageDone() const;

	// Ends the transition: a running one toward 11 becomes 01, toward 10
	// becomes 00 (through 01 when both bits were set, see the definition).
	void SetToDone();

	// (?) The states set to 01 and to 00 without touching the countdown.
	// No caller in the executable.
	void SetStates01();
	void SetStates00();

	double Rate1 = 0.0;        // +0x00  the frames asked for, as a double (not set by the constructor)
	CDTimerClass ActionTimer;  // +0x08
	int Rate2 = 0;             // +0x14  the frames asked for, truncated
	bool State1 = false;       // +0x18
	bool State2 = false;       // +0x19
};
