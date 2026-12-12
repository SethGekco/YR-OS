// VERIFIES 0x4AD7E0
// VERIFIES 0x4AEBD0
// VERIFIES 0x4AEBE0
//
// Wave 23b, lower range: the map into a scenario file
// (DisplayClass::WriteToINI 0x4AD7E0), and two empty slots of the map
// layers (Draw 0x4AEBD0: nothing; DraggingInProgress 0x4AEBE0: false). Expected values by hand from the
// disassembly, except the [IsoMapPack5] bytes: they are compared with what
// MapClass::Write_IsoMapPack5 (0x56B3F0, verified in
// tests/w17a_isomappack_test.cpp) writes into a pipe of its own, and read
// back through Read_IsoMapPack5.
//
// The map is the full 512 x 512 layout with a few real cells (as in
// w17a_isomappack); the tags and their types are made with the loading
// constructors (no arrays); the scenario is a real ScenarioClass; the
// alternate surface is a BSurface (its block is the scratch) or an
// XSurface (no bytes).
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "runtime/bufferpipe.h"
#include "runtime/bufferstraw.h"
#include "scenario/scenarioclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct World
{
	World()
		: Pointers(0x40000, nullptr)
	{
		MapClass::Instance.Cells.Items = Pointers.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Pointers.size());
	}

	~World()
	{
		for (CellClass * cell : Made) {
			delete cell;
		}
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	CellClass * Put(int x, int y)
	{
		auto * const cell = new CellClass;
		cell->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		Pointers[static_cast<std::size_t>(y * 512 + x)] = cell;
		Made.push_back(cell);
		return cell;
	}

	std::vector<CellClass *> Pointers;
	std::vector<CellClass *> Made;
};

std::string Read(CCINIClass & ini, char const * section, char const * key)
{
	char buffer[128] = {};
	ini.ReadString(section, key, "<none>", buffer, sizeof(buffer));
	return buffer;
}

