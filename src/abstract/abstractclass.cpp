#include "abstract/abstractclass.h"

// gamemd 0x410220 AbstractClass::Fetch_ID() const
int AbstractClass::Fetch_ID() const
{
	// The original reads the dword at +0x0C from the IRTTITypeInfo interface
	// pointer it is called through (the object's +0x04), so the object's +0x10.
	return UniqueID;
}

// gamemd 0x40DD70 AbstractClass::AsTechno(AbstractClass *) (?)
AbstractClass * AbstractClass::AsTechno(AbstractClass * object)
{
	// The original is a member called with a possibly null `this`; it is a
	// static function here so the null test stays well defined.
	if (object != nullptr) {
		switch (object->WhatAmI()) {
		case AbstractType::Unit:
		case AbstractType::Aircraft:
		case AbstractType::Building:
		case AbstractType::Infantry:
			return object;
		default:
			break;
		}
	}
	return nullptr;
}
