#pragma once

#include "abstracttype/abstracttypeclass.h"

// A map tag's definition (YRpp TagTypeClass.h): an AbstractTypeClass
// followed by the repeat kind and the trigger type it fires. Only the type
// array lookup is converted so far. The INI constructor is not converted
// yet (MERGE); the default constructor is the loading path (see
// AbstractTypeClass()).
class TagTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::TagType; }

	// Items and Count of the DynamicVectorClass<TagTypeClass*>
	// TagTypeClass::Array at 0xB0E780 (MERGE when the vector exists).
	static TagTypeClass ** ArrayItems;  // 0xB0E784
	static int ArrayCount;              // 0xB0E790

	// The first type whose ID or Name equals `name` ignoring case, or null
	// (also for a null name).
	static TagTypeClass * FindByNameOrID(char const * name);
};
