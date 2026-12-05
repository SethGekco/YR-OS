#include "runtime/millisecondtimerclass.h"

#include "game/game.h"
#include "platform/cpu.h"
#include "platform/mmtimer.h"
#include "platform/time.h"
#include "runtime/fpu.h"

namespace {

bool HostPerformanceFrequency(unsigned long long * frequency)
{
	*frequency = 0;
	return false;
}

} // namespace

bool (*Platform::PerformanceFrequency)(unsigned long long * frequency) = HostPerformanceFrequency;

int MillisecondTimerClass::ProcessorFamily = -1; // 0x82C24C, -1 in the executable's data
bool MillisecondTimerClass::ProcessorHasMMX = false; // 0xABEED4
// The constructor (0x5B1D90), and the destructor (0x5B1E20) registered
// with atexit (through the stub 0x40D330).
// gamemd 0x40D310 MillisecondTimerClass::Lighting initializer (?)
// gamemd 0x40D330 MillisecondTimerClass::Lighting exit routine (?)
MillisecondTimerClass MillisecondTimerClass::Lighting; // 0x884D88

// gamemd 0x5CAF70 MillisecondTimerClass::PerformanceFrequency(long *) (?)
unsigned MillisecondTimerClass::PerformanceFrequency(long * high)
{
	unsigned long long frequency = 0;
	if (!Platform::PerformanceFrequency(&frequency)) { // QueryPerformanceFrequency
		*high = 0;
		return 0;
	}
	*high = static_cast<long>(frequency >> 32);
	return static_cast<unsigned>(frequency);
}

// gamemd 0x5B1D90 MillisecondTimerClass::MillisecondTimerClass()
MillisecondTimerClass::MillisecondTimerClass()
{
	TicksPerMillisecond = 1.0;
	long high = 0;
	unsigned const low = PerformanceFrequency(&high); // 0x5CAF70
	if (low == 0 && high == 0) {
		// timeBeginPeriod(1) (0x7E1538): the host clock already counts
		// whole milliseconds.
		return;
	}
	// The executable prints the low half here (compiled out, 0x4068E0).
	// Both halves as unsigned 64-bit numbers: high x 2^32 + low, x 0.001.
	double const ticks = static_cast<double>(static_cast<unsigned>(high)) * 4294967296.0 + static_cast<double>(low);
	TicksPerMillisecond = FPU::Chop_Multiply(ticks, 0.001); // 0x7E51F8, 0x7E3818
}

// gamemd 0x5B1E20 MillisecondTimerClass::~MillisecondTimerClass()
MillisecondTimerClass::~MillisecondTimerClass()
{
	// Both halves compared with 1.0's (0, 0x3FF00000). Quirk kept: the
	// constructor asked for nothing in this case.
	if (TicksPerMillisecond != 1.0) { // +0x00
		Platform::Time_End_Period(1); // timeEndPeriod 0x7E152C
	}
}

unsigned MillisecondTimerClass::StampLow = 0;  // 0xABFB00
unsigned MillisecondTimerClass::StampHigh = 0; // 0xABFAFC

// gamemd 0x5CAFB0 MillisecondTimerClass::Stamp() (?)
void MillisecondTimerClass::Stamp()
{
	unsigned high = 0;
	StampLow = CPU::ReadTimeStamp(&high); // rdtsc: EAX
	StampHigh = high;                     // EDX
}

// gamemd 0x5B1E40 MillisecondTimerClass::Milliseconds() const (?)
long double MillisecondTimerClass::Milliseconds() const
{
	if (ProcessorFamily == -1) {
		Game::IdentifyProcessor(&ProcessorFamily, &ProcessorHasMMX, nullptr, 0); // 0x4E6150
	}
	// Exactly 1.0 (both halves compared) means no counter.
	if (TicksPerMillisecond != 1.0 && ProcessorFamily > 4) {
		unsigned high = 0;
		unsigned const low = CPU::ReadTimeStamp(&high); // 0x7C6064
		return (static_cast<long double>(high) * 4294967296.0L + static_cast<long double>(low))
			/ static_cast<long double>(TicksPerMillisecond);
	}
	return static_cast<long double>(Platform_TimeGetTime()); // timeGetTime, unsigned
}
