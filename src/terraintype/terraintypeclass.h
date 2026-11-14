#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

// A terrain object type (trees, rocks; [TerrainTypes] in rulesmd.ini): an
// ObjectTypeClass (0x294 bytes) followed by the keys below, 0x2BC bytes in
// all. Names and offsets from YRpp's TerrainTypeClass.h; the default
// constructor is the loading path (see AbstractTypeClass()).
class TerrainTypeClass : public ObjectTypeClass
{
public:
	TerrainTypeClass() = default;

	// A new type named `id` (YRpp's constructor): ObjectTypeClass's,
	// then the fields below cleared (ArrayIndex -1) but the occupation
	// bits, 7 (all three sub-cells) in both theaters; RadarInvisible,
	// IsLogic and Insignificant set, Selectable and LegalTarget cleared;
	// appended to Array (AddItem inline) and ArrayIndex set to its place
	// there (the first entry that is this type; -1 when the list could not
	// grow); Strength -1 and Armor 6 last.
	explicit TerrainTypeClass(char const * id);

	// Slot 11 (+0x2C): 0x71E330 returns 0x25.
	// gamemd 0x71E330 TerrainTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::TerrainType; }

	// Slot 36 (+0x90): FoundationData, or a one-entry list holding only
	// the (0x7FFF, 0x7FFF) terminator when the type has none (a static of
	// the executable at 0xB0ED78, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Every terrain type (YRpp ABSTRACTTYPE_ARRAY at 0xA8E318).
	static DynamicVectorClass<TerrainTypeClass *> & Array; // 0xA8E318

	int ArrayIndex = -1;                  // +0x294
	int Foundation = 0;                   // +0x298
	ColorStruct RadarColor{};             // +0x29C
	int AnimationRate = 0;                // +0x2A0
	float AnimationProbability = 0.0f;    // +0x2A4
	int TemperateOccupationBits = 0;      // +0x2A8  which sub-cell bits (1, 2, 4 -> 0x4, 0x8, 0x10) the object takes in a temperate theater
	int SnowOccupationBits = 0;           // +0x2AC  the same in snow
	bool WaterBound = false;              // +0x2B0
	bool SpawnsTiberium = false;          // +0x2B1
	bool IsFlammable = false;             // +0x2B2
	bool IsAnimated = false;              // +0x2B3
	bool IsVeinhole = false;              // +0x2B4
	CellStruct * FoundationData = nullptr; // +0x2B8  cell offsets of the footprint, ended by (0x7FFF, 0x7FFF)
};
