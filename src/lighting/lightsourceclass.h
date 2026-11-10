#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// A light on the map (YRpp LightSourceClass.h): an AbstractClass (0x24
// bytes) followed by its strength, tint and position, 0x4C bytes. Converted
// from gamemd 0x554760 / 0x555080 / 0x555070 / 0x555130 / 0x555140.
//
// Not converted: the destructor (0x555150: it leaves Array, announces
// itself through the converted AbstractClass::AnnounceExpiredPointer and
// switches an active light off through 0x554AF0, not converted), Activate,
// Deactivate and ChangeLevels (0x554A60, 0x554A80, 0x554AA0, all through
// 0x554AF0), Load and Save.
// Until then an object that goes away stays listed in Array.
class LightSourceClass : public AbstractClass
{
public:
	// (?) A cell waiting to be relit; only pointers to it are held so far
	// (the name is the one in its vector's vtable,
	// DynamicVectorClass<LightSourceClass::PendingCellClass*>).
	class PendingCellClass;

	// A light at (x, y, z) reaching `visibility` leptons, of `intensity`
	// and the tint given; detail level 2, switched off; appended to Array
	// (when the vector takes it).
	LightSourceClass(int x, int y, int z, int visibility, int intensity, int red, int green, int blue);

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C).
	// gamemd 0x555140 LightSourceClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::LightSource; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x555130 LightSourceClass::Size() const
	int Size() const override { return 0x4C; }

	// Slot 13 (+0x34): nothing of its own; AbstractClass's.
	void ComputeCRC(CRCEngine & crc) const override;

	static DynamicVectorClass<LightSourceClass *> Array; // 0xABCA10

	int LightIntensity = 0;    // +0x24
	int LightTint[3] = {};     // +0x28  YRpp TintStruct (red, green, blue)
	int DetailLevel = 2;       // +0x34
	CoordStruct Location;      // +0x38
	int LightVisibility = 0;   // +0x44
	bool Activated = false;    // +0x48
};
