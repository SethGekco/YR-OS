#pragma once

#include "object/objectclass.h"
#include "terraintype/terraintypeclass.h"

// A terrain object (tree, rock): an ObjectClass followed by its type. Only
// the kind, the type and the slots converted so far are declared; the rest
// of its methods (0x71B000-0x71E000) are not converted yet, and it stays
// abstract (Mark pure). Names from YRpp's TerrainClass.h.
class TerrainClass : public ObjectClass
{
public:
	// 0x71D300: mov eax, 0x24.
	// gamemd 0x71D300 TerrainClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Terrain; }

	// Slot 34 (+0x88). 0x71D150 is vtable-only: mov eax, [ecx+0xC8].
	ObjectTypeClass * GetType() const override { return Type; }

	// Slot 61 (+0xF4): clears the type's occupation bits (Temperate or
	// Snow, by the scenario's theater: 1 -> 0x4, 2 -> 0x8, 4 -> 0x10) from
	// the ground flags of the cell under `coords` (MapClass::GetCellAt).
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124). Pure: TerrainClass's body (0x71BFB0) moves the
	// object through MapClass::RemoveContentAt (0x5687F0) and AddContentAt
	// (0x5683C0), not converted.
	bool Mark(MarkType mark) override = 0;

	TerrainTypeClass * Type = nullptr; // +0xC8
};
