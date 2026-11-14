// The small name tables of the game kinds and the INI readers and writers
// built on them (wave 15a, rules agent). Expected values by hand from the
// tables in the executable's data (the edges at 0x7E1B60, the movement
// kinds at 0x81DA58, the layers at 0x81DA78, the category pairs at
// 0x81B7C8, the build categories at 0x819288, the abilities at 0x8463B8)
// and the disassembly of each lookup.
// VERIFIES 0x48DB80
// VERIFIES 0x48DEB0
// VERIFIES 0x48DFD0
// VERIFIES 0x48DFF0
// VERIFIES 0x48E030
// VERIFIES 0x48E050
// VERIFIES 0x48E090
// VERIFIES 0x473960
// VERIFIES 0x473980
// VERIFIES 0x45DD20
// VERIFIES 0x45DD50
// VERIFIES 0x74FEF0
// VERIFIES 0x6CEE60
// VERIFIES 0x4749E0
// VERIFIES 0x474A20
// VERIFIES 0x474F50
// VERIFIES 0x475060
// VERIFIES 0x4750A0
// VERIFIES 0x4750D0
// VERIFIES 0x4754B0
// VERIFIES 0x475510
// VERIFIES 0x475980
// VERIFIES 0x476FC0
// VERIFIES 0x477020
// VERIFIES 0x477050
// VERIFIES 0x4770B0
// VERIFIES 0x477640
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "rules/nametables.h"
#include "runtime/gamenew.h"
#include "super/superweapontypeclass.h"
#include "types/technotypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(char const * text, char const * expected)
{
	return text != nullptr && std::strcmp(text, expected) == 0;
}

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[200];
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestTables()
{
	using namespace NameTables;
	Check("edge: names", EdgeFromName("north") == 0 && EdgeFromName("AIR") == 4 && EdgeFromName("West") == 3);
	Check("edge: unknown and null", EdgeFromName("Up") == -1 && EdgeFromName(nullptr) == -1);

	Check("land: names", Same(LandTypeName(0), "Clear") && Same(LandTypeName(11), "Weeds") && Same(LandTypeName(7), "Rough"));
	Check("land: outside", Same(LandTypeName(12), "<none>") && Same(LandTypeName(-1), "<none>"));

	Check("speed: from names", SpeedTypeFromName("amphibious") == 6 && SpeedTypeFromName("Foot") == 0
		&& SpeedTypeFromName("FloatBeach") == 7 && SpeedTypeFromName("Jumpjet") == -1 && SpeedTypeFromName(nullptr) == -1);
	Check("speed: names", Same(SpeedTypeName(1), "Track") && Same(SpeedTypeName(8), "<none>") && Same(SpeedTypeName(-1), "<none>"));

	Check("layer: from names", LayerFromName("top") == 4 && LayerFromName("Underground") == 0 && LayerFromName("x") == -1
		&& LayerFromName(nullptr) == -1);
	Check("layer: names", Same(LayerName(3), "Air") && Same(LayerName(5), "<none>"));

	Check("category: short names", Same(CategoryName(2), "VIP") && Same(CategoryName(10), "AirLift")
		&& Same(CategoryName(11), "<none>") && Same(CategoryName(-1), "<none>"));
	Check("category: by short or long name", CategoryFromName("VIP/Agent") == 2 && CategoryFromName("afv") == 4
		&& CategoryFromName("Misc. Support Vehicle") == 7 && CategoryFromName("Tank") == -1 && CategoryFromName(nullptr) == -1);

	Check("build category: names by value", Same(BuildCatName(2), "Resource") && Same(BuildCatName(3), "Power")
		&& Same(BuildCatName(9), "DontCare"));
	Check("build category: values by name", BuildCatFromName("power") == 3 && BuildCatFromName("Combat") == 5
		&& BuildCatFromName("Other") == 0);

	Check("abilities", AbilityFromName("c4") == 14 && AbilityFromName("CRUSHER") == 17 && AbilityFromName("faster") == 0
		&& AbilityFromName("Flying") == -1);

	// The country bits: 1 << the index in HouseTypeClass::Array.
	HouseTypeClass * const alpha = GameNew<HouseTypeClass>("W15RHA");
	HouseTypeClass * const bravo = GameNew<HouseTypeClass>("W15RHB");
	int const a = HouseTypeClass::Array.FindItemIndex(alpha);
	int const b = HouseTypeClass::Array.FindItemIndex(bravo);
	Check("house bits", a >= 0 && b >= 0 && HouseTypeBit("w15rha") == 1u << (a & 31) && HouseTypeBit("W15RHB") == 1u << (b & 31)
		&& HouseTypeBit("nobody") == 0);

	// Superweapon types by ID.
	SuperWeaponTypeClass * const nuke = GameNew<SuperWeaponTypeClass>("W15RSW");
	int const nukeIndex = SuperWeaponTypeClass::Array.FindItemIndex(nuke);
	Check("superweapon: found", nukeIndex >= 0 && SuperWeaponTypeClass::FindIndex("w15rsw") == nukeIndex);
	Check("superweapon: unknown and null", SuperWeaponTypeClass::FindIndex("nothing") == -1
		&& SuperWeaponTypeClass::FindIndex(nullptr) == -1);
}

