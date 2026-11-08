#include "abstract/abstractclass.h"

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
