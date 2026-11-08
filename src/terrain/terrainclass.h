#pragma once

#include "object/objectclass.h"

// A terrain object (tree, rock): an ObjectClass followed by its type. Only
// the class itself is declared so far, as the target of
// TargetClass::As_Terrain's dynamic_cast; none of its methods
// (0x71B000-0x71E000) is converted yet, and it stays abstract (the
// ObjectClass virtuals) until they are. Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::Terrain; }
};
