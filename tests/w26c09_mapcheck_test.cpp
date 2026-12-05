// Wave 26 (w26c09): the check of the zone tables against the path finder
// (MapClass::CheckMapZones 0x587C50, map/mapclass.cpp), written to
// MapCheck.txt in this test's own directory (w26c09_mapcheck.d).
// VERIFIES 0x587C50
//
// The world is wave 10a's (w10a_world.h): 16 x 16 cells, MapRect.Width 4,
// one zone inside the rim, subzones of two cells across. The visible area
// is set to {3, 3, 2, 0}: the usable cells (IsWithinUsableArea, level 0)
// are then those with 10 < X + Y <= 12, 2 < X - Y < 6: (7, 4), (8, 3) and
// (8, 4). The cell iterator walks the map's diamond (X - Y within -3 .. 3)
// and meets only (7, 4) of them; the zone iterator walks the visible area
// and gives (7, 4), (8, 3), (8, 4) in that order. So the pairs are
// (7, 4) -> (8, 3) and (7, 4) -> (8, 4), each zone in turn (Normal ..
// CrusherAll, Subterannean and Fly passed over).
//
// Expected values by hand from the disassembly; the answers of the two
// callees (AreCellsInSameZone, AStarClass::AttemptPath, both verified
// elsewhere) for each pair are checked first as preconditions: in this
// world the path finder finds no way between cells of different level-0
// subzones (it has no subzone hierarchy to walk) and a way between cells
// of one subzone. Not covered: a usable cell that is not on the map (the
// zone iterator gives InvalidCell for it).
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int NoWay = 0x7FFFFFFF;
constexpr int Sentinel = -77;

CellClass & At(int x, int y)
{
	return world.At(x, y);
}

void Clear()
{
	MapClass & map = MapClass::Instance;
	// The connections go before Reset, which links subzones across them.
	map.ZoneConnections.Clear();
	world.Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			At(x, y).BridgeOwnerCell = nullptr;
		}
	}
	map.VisibleRect = RectangleStruct{3, 3, 2, 0};
	map.ZoneIterator_X = Sentinel;
	map.ZoneIterator_Y = Sentinel;
}

void Passability(int value)
{
	At(7, 4).Passability = value;
	At(8, 3).Passability = value;
	At(8, 4).Passability = value;
}

std::string ReadFile()
{
	std::string text;
	std::FILE * const file = std::fopen("MapCheck.txt", "r");
	if (file == nullptr) {
		return "(no file)";
	}
	char buffer[256];
	while (std::fgets(buffer, sizeof buffer, file) != nullptr) {
		text += buffer;
	}
	std::fclose(file);
	return text;
}

void CheckText(char const * what, std::string const & expected)
{
	std::string const got = ReadFile();
	if (got != expected) {
		std::printf("FAIL %s: MapCheck.txt is\n%s-- expected\n%s--\n", what, got.c_str(), expected.c_str());
		++failures;
	}
}

std::string Line(int toX, int toY, char const * kind, char const * zone)
{
	char buffer[128];
	std::snprintf(buffer, sizeof buffer, "Failure: (7,4)->(%d,%d) ; (%s) ; MZONE %s\n", toX, toY, kind, zone);
	return buffer;
}

bool Same(int toX, int toY, int zone, bool fromBridge, bool toBridge)
{
	CellStruct const from{7, 4};
	CellStruct const to{static_cast<short>(toX), static_cast<short>(toY)};
	return MapClass::Instance.AreCellsInSameZone(&from, &to, zone, fromBridge, toBridge, false);
}

int Path(int toX, int toY, int zone, bool fromBridge, bool toBridge)
{
	CellStruct from{7, 4};
	CellStruct to{static_cast<short>(toX), static_cast<short>(toY)};
	return AStarClass::Instance.AttemptPath(&from, &to, nullptr, fromBridge, toBridge, static_cast<MovementZone>(zone));
}

bool IteratorUntouched()
{
	return MapClass::Instance.ZoneIterator_X == Sentinel && MapClass::Instance.ZoneIterator_Y == Sentinel;
}

// The zones whose MovementAdjustArray entry for Passability 5 is 1, but
// Fly: AmphibiousDestroyer, Infantry, InfantryDestroyer.
char const * const GroundZones[3] = {"AmphibiousDestroyer", "Infantry", "InfantryDestroyer"};

