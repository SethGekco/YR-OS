#pragma once

// A sound effect from sound(md).ini (YRpp VocClass.h; no vtable). Only the
// two fields the converted AudioController code reads are declared (MERGE:
// the list header at +0x00, the volume block, the sample table and the
// rest; the class's own functions at 0x74FCxx-0x7514xx are not converted).
class VocClass
{
public:
	// Bits of Control (YRpp SoundControl); only the one that is tested.
	enum : unsigned
	{
		ControlLoop = 0x1, // Control=loop
	};

	unsigned Control = 0; // +0x10  the Control= keywords as SoundControl bits
	int Loop = 0;         // +0x4C  Loop=: how many times a looping sound repeats, 0 for until it is ended
};
