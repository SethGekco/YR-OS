#pragma once

// (?) A stopwatch on the processor's time stamp counter, in units of 16
// cycles: Start notes the counter, Stop adds the cycles since to a total
// and counts the sample; the average is the total over the samples. One
// Stop keeps at most 256 samples (a running average past them). No
// vtable; at least 0x14 bytes. Nothing in the executable calls its
// functions (0x4318F0 .. 0x431A24, between BeaconManagerClass and
// BufferIOFileClass), so the class's name and the names of its fields are
// chosen by behavior (?); the offsets are the executable's.
class CycleTimerClass
{
public:
	// Started now, nothing counted.
	CycleTimerClass();

	// Nothing counted (the start is kept).
	void Reset();

	// Started now, after Reset when `reset` is set. Quirk: the executable
	// also stores an uninitialized stack word at +0x04; it is left alone
	// here.
	void Start(bool reset);

	// The cycles since Start added to Total as one more sample; at 256
	// samples the total first loses a 256th of itself instead (a running
	// average) and Samples stays. Calls counts every stop.
	void StopAveraged();

	// The cycles since Start added to Total as one more sample, without
	// a bound.
	void Stop();

	// Total over Samples, 0 without samples (unsigned division).
	unsigned Average() const;

	unsigned StartTime;     // +0x00  the counter over 16 at Start
	unsigned unknown_4 = 0; // +0x04  Start's uninitialized stack word in the executable
	unsigned Total;         // +0x08
	unsigned Samples;       // +0x0C
	int Calls;              // +0x10
};
