// CellClass vein removal and three small lookups (wave 11b, lower range).
// VERIFIES 0x485590 (CellClass::RemoveVeins (?))
// VERIFIES 0x486E30 (CellClass::ReduceVeins (?))
// VERIFIES 0x486D90 (CellClass::GetBaseSpacerNeighbours (?))
// VERIFIES 0x422B20 (AnimTypeClass::FindIndexUnlessNone (?))
// VERIFIES 0x48ACE0 (Game::GetExplosionZAdjust (?))
//
// Expected values by hand from the disassembly. Random results are checked
// against a second generator with the same seed (as w10l_cell_test.cpp
// does for GrowVeins); the redraw rectangles are run but not pinned (the
// overlay types here have no pictures). The neighbours are those of the
// FacingType table (Unsorted::AdjacentCell: north is one row up, east one
// column right). The veinhole monster's own RemoveFrom (0x74EF10) is
// converted (w12a_veinhole_test.cpp pins it); here its effects on the cell
// and the monster's maps are checked.
#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "game/game.h"
#include "terrain/veinholemonsterclass.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

OverlayTypeClass * overlayItems[0x80];

CellClass & Neighbour(int x, int y, int facing)
{
	CellStruct const & step = Unsorted::AdjacentCell[facing];
	return world.At(x + step.X, y + step.Y);
}

int Magnitude(int n)
{
	return n < 0 ? -n : n;
}

void Veins(CellClass & cell, int frame)
{
	cell.OverlayTypeIndex = 0x7E;
	cell.OverlayData = static_cast<unsigned char>(frame);
}

void Test_RemoveVeins()
{
	world.Reset();
	World::Forget();
	CellClass & cell = world.At(5, 5);
	CellClass & north = Neighbour(5, 5, 0);
	CellClass & east = Neighbour(5, 5, 2);
	CellClass & south = Neighbour(5, 5, 4);
	CellClass & west = Neighbour(5, 5, 6);

	// This cell a centre; north a centre too (the one neighbour that
	// counts for this cell); east and south flat edges, south with a
	// centre beyond it; west an edge on a ramp.
	Veins(cell, 0x31);
	Veins(north, 0x30);
	Veins(east, 5);
	Veins(south, 7);
	Veins(world.At(5, 7), 0x30);
	Veins(west, 5);
	west.SlopeIndex = 2;
	Randomizer twin = world.Scenario.Random;
	cell.RemoveVeins();
	// This cell: north holds veins (bit 0), so the edge picture 3 * 1 plus
	// a pick. Then the neighbours in facing order: north is a centre (left
	// alone); east sees nothing with veins now (this cell's new frame is
	// below 0x30) and loses its overlay without a number; south sees the
	// centre south of it (bit 2): 3 * 4 plus a pick; west is a ramp (left
	// alone).
	int const own = Magnitude(twin.Random() % 3);
	int const southPick = Magnitude(twin.Random() % 3);
	Check("remove: this cell shows the edge picture", cell.OverlayTypeIndex == 0x7E && cell.OverlayData == 3 + own);
	Check("remove: the centre north is left alone", north.OverlayTypeIndex == 0x7E && north.OverlayData == 0x30);
	Check("remove: the edge east loses its overlay", east.OverlayTypeIndex == -1 && east.OverlayData == 5);
	Check("remove: the edge south shows its own edge", south.OverlayTypeIndex == 0x7E && south.OverlayData == 12 + southPick);
	Check("remove: the ramp west is left alone", west.OverlayTypeIndex == 0x7E && west.OverlayData == 5);
	Check("remove: two numbers drawn", world.Scenario.Random.Random() == twin.Random());
	Check("remove: the radar is told of the changed cells", World::RadarHas(5, 5)
		&& World::RadarHas(east.MapCoords.X, east.MapCoords.Y) && World::RadarHas(south.MapCoords.X, south.MapCoords.Y)
		&& !World::RadarHas(north.MapCoords.X, north.MapCoords.Y) && !World::RadarHas(west.MapCoords.X, west.MapCoords.Y));

	// Alone: the overlay goes, the frame is cleared, no number is drawn.
	world.Reset();
	World::Forget();
	Veins(cell, 0x32);
	twin = world.Scenario.Random;
	cell.RemoveVeins();
	Check("remove: alone, the overlay goes", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0);
	Check("remove: alone, no number", world.Scenario.Random.Random() == twin.Random());
	Check("remove: alone, the radar is told", World::RadarCount() == 1 && World::RadarHas(5, 5));

	// A ramp loses its overlay even with veins next to it (no number for
	// it either).
	world.Reset();
	World::Forget();
	Veins(cell, 0x35);
	cell.SlopeIndex = 3;
	Veins(north, 0x30);
	twin = world.Scenario.Random;
	cell.RemoveVeins();
	Check("remove: a ramp loses its overlay", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0
		&& north.OverlayData == 0x30);
	Check("remove: a ramp draws no number", world.Scenario.Random.Random() == twin.Random());
	world.Reset();
}

