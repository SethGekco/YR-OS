#pragma once

#include "object/objectclass.h"
#include "types/objecttypeclass.h"

// An animation type from artmd.ini (YRpp AnimTypeClass.h): an
// ObjectTypeClass followed by the animation keys. Only the type array
// lookup is converted so far; the INI constructor is not (MERGE), the
// default constructor is the loading path (see AbstractTypeClass()).
class AnimTypeClass : public ObjectTypeClass
{
public:
	// gamemd 0x428E50 AnimTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AnimType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x378).
	// gamemd 0x428E70 AnimTypeClass::Size() const
	int Size() const override { return 0x378; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 16 (+0x40).
	// gamemd 0x428E60 AnimTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 32 (+0x80): animations are not placed through their type (xor
	// al, al; ret 8).
	// gamemd 0x428E80 AnimTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override { (void)mapCoords; (void)owner; return false; }

	int ArrayIndex = -1;             // +0x294
	int Start = 0;                   // +0x2B4  the first frame (Start=)
	int End = 0;                     // +0x2C0  the last frame (End=)
	enum Layer Layer = Layer::Ground; // +0x364  YRpp Layer; where a free-standing animation is drawn

	// The index in AnimTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All animation types: Items and Count of the
	// DynamicVectorClass<AnimTypeClass*> at 0x8B4150 (MERGE when the vector
	// itself exists).
	static AnimTypeClass ** ArrayItems; // 0x8B4154
	static int ArrayCount;              // 0x8B4160
};
