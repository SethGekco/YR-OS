// VERIFIES 0x4A50F0 (TransitionTimer::TransitionTimer), VERIFIES 0x4A5110
// (AreStates11), VERIFIES 0x4A5130 (AreStates10), VERIFIES 0x4A51B0
// (AreStates01), VERIFIES 0x4A51D0 (AreStates00), VERIFIES 0x4A5150
// (IsTimerFinished), VERIFIES 0x4A51F0 (StartTimer11), VERIFIES 0x4A5240
// (StartTimer10), VERIFIES 0x4A5290 (Update), VERIFIES 0x4A52F0
// (PercentageDone) and VERIFIES 0x4A5360 (SetToDone). Expected values
// worked out by hand: times are multiplied by 900 and truncated; the
// fraction done is (frames - left) / frames.
#include "timer/transitiontimer.h"

#include "game/globals.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	Unsorted::CurrentFrame = 1000;
	TransitionTimer t;
	Check("ctor: timer started now with nothing left", t.ActionTimer.StartTime == 1000 && t.ActionTimer.TimeLeft == 0);
	Check("ctor: no frames, state 00", t.Rate2 == 0 && t.AreStates00() && !t.AreStates01() && !t.AreStates10() && !t.AreStates11());
	Check("not started: not finished", !t.IsTimerFinished());
	Check("not started: fully done", t.PercentageDone() == 1.0);

	t.StartTimer11(1.0);
	Check("start 11: 900 frames", t.Rate1 == 900.0 && t.Rate2 == 900 && t.ActionTimer.TimeLeft == 900 && t.ActionTimer.StartTime == 1000);
	Check("start 11: state 11", t.AreStates11() && t.State1 && t.State2);
	Check("just started: not finished, 0 done", !t.IsTimerFinished() && t.PercentageDone() == 0.0);
	Unsorted::CurrentFrame = 1450;
	Check("half way", t.PercentageDone() == 0.5 && !t.IsTimerFinished());
	Unsorted::CurrentFrame = 1900;
	Check("at the end: finished, 1.0 done", t.IsTimerFinished() && t.PercentageDone() == 1.0);
	Unsorted::CurrentFrame = 2500;
	Check("past the end: still finished", t.IsTimerFinished() && t.PercentageDone() == 1.0);

	// Update reverses: with nothing left, all 900 frames are left again,
	// counted from the old start (so immediately used up at this frame).
	t.Update();
	Check("update flips to 10 with the frames reversed", t.AreStates10() && t.ActionTimer.TimeLeft == 900 && t.ActionTimer.StartTime == 1000);
	Check("reversed from the old start: already done", t.PercentageDone() == 1.0);

	// Update mid-way: frames done become frames left.
	Unsorted::CurrentFrame = 1000;
	t.StartTimer11(1.0);
	Unsorted::CurrentFrame = 1300;
	t.Update();
	Check("update at 300 of 900 leaves 300", t.ActionTimer.TimeLeft == 300 && t.AreStates10());
	Check("300 left from frame 1000 at frame 1300: used up", t.PercentageDone() == 1.0);

	// SetToDone from 11 goes to 01; a start toward 11 is then ignored,
	// one toward 10 is taken.
	t.StartTimer11(2.0);
	Check("restart from 10 toward 11", t.AreStates11() && t.Rate2 == 1800);
	t.SetToDone();
	Check("done from 11 is 01", t.AreStates01());
	t.StartTimer11(3.0);
	Check("start 11 while at 01 does nothing", t.AreStates01() && t.Rate2 == 1800);
	t.StartTimer10(0.5);
	Check("start 10 from 01: 450 frames toward 10", t.AreStates10() && t.Rate2 == 450 && t.Rate1 == 450.0);
	t.SetToDone();
	Check("done from 10 is 00", t.AreStates00());
	t.StartTimer10(1.0);
	Check("start 10 while at 00 does nothing", t.AreStates00() && t.Rate2 == 450);

	// No frames at all: finished at once. A fraction of a frame truncates
	// to none.
	t.StartTimer11(0.0);
	Check("zero time: finished and done", t.IsTimerFinished() && t.PercentageDone() == 1.0 && t.Rate2 == 0);
	t.SetToDone();
	t.StartTimer10(0.001);
	// 0.001 * 900 is 0.9000000000000000187 exactly, which chops to the
	// double below 0.9.
	Check("0.9 of a frame truncates to 0", t.Rate2 == 0 && t.Rate1 == 0.8999999999999999);

	// A negative time counts as finished: nothing can be left.
	t.SetToDone();
	t.StartTimer11(-1.0);
	Check("negative time: finished", t.Rate2 == -900 && t.IsTimerFinished() && t.PercentageDone() == 1.0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
