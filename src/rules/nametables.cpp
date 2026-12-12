#include "rules/nametables.h"

#include "ground/groundtype.h"
#include "housetype/housetypeclass.h"
#include "platform/stricmp.h"

namespace {

// "<none>" (0x817474).
char const NoneText[] = "<none>"; // 0x817474

} // namespace

char const * const NameTables::Edges[5] = {"North", "East", "South", "West", "Air"}; // 0x7E1B60

char const * const NameTables::SpeedTypes[8] = { // 0x81DA58
	"Foot", "Track", "Wheel", "Hover", "Winged", "Float", "Amphibious", "FloatBeach",
};

char const * const NameTables::Layers[5] = {"Underground", "Surface", "Ground", "Air", "Top"}; // 0x81DA78

NameTables::CategoryPair const NameTables::Categories[11] = { // 0x81B7C8
	{"Soldier", "Soldier"},
	{"Civilian", "Civilian"},
	{"VIP/Agent", "VIP"},
	{"Recon Vehicle", "Recon"},
	{"Armored Fighting Vehicle", "AFV"},
	{"Infantry Fighting Vehicle", "IFV"},
	{"Indirect Fire Support", "LRFS"},
	{"Misc. Support Vehicle", "Support"},
	{"Transport Vehicle", "Transport"},
	{"Air Combat Support", "AirPower"},
	{"Air Transport", "AirLift"},
};

NameTables::BuildCatPair const NameTables::BuildCats[6] = { // 0x819288
	{"DontCare", 0}, {"Tech", 1}, {"Power", 3}, {"Resource", 2}, {"Infrastructure", 4}, {"Combat", 5},
};

char const * const NameTables::Abilities[18] = { // 0x8463B8
	"FASTER", "STRONGER", "FIREPOWER", "SCATTER", "ROF", "SIGHT", "CLOAK", "TIBERIUM_PROOF", "VEIN_PROOF",
	"SELF_HEAL", "EXPLODES", "RADAR_INVISIBLE", "SENSORS", "FEARLESS", "C4", "TIBERIUM_HEAL", "GUARD_AREA",
	"CRUSHER",
};

// gamemd 0x48DBC0 NameTables::EdgeName(int) (?)
char const * NameTables::EdgeName(int index)
{
	if (static_cast<unsigned>(index) < 5u) {
		return Edges[index]; // 0x7E1B60
	}
	return "None"; // 0x817F64
}

// gamemd 0x48DB80 NameTables::EdgeFromName(char const *) (?)
int NameTables::EdgeFromName(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < 5; ++i) { // to 0x7E1B74
			if (Platform_Stricmp(name, Edges[i]) == 0) { // 0x7C8D20
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x48DEB0 NameTables::HouseTypeBit(char const *) (?)
unsigned NameTables::HouseTypeBit(char const * name)
{
	int const index = HouseTypeClass::FindIndexOfName(name); // 0x5117D0
	if (index != -1) {
		return 1u << (index & 0x1F); // shl by cl
	}
	return 0;
}

// gamemd 0x48DFD0 NameTables::LandTypeName(int) (?)
char const * NameTables::LandTypeName(int index)
{
	if (static_cast<unsigned>(index) < 12u) {
		return GroundType::LandNames[index]; // 0x81DA28
	}
	return NoneText;
}

// gamemd 0x48DFF0 NameTables::SpeedTypeFromName(char const *) (?)
int NameTables::SpeedTypeFromName(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < 8; ++i) { // to 0x81DA78
			if (Platform_Stricmp(name, SpeedTypes[i]) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x48E030 NameTables::SpeedTypeName(int) (?)
char const * NameTables::SpeedTypeName(int index)
{
	if (static_cast<unsigned>(index) < 8u) {
		return SpeedTypes[index];
	}
	return NoneText;
}

// gamemd 0x48E050 NameTables::LayerFromName(char const *) (?)
int NameTables::LayerFromName(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < 5; ++i) { // to 0x81DA8C
			if (Platform_Stricmp(name, Layers[i]) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x48E090 NameTables::LayerName(int) (?)
char const * NameTables::LayerName(int index)
{
	if (static_cast<unsigned>(index) < 5u) {
		return Layers[index];
	}
	return NoneText;
}

// gamemd 0x473940 NameTables::CategoryLongName(int) (?)
char const * NameTables::CategoryLongName(int index)
{
	if (static_cast<unsigned>(index) < 11u) {
		return Categories[index].Long; // 0x81B7C8 + 8 * index
	}
	return NoneText;
}

// gamemd 0x473960 NameTables::CategoryName(int) (?)
char const * NameTables::CategoryName(int index)
{
	if (static_cast<unsigned>(index) < 11u) {
		return Categories[index].Short; // 0x81B7CC + 8 * index
	}
	return NoneText;
}

// gamemd 0x473980 NameTables::CategoryFromName(char const *) (?)
int NameTables::CategoryFromName(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < 11; ++i) { // to 0x81B820
			if (Platform_Stricmp(Categories[i].Short, name) == 0 || Platform_Stricmp(Categories[i].Long, name) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x45DD20 NameTables::BuildCatName(int) (?)
char const * NameTables::BuildCatName(int value)
{
	for (int i = 0; i < 6; ++i) { // the values at 0x81928C, to 0x8192BC
		if (BuildCats[i].Value == value) {
			return BuildCats[i].Name;
		}
	}
	return BuildCats[0].Name;
}

// gamemd 0x45DD50 NameTables::BuildCatFromName(char const *) (?)
int NameTables::BuildCatFromName(char const * name)
{
	for (int i = 0; i < 6; ++i) { // to 0x8192B8
		if (Platform_Stricmp(BuildCats[i].Name, name) == 0) {
			return BuildCats[i].Value;
		}
	}
	return 0;
}

// gamemd 0x74FEF0 NameTables::AbilityFromName(char const *) (?)
int NameTables::AbilityFromName(char const * name)
{
	for (int i = 0; i < 18; ++i) { // to 0x846400
		if (Platform_Stricmp(Abilities[i], name) == 0) {
			return i;
		}
	}
	return -1;
}
