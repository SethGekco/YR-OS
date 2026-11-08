#pragma once

#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

// Building footprints (YRpp GeneralDefinitions.h). The value indexes the
// width and height tables in buildingtypeclass.cpp.
enum class Foundation : int
{
	_1x1 = 0,
	_2x1 = 1,
	_1x2 = 2,
	_2x2 = 3,
	_2x3 = 4,
	_3x2 = 5,
	_3x3 = 6,
	_3x5 = 7,
	_4x2 = 8,
	_3x3Refinery = 9,
	_1x3 = 10,
	_3x1 = 11,
	_4x3 = 12,
	_1x4 = 13,
	_1x5 = 14,
	_2x6 = 15,
	_2x5 = 16,
	_5x3 = 17,
	_4x4 = 18,
	_3x4 = 19,
	_6x4 = 20,
	_0x0 = 21,
};

// A building type: a TechnoTypeClass (0xDF8 bytes) followed by the building
// keys. Only the fields the converted functions touch are declared, with
// their original offsets. The INI constructor is not converted yet (MERGE);
// the default constructor is the loading path (see AbstractTypeClass()).
class BuildingTypeClass : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::BuildingType; }

	SHPStruct * Buildup = nullptr;       // +0xE00  the build-up animation's shape
	bool BuildupLoaded = false;          // +0xE04
	int BuildCat = 0;                    // +0xE08  YRpp BuildCat: 5 is Combat (a defense)
	int Adjacent = 0;                    // +0xEB4  how far from a base the building may be placed
	int Power = 0;                       // +0xEE0  power produced
	int Drain = 0;                       // +0xEE4  power consumed
	int ExtraPowerBonus = 0;             // +0xEE8
	int ExtraPowerDrain = 0;             // +0xEEC
	Foundation Shape = Foundation::_1x1; // +0xEF0  YRpp: Foundation
	bool BaseNormal = false;             // +0x154F other buildings may be placed next to it
	bool EligibileForAllyBuilding = false; // +0x1550 YRpp's spelling; allies may build next to it
	bool Bib = false;                    // +0x1570 has a bib row below the footprint
	bool ClickRepairable = false;        // +0x157A the player may toggle repair on it
	bool FreeBuildup = false;            // +0x1762 the build-up shape may be freed after use

	// Frees the build-up shape when FreeBuildup allows it.
	void ClearBuildUp();

	// Footprint size in cells. YRpp declares both as short; the executable
	// returns a word.
	int GetFoundationWidth() const;
	int GetFoundationHeight(bool includeBib) const;

	// A one-cell building that unpacks into a vehicle (a deployed tank).
	bool IsVehicle() const;

	// The index in BuildingTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All building types: the DynamicVectorClass<BuildingTypeClass*> at
	// 0xA83C68. ArrayItems and ArrayCount are references into it, kept for
	// the code written against the pair.
	static DynamicVectorClass<BuildingTypeClass *> Array;
	static BuildingTypeClass **& ArrayItems; // 0xA83C6C
	static int & ArrayCount;                 // 0xA83C78
};
