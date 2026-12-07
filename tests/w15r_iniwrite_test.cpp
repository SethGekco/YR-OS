// The INI writers of game-type names and lists and the readers that pair
// with them (wave 15a, rules agent). Expected values by hand from the
// pseudocode and the disassembly (the strings from the executable's data:
// "," at 0x817F70, "%d" at 0x817F6C, "%d,%d,%d" at 0x8189B0, "<none>" at
// 0x817474, the edge names through the table at 0x7E1B60).
// VERIFIES 0x474B20
// VERIFIES 0x474FA0
// VERIFIES 0x4752E0
// VERIFIES 0x475820
// VERIFIES 0x4758C0
// VERIFIES 0x4758F0
// VERIFIES 0x475950
// VERIFIES 0x4759D0
// VERIFIES 0x475F30
// VERIFIES 0x4766F0
// VERIFIES 0x476EB0
// VERIFIES 0x477440
// VERIFIES 0x477510
// VERIFIES 0x679F40
// VERIFIES 0x475030
// VERIFIES 0x475460
// VERIFIES 0x476F70
// VERIFIES 0x476420
// VERIFIES 0x4764F0
// VERIFIES 0x478790
// VERIFIES 0x477F40
// VERIFIES 0x4787E0
#include "abstract/abstractclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/initypelist.h"
#include "movie/movie.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "target/targetclass.h"
#include "target/targetindex.h"
#include "theme/themeclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstdlib>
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

