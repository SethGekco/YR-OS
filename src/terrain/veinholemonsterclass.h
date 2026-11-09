#pragma once

#include "core/basicstructures.h"
#include "terrain/terrainclass.h"

struct ClassID;  // types/technotypeclass.h

// A veinhole monster (YRpp VeinholeMonsterClass.h): a TerrainClass (0xE0
// bytes) followed by the growth logic and the animation state, 0x108 bytes
// in all. Only the fields the converted functions read are declared.
// Converted: GetVeinholeMonsterFrom (0x74CD60), WhatAmI (0x74F310).
// GetVeinholeMonsterAt (0x74CDB0) reads a byte map through a pointer at
// +0xC4, inside what YRpp's TerrainClass layout calls the animation stage;
// it waits for that layout to be settled. GetTerrainType (0x74EF00) waits
// for RulesClass's field at +0xFF4.
class VeinholeMonsterClass : public TerrainClass
{
public:
	// Slot 30 (+0x78): no layer (-1): the monster is drawn by its own code.
	// gamemd 0x74F330 VeinholeMonsterClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::None; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x74F320 VeinholeMonsterClass::Size() const
	int Size() const override { return 0x108; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by, written into `id`; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long GetClassID(ClassID * id) const override;

	// Items and Count of the DynamicVectorClass<VeinholeMonsterClass*>
	// VeinholeMonsterClass::Array at 0xB1D290 (MERGE when the vector exists).
	static VeinholeMonsterClass ** ArrayItems;  // 0xB1D294
	static int ArrayCount;                      // 0xB1D2A0

	// gamemd 0x74F310 VeinholeMonsterClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::VeinholeMonster; }

	// The last monster in the array whose Position is `cell`, or null. A
	// member in YRpp (__fastcall with the cell in ECX); a static here.
	static VeinholeMonsterClass * GetVeinholeMonsterFrom(CellStruct const * cell);

	CellStruct Position{};  // +0xF8  the cell the monster sits on
};