void TestGround()
{
	MapClass & map = MapClass::Instance;

	// Both pairs in one zone, in different subzones: no way.
	Clear();
	Passability(5);
	for (int zone : {3, 7, 8}) {
		Check("precondition: one zone", Same(8, 3, zone, false, false) && Same(8, 4, zone, false, false));
		Check("precondition: no way", Path(8, 3, zone, false, false) == NoWay && Path(8, 4, zone, false, false) == NoWay);
	}
	std::string expected;
	for (char const * zone : GroundZones) {
		expected += Line(8, 3, "ground->ground", zone);
		expected += Line(8, 4, "ground->ground", zone);
	}
	Check("ground: a failure found", !map.CheckMapZones());
	CheckText("ground", expected);

	// (8, 4) in the subzones of (7, 4) at every level: a way, no line.
	Clear();
	Passability(5);
	for (int level = 0; level < 3; ++level) {
		world.SubEntry(8, 4).word_0[level] = world.SubEntry(7, 4).word_0[level];
	}
	Check("precondition: a way to (8, 4)", Path(8, 4, 3, false, false) != NoWay && Path(8, 4, 7, false, false) != NoWay
		&& Path(8, 4, 8, false, false) != NoWay);
	expected.clear();
	for (char const * zone : GroundZones) {
		expected += Line(8, 3, "ground->ground", zone);
	}
	Check("a way: a failure found", !map.CheckMapZones());
	CheckText("a way", expected);

	// (8, 3) in the rim's zone: the tables part it from (7, 4), no line.
	Clear();
	Passability(5);
	world.Entry(8, 3).ZoneArrayIndex = world.Entry(0, 0).ZoneArrayIndex;
	Check("precondition: other zones", !Same(8, 3, 3, false, false) && !Same(8, 3, 7, false, false)
		&& !Same(8, 3, 8, false, false));
	expected.clear();
	for (char const * zone : GroundZones) {
		expected += Line(8, 4, "ground->ground", zone);
	}
	Check("other zones: a failure found", !map.CheckMapZones());
	CheckText("other zones", expected);

	// Both: nothing written, true.
	world.SubEntry(8, 4).word_0[0] = world.SubEntry(7, 4).word_0[0];
	world.SubEntry(8, 4).word_0[1] = world.SubEntry(7, 4).word_0[1];
	world.SubEntry(8, 4).word_0[2] = world.SubEntry(7, 4).word_0[2];
	Check("no failure: true", map.CheckMapZones());
	CheckText("no failure", "");

	// Ground for every zone but Subterannean and Fly (Passability 0) and
	// for none of the water ones: nine zones, in their order.
	Clear();
	Passability(0);
	world.Entry(8, 3).ZoneArrayIndex = world.Entry(0, 0).ZoneArrayIndex;
	Check("precondition: Normal parts (8, 3)", !Same(8, 3, 0, false, false));
	expected.clear();
	for (char const * zone : {"Normal", "Crusher", "Destroyer", "AmphibiousDestroyer", "AmphibiousCrusher", "Amphibious",
			 "Infantry", "InfantryDestroyer", "CrusherAll"}) {
		expected += Line(8, 4, "ground->ground", zone);
	}
	Check("Passability 0: a failure found", !map.CheckMapZones());
	CheckText("Passability 0", expected);

	// The other cell's Passability decides too: (8, 4) at 1 is ground for
	// Crusher, Destroyer, AmphibiousDestroyer, AmphibiousCrusher,
	// InfantryDestroyer and CrusherAll only.
	At(8, 4).Passability = 1;
	expected.clear();
	for (char const * zone : {"Crusher", "Destroyer", "AmphibiousDestroyer", "AmphibiousCrusher", "InfantryDestroyer",
			 "CrusherAll"}) {
		expected += Line(8, 4, "ground->ground", zone);
	}
	Check("Passability 1: a failure found", !map.CheckMapZones());
	CheckText("Passability 1", expected);

	// Water (Passability 4): AmphibiousDestroyer, AmphibiousCrusher,
	// Amphibious, Water and WaterBeach (Fly passed over).
	Clear();
	Passability(4);
	for (int zone : {3, 4, 5, 10, 11}) {
		Check("precondition: water, one zone, no way", Same(8, 3, zone, false, false) && Path(8, 3, zone, false, false) == NoWay
			&& Same(8, 4, zone, false, false) && Path(8, 4, zone, false, false) == NoWay);
	}
	expected.clear();
	for (char const * zone : {"AmphibiousDestroyer", "AmphibiousCrusher", "Amphibious", "Water", "WaterBeach"}) {
		expected += Line(8, 3, "ground->ground", zone);
		expected += Line(8, 4, "ground->ground", zone);
	}
	Check("water: a failure found", !map.CheckMapZones());
	CheckText("water", expected);

	// Passability 6: ground only for Subterannean and Fly, which are passed
	// over; no zone is walked at all (the zone iterator is never reset).
	Clear();
	Passability(6);
	Check("Passability 6: true", map.CheckMapZones());
	CheckText("Passability 6", "");
	Check("Passability 6: the zone iterator untouched", IteratorUntouched());
}