void Test_ReduceVeins()
{
	world.Reset();
	World::Forget();
	CellClass & cell = world.At(5, 5);
	LentArray<VeinholeMonsterClass *> none(VeinholeMonsterClass::Array, nullptr, 0);

	// No monster: the veins go (RemoveVeins on the map's cell).
	Veins(cell, 0x30);
	Check("reduce: answers 0", cell.ReduceVeins() == 0);
	Check("reduce: no monster, the veins go", cell.OverlayTypeIndex == -1 && World::RadarHas(5, 5));

	// A monster whose vein area takes in the cell gives the cell up
	// instead (RemoveFrom): the veins go by its hand, its count drops and
	// the cell, left without an overlay, leaves both maps.
	world.Reset();
	World::Forget();
	Veins(cell, 0x30);
	std::size_t const at = static_cast<std::size_t>(ToSurfaceIndex(cell.MapCoords));
	std::vector<unsigned char> area(static_cast<std::size_t>(SurfaceDataCount()), 0);
	std::vector<unsigned char> shared(static_cast<std::size_t>(SurfaceDataCount()), 0);
	area[at] = 1;
	shared[at] = 1;
	unsigned char * const savedShared = VeinholeMonsterClass::SharedVeinMap;
	VeinholeMonsterClass::SharedVeinMap = shared.data();
	VeinholeMonsterClass monster;
	monster.CellIndexesWithVeins = area.data();
	monster.VeinCount = 5;
	VeinholeMonsterClass * monsters[1] = {&monster};
	{
		LentArray<VeinholeMonsterClass *> one(VeinholeMonsterClass::Array, monsters, 1);
		Check("reduce: a monster, answers 0", cell.ReduceVeins() == 0);
		Check("reduce: the monster removes the veins", cell.OverlayTypeIndex == -1 && World::RadarHas(5, 5));
		Check("reduce: the monster's count and maps", monster.VeinCount == 4 && area[at] == 0 && shared[at] == 0);
	}
	monster.CellIndexesWithVeins = nullptr;
	VeinholeMonsterClass::SharedVeinMap = savedShared;
	world.Reset();
}

void Test_BaseSpacerNeighbours()
{
	world.Reset();
	CellClass & cell = world.At(5, 5);
	for (int y = 3; y <= 7; ++y) {
		for (int x = 3; x <= 7; ++x) {
			world.At(x, y).BaseSpacerOfHouses = 0;
		}
	}
	Check("spacer: not a spacer cell, -1", cell.GetBaseSpacerNeighbours(3) == 0xFFFFFFFFu);
	cell.BaseSpacerOfHouses = 1u << 3;
	Check("spacer: no neighbours", cell.GetBaseSpacerNeighbours(3) == 0);
	Neighbour(5, 5, 0).BaseSpacerOfHouses = 1u << 3;            // north
	Neighbour(5, 5, 3).BaseSpacerOfHouses = (1u << 3) | 1u;     // south-east
	Neighbour(5, 5, 6).BaseSpacerOfHouses = 1u << 4;            // west: another house
	Check("spacer: the house's neighbours", cell.GetBaseSpacerNeighbours(3) == ((1u << 0) | (1u << 3)));
	// The index is taken modulo 32 (shl by cl).
	Check("spacer: index 35 is index 3", cell.GetBaseSpacerNeighbours(35) == ((1u << 0) | (1u << 3)));
	Check("spacer: another house's cell", cell.GetBaseSpacerNeighbours(4) == 0xFFFFFFFFu);
	for (int facing = 0; facing < 8; ++facing) {
		Neighbour(5, 5, facing).BaseSpacerOfHouses = 1u << 3;
	}
	Check("spacer: inside an area", cell.GetBaseSpacerNeighbours(3) == 0xFF);
	world.Reset();
	for (int y = 3; y <= 7; ++y) {
		for (int x = 3; x <= 7; ++x) {
			world.At(x, y).BaseSpacerOfHouses = 0;
		}
	}
}

void Test_FindIndexUnlessNone()
{
	static AnimTypeClass fire;
	static AnimTypeClass none;
	static AnimTypeClass smoke;
	static AnimTypeClass fire2;
	std::strcpy(fire.ID, "FIRE");
	std::strcpy(none.ID, "<None>");
	std::strcpy(smoke.ID, "SMOKE");
	std::strcpy(fire2.ID, "FIRE");
	AnimTypeClass * items[4] = {&fire, &none, &smoke, &fire2};
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = items;
	AnimTypeClass::ArrayCount = 4;
	Check("anim index: by name, case ignored", AnimTypeClass::FindIndexUnlessNone("smoke") == 2);
	Check("anim index: the first of two", AnimTypeClass::FindIndexUnlessNone("Fire") == 0);
	Check("anim index: <none> is no animation, even when listed", AnimTypeClass::FindIndexUnlessNone("<NONE>") == -1);
	Check("anim index: null", AnimTypeClass::FindIndexUnlessNone(nullptr) == -1);
	Check("anim index: not listed", AnimTypeClass::FindIndexUnlessNone("ASH") == -1);
	AnimTypeClass::ArrayCount = 2;
	Check("anim index: only the listed count is searched", AnimTypeClass::FindIndexUnlessNone("SMOKE") == -1);
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
}

void Test_ExplosionZAdjust()
{
	Check("explosion z adjust: -15", Game::GetExplosionZAdjust(CoordStruct{0, 0, 0}) == -15
		&& Game::GetExplosionZAdjust(CoordStruct{1000, -500, 300}) == -15);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		// The overlay decides the ground by itself, so that
		// RecalcAttributes needs no tile.
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	overlays[0x7E].IsVeins = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);

	Test_RemoveVeins();
	Test_ReduceVeins();
	Test_BaseSpacerNeighbours();
	Test_FindIndexUnlessNone();
	Test_ExplosionZAdjust();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
