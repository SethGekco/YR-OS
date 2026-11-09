#pragma once

#include "abstracttype/abstracttypeclass.h"

// A country (YRpp HouseTypeClass): an AbstractTypeClass followed by the
// side, colour and multiplayer keys. Only the fields the converted
// functions touch are declared. YRpp lists ArrayIndex and ArrayIndex2
// next to each other here; +0xB8 is the one the executable reads
// (HouseClass::FindByCountryIndex, FindIndexOfName). The INI constructor
// is not converted yet (MERGE); the default constructor is the loading
// path (see AbstractTypeClass()).
class HouseTypeClass : public AbstractTypeClass
{
public:
	AbstractType WhatAmI() const override { return AbstractType::HouseType; }

	// Items and Count of the DynamicVectorClass<HouseTypeClass*>
	// HouseTypeClass::Array at 0xA83C98 (MERGE when the vector exists).
	static HouseTypeClass ** ArrayItems;  // 0xA83C9C
	static int ArrayCount;                // 0xA83CA8

	// The ArrayIndex of the country whose Name or ID matches (ASCII case
	// ignored); -2 for "<random>", -1 for no match or a null name.
	static int FindIndexOfName(char const * name);

	int ArrayIndex = -1;          // +0xB8
	int SideIndex = -1;           // +0xBC  index in SideClass::Array
	int ColorSchemeIndex = -1;    // +0xC0
	double FirepowerMult = 1.0;   // +0xC8
	double GroundspeedMult = 1.0; // +0xD0
	double AirspeedMult = 1.0;    // +0xD8
	double ArmorMult = 1.0;       // +0xE0
	double ROFMult = 1.0;         // +0xE8
	double CostMult = 1.0;        // +0xF0
	double BuildtimeMult = 1.0;   // +0xF8
	float ArmorInfantryMult = 1.0f;  // +0x100
	float ArmorUnitsMult = 1.0f;     // +0x104
	float ArmorAircraftMult = 1.0f;  // +0x108
	float ArmorBuildingsMult = 1.0f; // +0x10C
	float ArmorDefensesMult = 1.0f;  // +0x110
	float CostInfantryMult = 1.0f;   // +0x114
	float CostUnitsMult = 1.0f;      // +0x118
	float CostAircraftMult = 1.0f;   // +0x11C
	float CostBuildingsMult = 1.0f;  // +0x120
	float CostDefensesMult = 1.0f;   // +0x124
	float SpeedInfantryMult = 1.0f;  // +0x128
	float SpeedUnitsMult = 1.0f;     // +0x12C
	float SpeedAircraftMult = 1.0f;  // +0x130
	float BuildtimeInfantryMult = 1.0f;  // +0x134
	float BuildtimeUnitsMult = 1.0f;     // +0x138
	float BuildtimeAircraftMult = 1.0f;  // +0x13C
	float BuildtimeBuildingsMult = 1.0f; // +0x140
	float BuildtimeDefensesMult = 1.0f;  // +0x144
	float IncomeMult = 1.0f;      // +0x148
};