// The value under the key ("" when there is none).
std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[600];
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestNames()
{
	CCINIClass ini;

	// Colour schemes: the scheme's ID; outside the array the executable
	// reads past it, FIX IniWriteColorBound writes the empty text, which
	// removes the key.
	ColorScheme * const scheme = new ColorScheme();
	scheme->ID = static_cast<char *>(std::malloc(8));
	std::strcpy(scheme->ID, "W15RCS");
	int const schemeIndex = ColorScheme::Array.FindItemIndex(scheme);
	ini.WriteColorString("S", "Color", schemeIndex);
	Check("colour: the scheme's ID", Value(ini, "S", "Color") == "W15RCS");
	if constexpr (Fixes::Enabled) {
		ini.WriteColorString("S", "Color", ColorScheme::Array.Count);
		Check("colour: out of range removes the key (fixed)", !ini.Exists("S", "Color"));
	}
	delete scheme;

	// Announcements: an empty value gives the default, any other the
	// lookup's answer (-1 for an unknown name).
	int const voxes = VoxClass::Array.Count;
	VoxClass * const vox = new VoxClass("W15RVOX");
	ini.WriteString("S", "Vox", "w15rvox");
	Check("vox: found (any case)", ini.ReadVoxName("S", "Vox", 77) == voxes);
	ini.WriteString("S", "Vox", "nothing");
	Check("vox: unknown name is -1", ini.ReadVoxName("S", "Vox", 77) == -1);
	Check("vox: missing key is the default", ini.ReadVoxName("S", "NoVox", 77) == 77);
	delete vox;

	// Movies: the name, "<none>" for an index the array does not hold
	// (unsigned, so -1 too).
	int const movies = MovieInfo::Array.Count;
	MovieInfo::Array.AddItem("W15RMOV");
	ini.WriteMovie("S", "Movie", static_cast<unsigned>(movies));
	Check("movie: the name", Value(ini, "S", "Movie") == "W15RMOV");
	ini.WriteMovie("S", "Movie", static_cast<unsigned>(movies + 1));
	Check("movie: past the end is <none>", Value(ini, "S", "Movie") == "<none>");
	ini.WriteMovie("S", "Movie", static_cast<unsigned>(-1));
	Check("movie: -1 is <none>", Value(ini, "S", "Movie") == "<none>");
	MovieInfo::Array.RemoveItem(movies);

	// Theaters: the ID; outside the six the executable reads past the
	// table, FIX IniWriteTheaterBound writes the empty text (key removed).
	ini.WriteTheater("S", "Theater", 0);
	Check("theater: TEMPERATE", Value(ini, "S", "Theater") == "TEMPERATE");
	ini.WriteTheater("S", "Theater", 1);
	Check("theater: SNOW", Value(ini, "S", "Theater") == "SNOW");
	if constexpr (Fixes::Enabled) {
		ini.WriteTheater("S", "Theater", 6);
		Check("theater: out of range removes the key (fixed)", !ini.Exists("S", "Theater"));
	}

	// Themes: two themes in the player's list.
	static ThemeControl themes[2] = {};
	std::strcpy(themes[0].ID, "W15RTA");
	std::strcpy(themes[1].ID, "W15RTB");
	ThemeControl * items[2] = {&themes[0], &themes[1]};
	ThemeControl ** const savedItems = ThemeClass::Instance.Themes_Items;
	int const savedCount = ThemeClass::Instance.Themes_Count;
	ThemeClass::Instance.Themes_Items = items;
	ThemeClass::Instance.Themes_Count = 2;
	ini.WriteTheme("S", "Theme", 1);
	Check("theme: written", Value(ini, "S", "Theme") == "W15RTB");
	Check("theme: read back", ini.ReadTheme("S", "Theme", 9) == 1);
	ini.WriteString("S", "Theme", "nothing");
	Check("theme: unknown is -1", ini.ReadTheme("S", "Theme", 9) == -1);
	Check("theme: missing is the default", ini.ReadTheme("S", "NoTheme", 9) == 9);
	ThemeClass::Instance.Themes_Items = savedItems;
	ThemeClass::Instance.Themes_Count = savedCount;

	// Edges: the five names; the sixth entry is null and removes the key.
	char const * const edges[5] = {"North", "East", "South", "West", "Air"};
	for (int i = 0; i < 5; ++i) {
		ini.WriteEdge("S", "Edge", i);
		Check("edge: name", Value(ini, "S", "Edge") == edges[i]);
	}
	ini.WriteEdge("S", "Edge", 5);
	Check("edge: the null entry removes the key", !ini.Exists("S", "Edge"));

	// Abstract type names.
	ini.WriteRTTIName("S", "Kind", AbstractType::Unit);
	Check("rtti: Unit", Value(ini, "S", "Kind") == "Unit");
	ini.WriteRTTIName("S", "Kind", AbstractType::Building);
	Check("rtti: Building", Value(ini, "S", "Kind") == "Building");
	ini.WriteRTTIName("S", "Kind", static_cast<AbstractType>(999));
	Check("rtti: unknown", Value(ini, "S", "Kind") == "Unknown");

	// Sounds: only the low byte is compared with 0xFF.
	int const vocs = VocClass::Array.Count;
	new VocClass("W15RSND");
	ini.WriteSound("S", "Sound", vocs);
	// GetName's answer: without a started audio system the sound has no
	// event class, which GetName names "Invalid Voc".
	Check("sound: GetName's answer", Value(ini, "S", "Sound") == "Invalid Voc");
	ini.WriteSound("S", "Sound", -1);
	Check("sound: -1 is <none>", Value(ini, "S", "Sound") == "<none>");
	ini.WriteSound("S", "Sound", 0x1FF);
	Check("sound: a low byte of 0xFF is <none>", Value(ini, "S", "Sound") == "<none>");
	ini.WriteSound("S", "Sound", vocs + 1);
	Check("sound: past the end is GetName's <none>", Value(ini, "S", "Sound") == "<none>");
}

