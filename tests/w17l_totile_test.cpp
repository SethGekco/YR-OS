// VERIFIES 0x465CC0
// The ToTile= tiles read again (wave 17b, lower range):
// BuildingTypeClass::Init_ToTile over three building types and two tiles
// of the test's own, with an in-memory rules INI. Expected values by hand
// from the disassembly.
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Run()
{
	IsometricTileTypeClass * const clear = new IsometricTileTypeClass;
	IsometricTileTypeClass * const road = new IsometricTileTypeClass;
	std::strcpy(clear->ID, "W17LCLR");
	std::strcpy(road->ID, "W17LROAD");
	int const tiles = IsometricTileTypeClass::Array.Count;
	IsometricTileTypeClass::Array.AddItem(clear);
	IsometricTileTypeClass::Array.AddItem(road);

	static BuildingTypeClass bridge;
	static BuildingTypeClass plain;
	static BuildingTypeClass bare;
	std::strcpy(bridge.ID, "W17LBRDG");
	std::strcpy(plain.ID, "W17LPLN");
	std::strcpy(bare.ID, "W17LBARE");
	plain.ToTile = clear;
	bare.ToTile = clear;
	CCINIClass rules;
	rules.WriteString("W17LBRDG", "ToTile", "w17lroad");
	rules.WriteString("W17LPLN", "ToTile", "W17LNONE"); // no such tile (0xFFFF): kept
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;
	DynamicVectorClass<BuildingTypeClass *> & types = BuildingTypeClass::Array;
	int const savedCount = types.Count;
	types.AddItem(&bridge);
	types.AddItem(&plain);
	types.AddItem(&bare);

	BuildingTypeClass::Init_ToTile();
	Check("the named tile, its name without case", bridge.ToTile == road);
	Check("an unknown name keeps the old", plain.ToTile == clear);
	Check("no key and no default: an empty name, kept", bare.ToTile == clear);

	types.Count = savedCount;
	CCINIClass::INI_Rules = savedRules;
	IsometricTileTypeClass::Array.Count = tiles;
	delete road;
	delete clear;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the types die announcing themselves to the rules
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
