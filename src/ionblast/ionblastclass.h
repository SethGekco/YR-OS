#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// The impact of an ion cannon (YRpp IonBlastClass.h), 0x14 bytes. Converted
// from gamemd 0x53CB10 / 0x53CB90; Update, UpdateAll and DrawAll are later
// conversions.
class IonBlastClass
{
public:
	// A blast at `location`, appended to Array (when the vector takes it).
	explicit IonBlastClass(CoordStruct location);

	// Leaves Array.
	~IonBlastClass();

	// (?) The square rings around a pixel numbered outward: number
	// `index` (1 and up; 0 is the centre) as an offset. Ring r holds the
	// 8r numbers after the first r - 1 rings; it starts at (r, -r) and
	// goes down the right side (y rising), then along the bottom (x
	// falling), up the left side and along the top back to (r - 1, -r).
	// The executable takes `result` in ECX and `index` in EDX and answers
	// `result`. An index of 0 or less (never asked for) gives
	// (1, index - 2). Named by behavior.
	static Point2D * RingOffset(Point2D * result, int index);
	// (?) The inverse of RingOffset: the number of offset (x, y), 0 for
	// (0, 0). Named by behavior.
	static int RingIndex(int x, int y);

	static DynamicVectorClass<IonBlastClass *> Array; // 0xAA0118

	CoordStruct Location;    // +0x00
	int Lifetime = 0;        // +0x0C
	int DisableIonBeam = 0;  // +0x10  a BOOL: 1 shows only the impact (the psychic dominator)
};