void TestHouses()
{
	CCINIClass ini;
	static HouseClass a;
	static HouseClass b;
	static HouseClass c;
	a.ArrayIndex = 0;
	b.ArrayIndex = 33; // masked to bit 1
	c.ArrayIndex = 2;
	std::strcpy(a.PlainName, "Alpha");
	std::strcpy(b.PlainName, "Bravo");
	std::strcpy(c.PlainName, "Charlie");
	HouseClass * houses[3] = {&a, &b, &c};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;

	Check("houses: bits 0 and 2", ini.WriteHousesList("S", "Houses", 0x5) && Value(ini, "S", "Houses") == "Alpha,Charlie");
	Check("houses: bit 1 by the masked index", ini.WriteHousesList("S", "Houses", 0x2) && Value(ini, "S", "Houses") == "Bravo");
	ini.WriteString("S", "Houses", "kept");
	Check("houses: none set writes nothing", ini.WriteHousesList("S", "Houses", 0) && Value(ini, "S", "Houses") == "kept");
	Check("houses: no house with the bit writes nothing", ini.WriteHousesList("S", "Houses", 0x8) && Value(ini, "S", "Houses") == "kept");
	// An empty first name adds no separator before the next.
	a.PlainName[0] = '\0';
	Check("houses: empty first name", ini.WriteHousesList("S", "Houses", 0x7) && Value(ini, "S", "Houses") == "Bravo,Charlie");

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
}

void TestLists()
{
	CCINIClass ini;
	DynamicVectorClass<int> numbers;
	ini.WriteIntegerList("S", "Numbers", numbers);
	Check("integers: empty list removes the key", !ini.Exists("S", "Numbers"));
	numbers.AddItem(5);
	numbers.AddItem(-12);
	numbers.AddItem(0);
	ini.WriteIntegerList("S", "Numbers", numbers);
	Check("integers: joined", Value(ini, "S", "Numbers") == "5,-12,0");

	UnitTypeClass * const tank = GameNew<UnitTypeClass>("W15RTNK");
	UnitTypeClass * const jeep = GameNew<UnitTypeClass>("W15RJEP");
	DynamicVectorClass<UnitTypeClass *> types;
	types.AddItem(tank);
	types.AddItem(jeep);
	ini.WriteTypeList("S", "Types", types);
	Check("types: joined IDs", Value(ini, "S", "Types") == "W15RTNK,W15RJEP");

	// Three numbers: each stored only when its piece is there.
	ini.Write3Integers("S", "Slot", 4, -5, 600);
	Check("three: written", Value(ini, "S", "Slot") == "4,-5,600");
	int x = -2;
	int y = -2;
	int z = -2;
	ini.Read3Integers("S", "Slot", &x, &y, &z);
	Check("three: read", x == 4 && y == -5 && z == 600);
	ini.WriteString("S", "Two", "7,8");
	x = y = z = -2;
	ini.Read3Integers("S", "Two", &x, &y, &z);
	Check("three: a missing third is left", x == 7 && y == 8 && z == -2);
	x = y = z = -2;
	ini.Read3Integers("S", "None", &x, &y, &z);
	Check("three: no value leaves all", x == -2 && y == -2 && z == -2);

	// Coordinates: all three or the default.
	CoordStruct const fallback{1, 2, 3};
	CoordStruct where{};
	ini.WriteString("S", "Offset", "10, -20 ,30");
	Check("coords: parsed (atoi skips leading blanks)", ini.ReadCoordinates(&where, "S", "Offset", &fallback) == &where
		&& where.X == 10 && where.Y == -20 && where.Z == 30);
	ini.ReadCoordinates(&where, "S", "NoOffset", &fallback);
	Check("coords: the default", where.X == 1 && where.Y == 2 && where.Z == 3);
	if constexpr (Fixes::Enabled) {
		// The executable faults (atoi of null).
		ini.WriteString("S", "Offset", "40");
		ini.ReadCoordinates(&where, "S", "Offset", &fallback);
		Check("coords: missing pieces are 0 (fix)", where.X == 40 && where.Y == 0 && where.Z == 0);
	}

	// Exists: the section alone with a null key.
	Check("exists: section", ini.Exists("S", nullptr) && !ini.Exists("T", nullptr));
	Check("exists: key", ini.Exists("S", "Slot") && !ini.Exists("S", "Nothing") && !ini.Exists("T", "Slot"));
}

