#pragma once

#include "types/objecttypeclass.h"

// An animation type from artmd.ini (YRpp AnimTypeClass.h): an
// ObjectTypeClass followed by the animation keys. Only the type array
// lookup is converted so far; the INI constructor is not (MERGE), the
// default constructor is the loading path (see AbstractTypeClass()).
class AnimTypeClass : public ObjectTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::AnimType; }

	// The index in AnimTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All animation types: Items and Count of the
	// DynamicVectorClass<AnimTypeClass*> at 0x8B4150 (MERGE when the vector
	// itself exists).
	static AnimTypeClass ** ArrayItems; // 0x8B4154
	static int ArrayCount;              // 0x8B4160
};