void TestReaders()
{
	CCINIClass ini;

	// Categories: the default's short name is the default text.
	Check("category: the default's name", ini.ReadCategory("S", "Category", 3) == 3);
	ini.WriteString("S", "Category", "Air Transport");
	Check("category: long name", ini.ReadCategory("S", "Category", 3) == 10);
	ini.WriteString("S", "Category", "Tank");
	Check("category: unknown is -1", ini.ReadCategory("S", "Category", 3) == -1);
	Check("category: a default outside reads <none>", ini.ReadCategory("S", "NoCategory", 20) == -1);
	ini.WriteString("S", "Cat", "kept");
	Check("category write: 0 writes nothing", !ini.WriteCategory("S", "Cat", 0) && Value(ini, "S", "Cat") == "kept");
	Check("category write", ini.WriteCategory("S", "Cat", 4) && Value(ini, "S", "Cat") == "AFV");

	// Superweapon types.
	int const nukeIndex = SuperWeaponTypeClass::FindIndex("W15RSW");
	Check("sw: the default type's ID", ini.ReadSWType("S", "SW", nukeIndex) == nukeIndex);
	Check("sw: -1 gives an empty text", ini.ReadSWType("S", "SW", -1) == -1);
	ini.WriteString("S", "SW", "W15RSW");
	Check("sw: named", ini.ReadSWType("S", "SW", -1) == nukeIndex);

	// Build categories.
	Check("buildcat: the default's name", ini.ReadBuildCat("S", "BuildCat", 4) == 4);
	Check("buildcat: an unknown default reads DontCare", ini.ReadBuildCat("S", "BuildCat", 9) == 0);
	ini.WriteString("S", "BuildCat", "combat");
	Check("buildcat: named", ini.ReadBuildCat("S", "BuildCat", 4) == 5);
	ini.WriteBuildCat("S", "BuildCat", 3);
	Check("buildcat write", Value(ini, "S", "BuildCat") == "Power");

	// Countries as bits.
	int const a = HouseTypeClass::FindIndexOfName("W15RHA");
	int const b = HouseTypeClass::FindIndexOfName("W15RHB");
	ini.WriteString("S", "Houses", "W15RHA,nobody,w15rhb");
	Check("houses: bits", ini.ReadHouseTypesList("S", "Houses", 0x40) == ((1u << (a & 31)) | (1u << (b & 31))));
	Check("houses: default", ini.ReadHouseTypesList("S", "NoHouses", 0x40) == 0x40);
	ini.WriteString("S", "Houses", "nobody");
	Check("houses: none known is 0", ini.ReadHouseTypesList("S", "Houses", 0x40) == 0);

	// Ground kinds.
	Check("land: the default's name", ini.ReadLandType("S", "Land", 2) == 2);
	Check("land: a default outside reads <none>", ini.ReadLandType("S", "Land", 12) == -1);
	ini.WriteString("S", "Land", "rough");
	Check("land: named", ini.ReadLandType("S", "Land", 2) == 7);
	ini.WriteLandType("S", "Land", 9);
	Check("land write", Value(ini, "S", "Land") == "Railroad");
	ini.WriteLandType("S", "Land", 40);
	Check("land write outside", Value(ini, "S", "Land") == "<none>");

	// Edges: no default text.
	Check("edge: missing gives the default", ini.ReadEdge("S", "Edge", 7) == 7);
	ini.WriteString("S", "Edge", "west");
	Check("edge: named", ini.ReadEdge("S", "Edge", 7) == 3);
	ini.WriteString("S", "Edge", "Up");
	Check("edge: unknown is -1", ini.ReadEdge("S", "Edge", 7) == -1);

	// Movement kinds.
	Check("speed: the default's name", ini.ReadSpeedType("S", "Speed", 1) == 1);
	Check("speed: a default outside reads <none>, -1", ini.ReadSpeedType("S", "Speed", 99) == -1);
	ini.WriteString("S", "Speed", "hover");
	Check("speed: named", ini.ReadSpeedType("S", "Speed", 1) == 3);
	ini.WriteSpeedType("S", "Speed", 5);
	Check("speed write", Value(ini, "S", "Speed") == "Float");

	// Layers.
	Check("layer: the default's name", ini.ReadLayer("S", "Layer", 2) == 2);
	ini.WriteString("S", "Layer", "TOP");
	Check("layer: named", ini.ReadLayer("S", "Layer", 2) == 4);
	ini.WriteLayer("S", "Layer", 0);
	Check("layer write", Value(ini, "S", "Layer") == "Underground");
	ini.WriteLayer("S", "Layer", 5);
	Check("layer write outside", Value(ini, "S", "Layer") == "<none>");

	// Abilities.
	AbilitiesStruct defaults{};
	defaults.Flags[5] = true;
	AbilitiesStruct result{};
	ini.WriteString("S", "Abilities", "faster,c4,bogus,crusher");
	Check("abilities: answers the result", ini.ReadAbilities(&result, "S", "Abilities", &defaults) == &result);
	int set = 0;
	for (bool const flag : result.Flags) {
		set += flag ? 1 : 0;
	}
	Check("abilities: three set", set == 3 && result.Flags[0] && result.Flags[14] && result.Flags[17] && !result.Flags[5]);
	ini.ReadAbilities(&result, "S", "NoAbilities", &defaults);
	Check("abilities: a copy of the defaults", result.Flags[5] && !result.Flags[0] && !result.Flags[14]);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestTables();
	TestReaders();
	if (failures == 0) {
		std::printf("w15r_nametables: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
