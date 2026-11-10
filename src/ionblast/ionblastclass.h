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

	static DynamicVectorClass<IonBlastClass *> Array; // 0xAA0118

	CoordStruct Location;    // +0x00
	int Lifetime = 0;        // +0x0C
	int DisableIonBeam = 0;  // +0x10  a BOOL: 1 shows only the impact (the psychic dominator)
};