// Which cells count as bridges: seen through the zone iterator, reset
// only for a zone the cell is ground or a bridge for (Passability 6 is
// ground for none of them).
void TestBridgeCell()
{
	MapClass & map = MapClass::Instance;
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	unsigned const across = static_cast<unsigned>(CellFlag::BridgeDir);
	struct Case
	{
		char const * What;
		unsigned Flags;
		int OwnerX; // -1: no owner cell
		int OwnerY;
		bool Bridge;
	};
	Case const cases[] = {
		{"a bridge head, no owner", head, -1, -1, true},
		{"its owner two cells on along X", head, 9, 4, false},
		{"its owner three cells on along X", head, 10, 4, true},
		{"its owner two cells back along X", head, 5, 4, true},
		{"its owner two cells on along Y", head, 7, 6, true},
		{"0x800, its owner two cells on along Y", head | across, 7, 6, false},
		{"0x800, its owner two cells on along X", head | across, 9, 4, true},
		{"0x800 without the head", across, -1, -1, false},
		{"nothing", 0, -1, -1, false},
	};
	for (Case const & c : cases) {
		Clear();
		Passability(6);
		At(7, 4).Flags = c.Flags;
		At(7, 4).BridgeOwnerCell = c.OwnerX < 0 ? nullptr : &At(c.OwnerX, c.OwnerY);
		bool const passed = map.CheckMapZones();
		bool const walked = !IteratorUntouched();
		if (!passed || walked != c.Bridge) {
			std::printf("FAIL bridge cell, %s: result %d, zones walked %d\n", c.What, passed, walked);
			++failures;
		}
		CheckText(c.What, "");
	}
}

// All four kinds of line: (7, 4) and (8, 3) both bridge heads of one
// zone connection from (8, 3) to (8, 6) (unknown_bool_08 set: its From
// end counts), (8, 4) in the rim's zone. Every zone is walked (bridges);
// with Passability 5 the three ground zones give all four lines, ground
// to ground, bridge to bridge, ground to bridge, bridge to ground, the
// others bridge to bridge only.
void TestBridges()
{
	MapClass & map = MapClass::Instance;
	Clear();
	Passability(5);
	world.Entry(8, 4).ZoneArrayIndex = world.Entry(0, 0).ZoneArrayIndex;
	map.ZoneConnections.AddItem(ZoneConnectionClass(CellStruct{8, 3}, CellStruct{8, 6}, true, nullptr));
	At(7, 4).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	At(8, 3).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	for (int zone : {0, 1, 2, 3, 4, 5, 7, 8, 10, 11, 12}) {
		Check("precondition: bridge to bridge, one zone, no way", Same(8, 3, zone, true, true)
			&& Path(8, 3, zone, true, true) == NoWay);
	}
	for (int zone : {3, 7, 8}) {
		Check("precondition: one zone, no way", Same(8, 3, zone, false, false) && Path(8, 3, zone, false, false) == NoWay
			&& Same(8, 3, zone, false, true) && Path(8, 3, zone, false, true) == NoWay && Same(8, 3, zone, true, false)
			&& Path(8, 3, zone, true, false) == NoWay);
		Check("precondition: (8, 4) apart", !Same(8, 4, zone, false, false) && !Same(8, 4, zone, true, false));
	}
	std::string expected;
	for (char const * zone : {"Normal", "Crusher", "Destroyer", "AmphibiousDestroyer", "AmphibiousCrusher", "Amphibious",
			 "Infantry", "InfantryDestroyer", "Water", "WaterBeach", "CrusherAll"}) {
		std::string const name = zone;
		bool const ground = name == "AmphibiousDestroyer" || name == "Infantry" || name == "InfantryDestroyer";
		if (ground) {
			expected += Line(8, 3, "ground->ground", zone);
		}
		expected += Line(8, 3, "bridge->bridge", zone);
		if (ground) {
			expected += Line(8, 3, "ground->bridge", zone);
			expected += Line(8, 3, "bridge->ground", zone);
		}
	}
	Check("bridges: a failure found", !map.CheckMapZones());
	CheckText("bridges", expected);
	Clear();
}

// FIX MapCheckFileNull: the file cannot be made (a directory of its name
// stands there); the check runs all the same and writes nothing.
void TestFileNull()
{
	if constexpr (Fixes::Enabled) {
		MapClass & map = MapClass::Instance;
		Clear();
		Passability(5);
		std::remove("MapCheck.txt");
		mkdir("MapCheck.txt", 0755);
		Check("no file: a failure found all the same", !map.CheckMapZones());
		rmdir("MapCheck.txt");
	}
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	MapClass & map = MapClass::Instance;
	RectangleStruct const oldVisible = map.VisibleRect;
	AStarClass::Instance.SetMapDimensions(map.MapRect);
	AStarClass::Instance.AllocateLevelTables();
	mkdir("w26c09_mapcheck.d", 0755);
	if (chdir("w26c09_mapcheck.d") != 0) {
		std::printf("FAIL cannot enter w26c09_mapcheck.d\n");
		return 1;
	}

	TestGround();
	TestBridgeCell();
	TestBridges();
	TestFileNull();

	std::remove("MapCheck.txt");
	if (chdir("..") == 0) {
		rmdir("w26c09_mapcheck.d");
	}
	map.VisibleRect = oldVisible;
	world.Reset();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c09_mapcheck: all passed\n");
	return 0;
}
