#pragma once

#include "abstract/abstractclass.h"

class HouseClass;

// An object that can stand on the map. Only what the converted functions
// touch is declared (MERGE: ObjectClass vtable and fields).
class ObjectClass : public AbstractClass
{
public:
	virtual HouseClass * GetOwningHouse() const = 0; // vtable +0x3C (slot 15)

	// Next object in the same cell (or transport): a singly linked list
	// threaded through the objects themselves.
	ObjectClass * NextObject = nullptr; // +0x30
};
