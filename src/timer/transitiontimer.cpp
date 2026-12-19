#include "timer/transitiontimer.h"

#include "game/globals.h"
#include "runtime/fpu.h"

namespace {

// The countdown arithmetic the functions inline: frames left, or 0 once the
// frames since StartTime have used up TimeLeft. A stopped timer (StartTime
// -1) reports TimeLeft as it is.
int Frames_Left(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = Unsorted::CurrentFrame - timer.StartTime; // 0xA8ED84
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

} // namespace

// gamemd 0x4A50F0 TransitionTimer::TransitionTimer()
TransitionTimer::TransitionTimer()
{
	// Rate1 and the timer's clock word are not written by the original;
	// Rate1 starts at 0.0 here.
	ActionTimer.StartTime = Unsorted::CurrentFrame;
	ActionTimer.TimeLeft = 0;
	Rate2 = 0;
	State1 = false;
	State2 = false;
}

// gamemd 0x4A5110 TransitionTimer::AreStates11()
bool TransitionTimer::AreStates11() const
{
	return State1 && State2;
}

// gamemd 0x4A5130 TransitionTimer::AreStates10()
bool TransitionTimer::AreStates10() const
{
	return State1 && !State2;
}

// gamemd 0x4A51B0 TransitionTimer::AreStates01()
bool TransitionTimer::AreStates01() const
{
	// State2 is compared with exactly 1, not with "not zero".
	return !State1 && State2 == true;
}

// gamemd 0x4A51D0 TransitionTimer::AreStates00()
bool TransitionTimer::AreStates00() const
{
	return !State1 && !State2;
}

// gamemd 0x4A5150 TransitionTimer::IsTimerFinished()
bool TransitionTimer::IsTimerFinished() const
{
	if (!State1) {
		return false;
	}
	if (Rate2 == 0) {
		return true;
	}
	// The fraction done compared with 1.0, which it only reaches with no
	// frames left (or, chopped, with a negative remainder tiny against
	// Rate2).
	double const done = FPU::Chop_Divide(static_cast<double>(Rate2 - Frames_Left(ActionTimer)), static_cast<double>(Rate2));
	return done == 1.0;
}

namespace {

// StartTimer11 / StartTimer10 share everything but the target state.
void Start(TransitionTimer & timer, double time, bool toward)
{
	timer.State1 = true;
	// time * 900 with the x87's chop, kept as a double and as the
	// truncated frame count.
	timer.Rate1 = FPU::Chop_Multiply(time, 900.0);
	int const frames = FPU::Ftol(timer.Rate1);
	timer.State2 = toward;
	timer.ActionTimer.StartTime = Unsorted::CurrentFrame;
	// Quirk: the original also stores an uninitialised stack word into the
	// timer's clock field (+0x0C). Nothing reads it; it is left alone here.
	timer.ActionTimer.TimeLeft = frames;
	timer.Rate2 = frames;
}

} // namespace

// gamemd 0x4A51F0 TransitionTimer::StartTimer11(double)
void TransitionTimer::StartTimer11(double time)
{
	// Nothing happens when the timer already rests in state 01.
	if (State1 || State2 != true) {
		Start(*this, time, true);
	}
}

// gamemd 0x4A5240 TransitionTimer::StartTimer10(double)
void TransitionTimer::StartTimer10(double time)
{
	// Nothing happens when the timer already rests in state 00.
	if (State1 || State2) {
		Start(*this, time, false);
	}
}

// gamemd 0x4A5290 TransitionTimer::Update()
void TransitionTimer::Update()
{
	if (State1) {
		// The frames done so far become the frames left, counted from the
		// old start frame (StartTime is not moved).
		ActionTimer.TimeLeft = Rate2 - Frames_Left(ActionTimer);
		State2 = !State2;
	}
}

// gamemd 0x4A52D0 TransitionTimer::SetStates01() (?)
void TransitionTimer::SetStates01()
{
	State1 = false; // +0x18
	State2 = true;  // +0x19
}

// gamemd 0x4A52E0 TransitionTimer::SetStates00() (?)
void TransitionTimer::SetStates00()
{
	State1 = false; // +0x18
	State2 = false; // +0x19
}

// gamemd 0x4A52F0 TransitionTimer::PercentageDone()
double TransitionTimer::PercentageDone() const
{
	if (!State1) {
		return 1.0;
	}
	if (Rate2 == 0) {
		return 1.0;
	}
	// (Rate2 - left) / Rate2, with the original's two code paths folded:
	// both compute the same thing.
	return FPU::Chop_Divide(static_cast<double>(Rate2 - Frames_Left(ActionTimer)), static_cast<double>(Rate2));
}

// gamemd 0x4A5360 TransitionTimer::SetToDone()
void TransitionTimer::SetToDone()
{
	if (State1) {
		if (State2) {
			State1 = false;
			State2 = true;
		}
		// Reached only from state 10: the test above has just cleared
		// State1 for state 11, so this never follows it.
		if (State1 && !State2) {
			State1 = false;
			State2 = false;
		}
	}
}
