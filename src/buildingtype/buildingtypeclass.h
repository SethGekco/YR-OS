#pragma once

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

// A building type: a TechnoTypeClass followed by the building keys. Only
// the fields the converted functions touch are declared, with their
// original offsets. The INI constructor is not converted yet (MERGE); the
// default constructor is the loading path (see AbstractTypeClass()).
class BuildingTypeClass : public TechnoTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::BuildingType; }

	Foundation Shape = Foundation::_1x1; // +0xEF0  YRpp: Foundation
	bool Bib = false;                    // +0x1570 has a bib row below the footprint

	// Footprint size in cells. YRpp declares both as short; the executable
	// returns a word.
	int GetFoundationWidth() const;
	int GetFoundationHeight(bool includeBib) const;

	// The index in BuildingTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All building types: Items and Count of the
	// DynamicVectorClass<BuildingTypeClass*> at 0xA83C68 (MERGE when the
	// vector itself exists).
	static BuildingTypeClass ** ArrayItems; // 0xA83C6C
	static int ArrayCount;                  // 0xA83C78
};