void TestTechnoTypes()
{
	CCINIClass ini;
	InfantryTypeClass * const soldier = GameNew<InfantryTypeClass>("W15RINF");
	UnitTypeClass * const truck = GameNew<UnitTypeClass>("W15RVEH");
	AircraftTypeClass * const plane = GameNew<AircraftTypeClass>("W15RAIR");
	BuildingTypeClass * const depot = GameNew<BuildingTypeClass>("W15RBLD");
	// The same name as infantry and as a vehicle: infantry is asked first.
	InfantryTypeClass * const twinInfantry = GameNew<InfantryTypeClass>("W15RTWIN");
	GameNew<UnitTypeClass>("W15RTWIN");

	ini.WriteString("S", "I", "W15RINF");
	ini.WriteString("S", "U", "W15RVEH");
	ini.WriteString("S", "A", "W15RAIR");
	ini.WriteString("S", "B", "W15RBLD");
	ini.WriteString("S", "T", "W15RTWIN");
	ini.WriteString("S", "X", "W15RNONE");
	Check("techno: infantry", ini.GetTechnoType("S", "I") == soldier);
	Check("techno: vehicle", ini.GetTechnoType("S", "U") == truck);
	Check("techno: aircraft", ini.GetTechnoType("S", "A") == plane);
	Check("techno: building", ini.GetTechnoType("S", "B") == depot);
	Check("techno: infantry first", ini.GetTechnoType("S", "T") == twinInfantry);
	Check("techno: unknown", ini.GetTechnoType("S", "X") == nullptr);
	Check("techno: missing (<none>)", ini.GetTechnoType("S", "Nothing") == nullptr);

	// The writer: the type a target names, or <none>.
	TargetIndex.Add_Index(15015, depot);
	TargetClass target(nullptr);
	target.m_ID = 15015;
	target.m_RTTI = 52;
	ini.WriteTechnoType("S", "Target", target);
	Check("target: the type's ID", Value(ini, "S", "Target") == "W15RBLD");
	TargetClass const none(nullptr);
	ini.WriteTechnoType("S", "Target", none);
	Check("target: none", Value(ini, "S", "Target") == "<none>");

	// The techno type list: TechnoTypeClass::Array's first type of each
	// name (any case), unknown names passed over, an empty piece ends it.
	DynamicVectorClass<TechnoTypeClass *> defaults(0, nullptr); // 0x478790
	defaults.AddItem(plane);
	ini.WriteString("S", "List", "w15rbld,W15RNONE,W15RTWIN,W15RAIR");
	DynamicVectorClass<TechnoTypeClass *> list;
	ini.ReadTechnoTypeList(&list, "S", "List", defaults);
	Check("techno list: three found in order", list.Count == 3 && list.Items[0] == depot
		&& list.Items[1] == twinInfantry && list.Items[2] == plane);
	Check("techno list: growth 10", list.CapacityIncrement == 10 && list.Capacity == 10);
	DynamicVectorClass<TechnoTypeClass *> fallback;
	ini.ReadTechnoTypeList(&fallback, "S", "NoList", defaults);
	Check("techno list: a copy of the defaults", fallback.Count == 1 && fallback.Items[0] == plane
		&& fallback.Items != defaults.Items && fallback.IsAllocated);
	ini.WriteString("S", "List", ",W15RINF");
	DynamicVectorClass<TechnoTypeClass *> leading;
	ini.ReadTechnoTypeList(&leading, "S", "List", defaults);
	Check("techno list: strtok skips a leading comma", leading.Count == 1 && leading.Items[0] == soldier);

	// The copy constructor and the assignment of the vector (template
	// bodies): storage of their own, the whole capacity copied.
	VectorClass<TechnoTypeClass *> copy(list); // 0x477F40
	Check("vector copy", copy.Capacity == list.Capacity && copy.Items != list.Items && copy.Items[2] == plane
		&& copy.IsAllocated);
	VectorClass<TechnoTypeClass *> assigned;
	assigned = defaults; // 0x4787E0
	Check("vector assignment", assigned.Capacity == defaults.Capacity && assigned.Items[0] == plane
		&& assigned.Items != defaults.Items);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestNames();
	TestHouses();
	TestLists();
	TestTechnoTypes();
	if (failures == 0) {
		std::printf("w15r_iniwrite: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