void TestWrite()
{
	World world;
	DisplayClass & map = DisplayClass::Instance;
	map.MapRect = RectangleStruct{0, 0, 10, 10};
	map.VisibleRect = RectangleStruct{1, 2, 8, 6};

	ScenarioClass * const scenario = new ScenarioClass();
	ScenarioClass::Instance = scenario;
	scenario->Theater = 2; // URBAN
	for (CellStruct & waypoint : scenario->Waypoints) {
		waypoint = UndefinedWaypointCell;
	}
	scenario->Waypoints[3] = CellStruct{7, 9};

	// Tagged cells: (3, 4) and (511, 2) with types; (5, 5) a tag with no
	// type (passed over); (6, 6) no tag. Two cells with tiles for the pack.
	// Never destroyed: their destructors announce the death to the rules
	// and the arrays, which are not set up here.
	auto * const typeA = new TagTypeClass;
	std::strcpy(typeA->ID, "TagA");
	auto * const typeB = new TagTypeClass;
	std::strcpy(typeB->ID, "TagB");
	auto * const tagA = new TagClass;
	tagA->Type = typeA;
	auto * const tagB = new TagClass;
	tagB->Type = typeB;
	auto * const untyped = new TagClass;
	world.Put(3, 4)->AttachedTag = tagA;
	world.Put(511, 2)->AttachedTag = tagB;
	world.Put(5, 5)->AttachedTag = untyped;
	world.Put(6, 6)->IsoTileTypeIndex = 4;
	world.Put(8, 5)->IsoTileTypeIndex = 9; // both inside the diamond (X + Y above 10)

	// What was there before: emptied.
	CCINIClass ini;
	ini.WriteString("Map", "Old", "1");
	ini.WriteString("CellTags", "77", "Gone");
	ini.WriteString("IsoMapPack", "1", "x");
	ini.WriteString("IsoMapPack2", "1", "x");
	ini.WriteString("IsoMapPack3", "1", "x");
	ini.WriteString("IsoMapPack4", "1", "x");
	ini.WriteString("IsoMapPack5", "9", "x");
	ini.WriteString("Waypoints", "0", "5");

	BSurface alternate(64, 32); // 64 x 32 x 2 = 4,096 bytes
	Surface * const saved = DSurface::Alternate;
	DSurface::Alternate = &alternate;
	map.WriteToINI(ini);

	Check("map: the old key gone", Read(ini, "Map", "Old") == "<none>");
	Check("map: the theater by name", Read(ini, "Map", "Theater") == "URBAN");
	Check("map: Size", Read(ini, "Map", "Size") == "0,0,10,10");
	Check("map: LocalSize", Read(ini, "Map", "LocalSize") == "1,2,8,6");
	Check("map: three keys", ini.GetKeyCount("Map") == 3);
	Check("waypoints: written over", Read(ini, "Waypoints", "3") == "9007" && Read(ini, "Waypoints", "0") == "<none>");
	Check("cell tags: y * 1000 + x", Read(ini, "CellTags", "4003") == "TagA" && Read(ini, "CellTags", "2511") == "TagB");
	Check("cell tags: two, the old one gone", ini.GetKeyCount("CellTags") == 2 && Read(ini, "CellTags", "77") == "<none>");
	Check("packs: the old ones emptied", ini.GetKeyCount("IsoMapPack") == 0 && ini.GetKeyCount("IsoMapPack2") == 0
		&& ini.GetKeyCount("IsoMapPack3") == 0 && ini.GetKeyCount("IsoMapPack4") == 0
		&& Read(ini, "IsoMapPack5", "9") == "<none>");
	Check("surface: the locks undone", alternate.LockLevel == 0);

	// The pack: the bytes a pipe of its own takes, uuencoded.
	std::vector<unsigned char> expected(4096, 0);
	int expectedLength;
	{
		BufferPipe pipe(expected.data(), static_cast<int>(expected.size()));
		expectedLength = MapClass::Instance.Write_IsoMapPack5(&pipe);
	}
	std::vector<unsigned char> got(4096, 0xEE);
	int const length = ini.ReadUUBlock("IsoMapPack5", got.data(), static_cast<int>(got.size()));
	Check("pack: written", expectedLength > 0 && length == expectedLength
		&& std::memcmp(got.data(), expected.data(), static_cast<std::size_t>(length)) == 0);
	Check("pack: the bytes left in the surface's block", std::memcmp(alternate.Buffer.Block, expected.data(),
		static_cast<std::size_t>(expectedLength)) == 0);

	// Read back: the tiles come home.
	world.Pointers[6 * 512 + 6]->IsoTileTypeIndex = 0;
	world.Pointers[5 * 512 + 8]->IsoTileTypeIndex = 0;
	{
		BufferStraw straw(got.data(), length);
		MapClass::Instance.Read_IsoMapPack5(&straw);
	}
	Check("pack: read back", world.Pointers[6 * 512 + 6]->IsoTileTypeIndex == 4
		&& world.Pointers[5 * 512 + 8]->IsoTileTypeIndex == 9);

	// An alternate surface of no bytes (an XSurface answers 0 bytes per
	// pixel and no block): the packs are only emptied; one lock.
	CCINIClass second;
	second.WriteString("IsoMapPack5", "1", "x");
	XSurface empty(16, 16);
	DSurface::Alternate = &empty;
	map.WriteToINI(second);
	Check("no bytes: no pack", second.GetKeyCount("IsoMapPack5") == 0 && empty.LockLevel == 0);
	Check("no bytes: the rest written", Read(second, "CellTags", "4003") == "TagA"
		&& Read(second, "Map", "Theater") == "URBAN");

	DSurface::Alternate = saved;
	ScenarioClass::Instance = nullptr;
	delete scenario;
	for (CellClass * cell : world.Made) {
		cell->AttachedTag = nullptr;
	}
	map.MapRect = RectangleStruct{};
	map.VisibleRect = RectangleStruct{};
}

// The empty slots: nothing changes, false.
void TestStubs()
{
	DisplayClass & map = DisplayClass::Instance;
	map.MapRect = RectangleStruct{1, 2, 3, 4};
	map.Draw(1);
	map.Draw(0);
	Check("Draw: nothing", map.MapRect.X == 1 && map.MapRect.Height == 4);
	Check("DraggingInProgress: false", !map.DraggingInProgress());
	map.MapRect = RectangleStruct{};
}

} // namespace

int main()
{
	TestStubs();
	TestWrite();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w23l_displayini: all passed\n");
	return 0;
}
