#pragma once

#include "object/objectclass.h"

class TerrainTypeClass;

// A terrain object (tree, rock): an ObjectClass followed by its type. Only
// the kind and the type field are declared; none of its methods
// (0x71B000-0x71E000) is converted yet, and it stays abstract (the
// ObjectClass slots left pure, and GetType until TerrainTypeClass exists).
// Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
	// 0x71D300: mov eax, 0x24.
	// gamemd 0x71D300 TerrainClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Terrain; }

	// Slot 34 (+0x88). 0x71D150 is vtable-only (mov eax, [ecx+0xC8]), but
	// TerrainTypeClass has no header yet, so the slot stays pure.
	ObjectTypeClass * GetType() const override = 0;

	TerrainTypeClass * Type = nullptr; // +0xC8
};
