// (?) CycleTimerClass (wave 26, lower range): a stopwatch unreachable in
// gamemd.

#include "runtime/cycletimerclass.h"

#include "platform/cpu.h"

namespace {

// Not a game function: the 64-bit counter shifted right by 4, its low
// word (shr/shl/or written out each time).
unsigned Now()
{
	unsigned high = 0;
	unsigned const low = CPU::ReadTimeStamp(&high); // 0x7C6064
	return low >> 4 | high << 28;
}

} // namespace

// gamemd 0x4318F0 CycleTimerClass::CycleTimerClass() (?)
CycleTimerClass::CycleTimerClass()
	: StartTime(Now()), Total(0), Samples(0), Calls(0)
{
}

// gamemd 0x431920 CycleTimerClass::Reset() (?)
void CycleTimerClass::Reset()
{
	Total = 0;   // +0x08
	Samples = 0; // +0x0C
	Calls = 0;   // +0x10
}

// gamemd 0x431930 CycleTimerClass::Start(bool) (?)
void CycleTimerClass::Start(bool reset)
{
	if (reset) {
		Total = 0;
		Samples = 0;
		Calls = 0;
	}
	StartTime = Now(); // +0x00
	// (The executable stores an uninitialized stack word at +0x04 here;
	// it is left alone.)
}

// gamemd 0x431970 CycleTimerClass::StopAveraged() (?)
void CycleTimerClass::StopAveraged()
{
	unsigned const elapsed = Now() - StartTime;
	if (Samples == 0x100) {
		Total = Total - (Total >> 8) + elapsed;
		++Calls;
		return;
	}
	++Samples;
	Total += elapsed;
	++Calls;
}

// gamemd 0x4319D0 CycleTimerClass::Stop() (?)
void CycleTimerClass::Stop()
{
	Total += Now() - StartTime;
	++Samples;
	++Calls;
}

// gamemd 0x431A10 CycleTimerClass::Average() const (?)
unsigned CycleTimerClass::Average() const
{
	if (Samples != 0) {
		return Total / Samples;
	}
	return 0;
}
