#pragma once

class AudioIDXData;
class VocClass;

// The handle an object keeps on a sound it is playing (YRpp Audio.h,
// AudioController), 0x14 bytes. ObjectClass carries two (the ambient
// sound and a custom sound). The constructor at 0x405BE0 (the lower
// range's) clears the first three words and points AudioIndex at the one
// AudioIDXData instance (0x87E294); the default member initializers give
// a fresh object the same state, except that no static instance of
// AudioIDXData is declared yet (MERGE), so AudioIndex starts null.
struct AudioController
{
	void * Event = nullptr;              // +0x00
	unsigned Stamp = 0;                  // +0x04
	VocClass * EventType = nullptr;      // +0x08
	AudioIDXData ** AudioIndex = nullptr; // +0x0C  &AudioIDXData::Instance in the executable
	unsigned Unused = 0;                 // +0x10  not written by the constructor
};
