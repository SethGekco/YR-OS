// The bridge demolition functions of map/mapbridges.cpp (wave 14a):
// VERIFIES 0x575220 (MapClass::DemolishWoodBridgeX)
// VERIFIES 0x575540 (MapClass::DemolishWoodBridgeY)
// VERIFIES 0x575870 (MapClass::DemolishConcreteBridgeX)
// VERIFIES 0x575BA0 (MapClass::DemolishConcreteBridgeY)
// VERIFIES 0x574780 (MapClass::DemolishWoodBridge)
// VERIFIES 0x5749C0 (MapClass::DemolishConcreteBridge)
// VERIFIES 0x574C20 (MapClass::DestroyWoodBridgeAt)
// VERIFIES 0x574000 (MapClass::DestroyConcreteBridgeAt)
// Expected values by hand from the disassembly. The explosions' places and
// delays are drawn again from a second generator with the same seed, the
// jitter in plain double arithmetic (as w10l_cell_test does). The ground is
// the wave 10a world with every overlay type and 60 tile types lent (as
// w10m_bridge_test), so that the low sections really break; the overlay
// numbers of the four families are written out as the executable has
// them.
//
// Library Alpha 2 (RockPatch 1.05, TrainBridgeSet): the high bridge scenes
// again on a third set, the rail set at 60, as a bridge repair hut
// destroys one (the concrete function with a rail bridge in hand).
#include "runtime/fixes.h"
#include "alpha2_rail.h"
#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "rules/rulesclass.h"
#include "trigger/destroyedobjects.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

constexpr int OverlayCount = 0xF0;
constexpr int TileCount = 80;
constexpr int RailSet = 60;
// The scenes' "concrete" tiles are the rail set's (library Alpha 2).
bool railTiles = false;

struct Things
{
	OverlayTypeClass Overlays[OverlayCount];
	OverlayTypeClass * OverlayItems[OverlayCount];
	IsometricTileTypeClass Tiles[TileCount];
	IsometricTileTypeClass * TileItems[TileCount];
	TileFile Plain{1};
	AnimTypeClass Boom;
};
Things * thingsPointer = nullptr;
#define things (*thingsPointer)

// The numbers of one of the four families, as the executable has them.
struct Family
{
	char const * Name;
	bool AlongY;
	bool Concrete;
	int Section; // picture 0 of the direction's sections
	int Gone;
	int First;   // the kind's first and last overlay
	int Last;
};
Family const Families[4] = {
	{"wood X", false, false, 0x4A, 0x64, 0x4A, 0x65},
	{"wood Y", true, false, 0x53, 0x65, 0x4A, 0x65},
	{"concrete X", false, true, 0xCD, 0xE7, 0xCD, 0xE8},
	{"concrete Y", true, true, 0xD6, 0xE8, 0xCD, 0xE8},
};

void Say(Family const & family, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", family.Name, what);
		++failures;
	}
}

// The cell `along` steps along the family's bridge and `across` steps
// across it from (7, 7).
CellStruct At(Family const & family, int along, int across)
{
	return family.AlongY ? CellStruct{static_cast<short>(7 + across), static_cast<short>(7 + along)}
		: CellStruct{static_cast<short>(7 + along), static_cast<short>(7 + across)};
}

CellClass & Cell(CellStruct const & at)
{
	return world.At(at.X, at.Y);
}

// Sections from `from` to `to` along, whole (picture 0), three cells
// across each.
void Lay(Family const & family, int from, int to)
{
	for (int along = from; along <= to; ++along) {
		for (int across = -1; across <= 1; ++across) {
			Cell(At(family, along, across)).OverlayTypeIndex = family.Section;
		}
	}
}

bool SectionIs(Family const & family, int along, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		if (Cell(At(family, along, across)).OverlayTypeIndex != overlay) {
			return false;
		}
	}
	return true;
}

// Still standing: of the kind, not gone.
bool Stands(Family const & family, int along)
{
	for (int across = -1; across <= 1; ++across) {
		int const overlay = Cell(At(family, along, across)).OverlayTypeIndex;
		if (overlay < family.First || overlay > family.Last || overlay == family.Gone) {
			return false;
		}
	}
	return true;
}

// The cells across the sections `alongs`, in the order the explosions
// come: each section from across -1 to 1.
std::vector<CellStruct> Across(Family const & family, std::vector<int> const & alongs)
{
	std::vector<CellStruct> cells;
	for (int along : alongs) {
		for (int across = -1; across <= 1; ++across) {
			cells.push_back(At(family, along, across));
		}
	}
	return cells;
}

void Demolish(Family const & family, CellStruct const & cell)
{
	MapClass & map = MapClass::Instance;
	if (family.Concrete) {
		family.AlongY ? map.DemolishConcreteBridgeY(&cell) : map.DemolishConcreteBridgeX(&cell);
	} else {
		family.AlongY ? map.DemolishWoodBridgeY(&cell) : map.DemolishWoodBridgeX(&cell);
	}
}

void DemolishAt(bool concrete, CellStruct const & cell)
{
	concrete ? MapClass::Instance.DemolishConcreteBridge(&cell) : MapClass::Instance.DemolishWoodBridge(&cell);
}

void DestroyAt(bool concrete, CellStruct const & cell)
{
	concrete ? MapClass::Instance.DestroyConcreteBridgeAt(cell) : MapClass::Instance.DestroyWoodBridgeAt(cell);
}

void DropAnims(int before)
{
	while (AnimClass::Array.Count > before) {
		AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
		anim->Limbo();
		--AnimClass::Array.Count;
		delete anim;
	}
}

// The animations made since `before` against explosions over `cells` in
// order, each drawn from `twin` as the executable draws them: the X jitter
// (a fraction of 0 .. 0x7FFFFFFE, less a half, times 50, on the centre),
// the Y jitter, the delay (1 to 5), the pick from the one type listed. The
// height is the cell's level times MapClass::LevelHeight. Then the
// generators are compared and the animations taken off.
void CheckBooms(Family const & family, char const * what, int before, std::vector<CellStruct> const & cells,
	Randomizer & twin)
{
	int const made = AnimClass::Array.Count - before;
	bool ok = made == static_cast<int>(cells.size());
	if (!ok) {
		std::printf("note: %s: %d explosions, expected %d\n", what, made, static_cast<int>(cells.size()));
	}
	double const scale = 4.656612877414201e-10;
	for (std::size_t i = 0; ok && i < cells.size(); ++i) {
		AnimClass const * const anim = AnimClass::Array.Items[before + static_cast<int>(i)];
		int const x = static_cast<int>((twin.RandomRanged(0, 0x7FFFFFFE) * scale - 0.5) * 50.0 + (cells[i].X * 256 + 128));
		int const y = static_cast<int>((twin.RandomRanged(0, 0x7FFFFFFE) * scale - 0.5) * 50.0 + (cells[i].Y * 256 + 128));
		int const delay = twin.RandomRanged(1, 5);
		twin.RandomRanged(0, 0);
		int const z = Cell(cells[i]).Level * MapClass::LevelHeight;
		ok = anim->Type == &things.Boom && anim->Location.X == x && anim->Location.Y == y && anim->Location.Z == z
			&& anim->LoopDelay == delay && anim->AnimFlags == 0x600u;
	}
	Say(family, what, ok);
	bool const same = world.Scenario.Random.Random() == twin.Random();
	if (!same) {
		std::printf("note: %s: the generators differ\n", what);
	}
	Say(family, "the generator", same);
	DropAnims(before);
}

void Clear()
{
	world.Reset();
	World::Forget();
	world.Tactical.field_D7C = false;
}

// The four functions that blow up a low bridge from the middle of its
// section: four sections toward the longer side.
void TestDemolish()
{
	AnimTypeClass * items[1] = {&things.Boom};
	LentArray<AnimTypeClass *> lent(world.Rules.BridgeExplosions, items, 1);
	for (Family const & family : Families) {
		// Eight sections, -6 .. 1, from the last: 7 behind it, none ahead
		// (the steps to the first cell off the bridge count 8 and 1). Toward
		// the lower side from 1 - (8 - 1) / 2 = -2: four sections, -2 to -5.
		Clear();
		Lay(family, -6, 1);
		Randomizer twin = world.Scenario.Random;
		int before = AnimClass::Array.Count;
		Demolish(family, At(family, 1, 0));
		Say(family, "long bridge: four sections from the middle are gone", SectionIs(family, -2, family.Gone)
			&& SectionIs(family, -3, family.Gone) && SectionIs(family, -4, family.Gone) && SectionIs(family, -5, family.Gone));
		Say(family, "long bridge: the others stand", Stands(family, -6) && Stands(family, -1) && Stands(family, 0)
			&& Stands(family, 1));
		CheckBooms(family, "long bridge: three explosions a section", before, Across(family, {-2, -3, -4, -5}), twin);
		Say(family, "long bridge: the view's flag", world.Tactical.field_D7C);

		// Both sides as long (five sections from the middle one): toward the
		// higher side; the walk ends at the bridge's end after three.
		Clear();
		Lay(family, -2, 2);
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		Demolish(family, At(family, 0, 0));
		Say(family, "even: toward higher coordinates, to the end", SectionIs(family, 0, family.Gone)
			&& SectionIs(family, 1, family.Gone) && SectionIs(family, 2, family.Gone) && Stands(family, -2)
			&& Stands(family, -1));
		CheckBooms(family, "even: the explosions", before, Across(family, {0, 1, 2}), twin);

		// From the first section of six: 1 behind, 6 ahead; the difference
		// halved toward zero (-5 / 2 = -2): from section 1, to 4.
		Clear();
		Lay(family, -1, 4);
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		Demolish(family, At(family, -1, 0));
		Say(family, "from the first: halved toward zero", Stands(family, -1) && Stands(family, 0)
			&& SectionIs(family, 1, family.Gone) && SectionIs(family, 4, family.Gone));
		CheckBooms(family, "from the first: the explosions", before, Across(family, {1, 2, 3, 4}), twin);

		// A section gone already: no explosions over it, the walk goes on.
		Clear();
		Lay(family, -2, 2);
		for (int across = -1; across <= 1; ++across) {
			Cell(At(family, 1, across)).OverlayTypeIndex = family.Gone;
		}
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		Demolish(family, At(family, 0, 0));
		Say(family, "gone already: the walk goes past it", SectionIs(family, 0, family.Gone)
			&& SectionIs(family, 1, family.Gone) && SectionIs(family, 2, family.Gone));
		CheckBooms(family, "gone already: none over it", before, Across(family, {0, 2}), twin);
	}

	// No explosions listed: the executable draws an index into the empty
	// list and reads it (a fault); FIX MapBridgeNoExplosions draws the
	// jitter (two numbers a cell), then nothing, as when the animation
	// cannot be allocated.
	if constexpr (Fixes::Enabled) {
		Family const & family = Families[0];
		LentArray<AnimTypeClass *> empty(world.Rules.BridgeExplosions, items, 0);
		Clear();
		Lay(family, -2, 2);
		Randomizer twin = world.Scenario.Random;
		int const before = AnimClass::Array.Count;
		Demolish(family, At(family, 0, 0));
		Say(family, "no explosions listed: the sections still go", SectionIs(family, 0, family.Gone)
			&& SectionIs(family, 2, family.Gone));
		for (int cell = 0; cell < 9; ++cell) {
			twin.RandomRanged(0, 0x7FFFFFFE);
			twin.RandomRanged(0, 0x7FFFFFFE);
		}
		CheckBooms(family, "no explosions listed: none, the jitter drawn", before, {}, twin);
	}

	// Without a view: the executable writes the flag through null (a
	// fault); FIX MapBridgeNoView leaves it unset. A lone overlay and no
	// explosions listed (FIX MapBridgeNoExplosions): breaking a section
	// (its redraw) wants the view.
	if constexpr (Fixes::Enabled) {
		Family const & family = Families[2];
		LentArray<AnimTypeClass *> empty(world.Rules.BridgeExplosions, items, 0);
		Clear();
		Cell(At(family, 0, 0)).OverlayTypeIndex = family.Section;
		TacticalClass::Instance = nullptr;
		Demolish(family, At(family, 0, 1));
		TacticalClass::Instance = &world.Tactical;
		Say(family, "no view: the flag untouched", !world.Tactical.field_D7C
			&& Cell(At(family, 0, 0)).OverlayTypeIndex == family.Section);
	}
}

// DemolishWoodBridge / DemolishConcreteBridge: the middle cell of the
// section across from the cell, by the overlay's direction.
void TestDemolishAt()
{
	AnimTypeClass * items[1] = {&things.Boom};
	LentArray<AnimTypeClass *> lent(world.Rules.BridgeExplosions, items, 1);
	int const savedLevelHeight = MapClass::LevelHeight;
	MapClass::LevelHeight = 104;
	for (Family const & family : Families) {
		// Any of the three cells across: from the middle one.
		for (int across = -1; across <= 1; ++across) {
			Clear();
			Lay(family, -2, 2);
			Randomizer twin = world.Scenario.Random;
			int const before = AnimClass::Array.Count;
			DemolishAt(family.Concrete, At(family, 0, across));
			Say(family, "at: from the middle cell", SectionIs(family, 0, family.Gone) && SectionIs(family, 2, family.Gone)
				&& Stands(family, -1));
			CheckBooms(family, "at: the explosions around the middle", before, Across(family, {0, 1, 2}), twin);
		}

		// A lone overlay: no bridge before it across, so from the cell
		// after it; the explosions over it and the two after, the last one
		// at its level (2 x 104).
		Clear();
		Cell(At(family, 0, 0)).OverlayTypeIndex = family.Section;
		Cell(At(family, 0, 2)).Level = 2;
		Randomizer twin = world.Scenario.Random;
		int const before = AnimClass::Array.Count;
		DemolishAt(family.Concrete, At(family, 0, 0));
		CheckBooms(family, "lone: from the cell after it", before,
			{At(family, 0, 0), At(family, 0, 1), At(family, 0, 2)}, twin);
		Say(family, "lone: the overlay stays (the cell hit has none)", Cell(At(family, 0, 0)).OverlayTypeIndex == family.Section);

		// The other kind's function, or no overlay: nothing.
		Clear();
		Lay(family, -2, 2);
		twin = world.Scenario.Random;
		DemolishAt(!family.Concrete, At(family, 0, 0));
		Cell(At(family, 3, 0)).OverlayTypeIndex = -1;
		DemolishAt(family.Concrete, At(family, 3, 0));
		Say(family, "at: not of the kind, nothing", SectionIs(family, 0, family.Section) && !world.Tactical.field_D7C);
		CheckBooms(family, "at: not of the kind, no explosions", before, {}, twin);
	}
	MapClass::LevelHeight = savedLevelHeight;
}

// Destroy...BridgeAt, a low bridge within two cells of (8, 8): the first
// found by columns of X from the west, each from the north. A lone
// overlay along X at (x, y) is blown up from (x, y + 1): explosions over
// (x, y) to (x, y + 2).
void TestDestroyLow()
{
	AnimTypeClass * items[1] = {&things.Boom};
	LentArray<AnimTypeClass *> lent(world.Rules.BridgeExplosions, items, 1);
	CellStruct const hut{8, 8};
	for (bool concrete : {false, true}) {
		Family const & family = Families[concrete ? 2 : 0];
		Family const & other = Families[concrete ? 0 : 2];
		int const first = family.First;

		// (7, 10) is found before (8, 6): by columns, not rows.
		Clear();
		world.At(7, 10).OverlayTypeIndex = first;
		world.At(8, 6).OverlayTypeIndex = first;
		Randomizer twin = world.Scenario.Random;
		int before = AnimClass::Array.Count;
		DestroyAt(concrete, hut);
		CheckBooms(family, "low: by columns first", before, {{7, 10}, {7, 11}, {7, 12}}, twin);
		Say(family, "low: the view's flag", world.Tactical.field_D7C);

		Clear();
		world.At(8, 6).OverlayTypeIndex = first;
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		DestroyAt(concrete, hut);
		CheckBooms(family, "low: two north", before, {{8, 6}, {8, 7}, {8, 8}}, twin);

		Clear();
		world.At(10, 10).OverlayTypeIndex = first;
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		DestroyAt(concrete, hut);
		CheckBooms(family, "low: two south-east", before, {{10, 10}, {10, 11}, {10, 12}}, twin);

		// The kind's last overlay (gone, along Y) at (6, 6): from (7, 6),
		// explosions across X.
		Clear();
		world.At(6, 6).OverlayTypeIndex = family.Last;
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		DestroyAt(concrete, hut);
		CheckBooms(family, "low: the last overlay of the kind", before, {{6, 6}, {7, 6}, {8, 6}}, twin);

		// Three away, the other kind's, or past the kind: nothing (no high
		// bridge either).
		Clear();
		world.At(5, 8).OverlayTypeIndex = first;
		world.At(7, 7).OverlayTypeIndex = other.First;
		world.At(9, 9).OverlayTypeIndex = family.Last + 1;
		world.At(7, 9).OverlayTypeIndex = first - 1;
		twin = world.Scenario.Random;
		before = AnimClass::Array.Count;
		DestroyAt(concrete, hut);
		CheckBooms(family, "low: none within two", before, {}, twin);
		Say(family, "low: none, the view's flag untouched", !world.Tactical.field_D7C);
	}
}

// The tile numbers of the theater's bridge pieces, as the tests give them.
struct Pieces
{
	int Saved[12];
	static int * Address(int i)
	{
		int * const all[12] = {&IsometricTileTypeClass::BridgeTopRight1, &IsometricTileTypeClass::BridgeTopRight2,
			&IsometricTileTypeClass::BridgeBottomRight1, &IsometricTileTypeClass::BridgeBottomRight2,
			&IsometricTileTypeClass::BridgeTopLeft1, &IsometricTileTypeClass::BridgeTopLeft2,
			&IsometricTileTypeClass::BridgeBottomLeft1, &IsometricTileTypeClass::BridgeBottomLeft2,
			&IsometricTileTypeClass::BridgeMiddle1, &IsometricTileTypeClass::BridgeMiddle2,
			&IsometricTileTypeClass::BridgeSet, &IsometricTileTypeClass::WoodBridgeSet};
		return all[i];
	}
	Pieces()
	{
		// Top right 1, 2; bottom right 3, 4; top left 5, 6; bottom left 7,
		// 8; middle 9 .. 12 and 13 .. 16. Concrete tiles from 20, wood from
		// 40.
		int const values[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 20, 40};
		for (int i = 0; i < 12; ++i) {
			Saved[i] = *Address(i);
			*Address(i) = values[i];
		}
	}
	~Pieces()
	{
		for (int i = 0; i < 12; ++i) {
			*Address(i) = Saved[i];
		}
	}
};

// The tile index of piece `number` of a set.
int Tile(bool concrete, int number)
{
	if (concrete && railTiles) {
		return RailSet + number - 1;
	}
	return (concrete ? IsometricTileTypeClass::BridgeSet : IsometricTileTypeClass::WoodBridgeSet) + number - 1;
}

void Piece(int x, int y, int tile, int subTile)
{
	world.At(x, y).IsoTileTypeIndex = tile;
	world.At(x, y).SubTileIndex = static_cast<unsigned char>(subTile);
}

// A low section of `family` whose middle cell is (x, y): the hits of
// DamageBridgeAt show on it (two break it).
void Marker(Family const & family, int x, int y)
{
	for (int across = -1; across <= 1; ++across) {
		CellStruct const at = family.AlongY ? CellStruct{static_cast<short>(x + across), static_cast<short>(y)}
											 : CellStruct{static_cast<short>(x), static_cast<short>(y + across)};
		world.At(at.X, at.Y).OverlayTypeIndex = family.Section;
	}
}

bool MarkerIs(Family const & family, int x, int y, int overlay)
{
	for (int across = -1; across <= 1; ++across) {
		CellStruct const at = family.AlongY ? CellStruct{static_cast<short>(x + across), static_cast<short>(y)}
											 : CellStruct{static_cast<short>(x), static_cast<short>(y + across)};
		if (world.At(at.X, at.Y).OverlayTypeIndex != overlay) {
			return false;
		}
	}
	return true;
}

// Destroy...BridgeAt with no low bridge near: a high bridge at or near the
// cell is walked to its start (tile), which takes hits, then to its end.
// The hits are seen through a low section of the other kind laid under
// the cell hit (DamageBridgeAt sends a low overlay to DamageWood/Concrete
// Bridge; the other kind's is not looked for near the cell).
void TestDestroyHigh()
{
	Pieces pieces;
	MapClass & map = MapClass::Instance;
	LTRBStruct const savedBounds = map.MapCoordBounds;
	map.MapCoordBounds = LTRBStruct{0, 0, 15, 15};
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	unsigned const owner = static_cast<unsigned>(CellFlag::BridgeOwner);
	unsigned const body = static_cast<unsigned>(CellFlag::BridgeBody);
	unsigned const turned = static_cast<unsigned>(CellFlag::BridgeDir);
	CellStruct const hut{8, 8};

	for (int kind = 0; kind < 3; ++kind) {
		bool const concrete = kind != 0;
		// Library Alpha 2: the concrete function on the rail set's tiles
		// with a rail bridge in hand.
		bool const rail = kind == 2;
		if (rail) {
			Alpha2Rail::Choose(RailSet);
		}
		Alpha2Rail::InHand const hand(rail);
		railTiles = rail;
		Family const & markX = Families[concrete ? 0 : 2]; // the other kind, along X
		Family const & markY = Families[concrete ? 1 : 3]; // along Y
		// North-south: the start (a top right piece at its cell 12) at
		// (8, 5), the end (a bottom left piece at its cell 2) at (8, 11),
		// the cell before it (8, 10) hit.
		auto const northSouth = [&](int column) {
			Piece(column, 5, Tile(concrete, 1), 12);
			Piece(column, 11, Tile(concrete, 7), 2);
			Marker(markX, column, 5);
			Marker(markX, column, 10);
		};
		auto const broken = [&](int column) {
			return MarkerIs(markX, column, 5, markX.Gone) && MarkerIs(markX, column, 10, markX.Gone);
		};
		auto const whole = [&](int column) {
			return MarkerIs(markX, column, 5, markX.Section) && MarkerIs(markX, column, 10, markX.Section);
		};
		Family const & family = Families[concrete ? 2 : 0];

		// The owner cell itself (head and owner flags): from it north.
		Clear();
		world.At(8, 8).Flags = head | owner;
		northSouth(8);
		DestroyAt(concrete, hut);
		Say(family, "high: the start and the cell before the end take hits", broken(8));
		Say(family, "high: the view's flag", world.Tactical.field_D7C);

		// The same pieces of the other set: no start found.
		Clear();
		world.At(8, 8).Flags = head | owner;
		northSouth(8);
		Piece(8, 5, Tile(!concrete, 1), 12);
		Piece(8, 11, Tile(!concrete, 7), 2);
		DestroyAt(concrete, hut);
		Say(family, "high: the other set's tiles, nothing", whole(8) && !world.Tactical.field_D7C);
		if (rail) {
			// The concrete set's tiles with a rail bridge in hand: nothing.
			Clear();
			world.At(8, 8).Flags = head | owner;
			northSouth(8);
			Piece(8, 5, IsometricTileTypeClass::BridgeSet, 12);
			Piece(8, 11, IsometricTileTypeClass::BridgeSet + 6, 2);
			DestroyAt(concrete, hut);
			Say(family, "high alpha2: the concrete set's tiles, nothing for a rail bridge", whole(8) && !world.Tactical.field_D7C);
		}

		// A head that is not the owner: from its owner cell; north of the
		// start nothing is met before the map's edge.
		Clear();
		world.At(8, 8).Flags = head;
		world.At(8, 8).BridgeOwnerCell = &world.At(8, 3);
		northSouth(8);
		DestroyAt(concrete, hut);
		Say(family, "high: from the owner cell", whole(8) && !world.Tactical.field_D7C);
		world.At(8, 8).BridgeOwnerCell = &world.At(8, 9);
		DestroyAt(concrete, hut);
		Say(family, "high: from the owner cell, south of the start", broken(8));
		// Without an owner cell: the executable reads through the null
		// pointer (a fault); FIX MapBridgeHeadNoOwner does nothing.
		if constexpr (Fixes::Enabled) {
			Clear();
			world.At(8, 8).Flags = head;
			world.At(8, 8).BridgeOwnerCell = nullptr;
			northSouth(8);
			DestroyAt(concrete, hut);
			Say(family, "high: no owner cell, nothing (fix)", whole(8) && !world.Tactical.field_D7C);
		}

		// Body cells: east to the first that is not body (11, 8), two back
		// (9, 8), from there north.
		Clear();
		for (int x = 8; x <= 10; ++x) {
			world.At(x, 8).Flags = body;
		}
		northSouth(9);
		DestroyAt(concrete, hut);
		Say(family, "high: body, from two before its end", broken(9));
		// Body for four more cells: nothing.
		Clear();
		for (int x = 8; x <= 12; ++x) {
			world.At(x, 8).Flags = body;
		}
		northSouth(9);
		DestroyAt(concrete, hut);
		Say(family, "high: body too long, nothing", whole(9) && !world.Tactical.field_D7C);

		// Flag 0x800: west to the start (a top left piece at its cell 8) at
		// (5, 8), east to the end (a bottom right piece at its cell 4) at
		// (11, 8), (10, 8) hit.
		Clear();
		world.At(8, 8).Flags = head | owner | turned;
		Piece(5, 8, Tile(concrete, 5), 8);
		Piece(11, 8, Tile(concrete, 3), 4);
		Marker(markY, 5, 8);
		Marker(markY, 10, 8);
		DestroyAt(concrete, hut);
		Say(family, "high: 0x800, west and east", MarkerIs(markY, 5, 8, markY.Gone) && MarkerIs(markY, 10, 8, markY.Gone));
		// Body with 0x800: south to the first that is not body, two back.
		Clear();
		world.At(8, 8).Flags = body | turned;
		world.At(8, 9).Flags = body | turned;
		// (8, 10) is not body: from (8, 8), west.
		Piece(5, 8, Tile(concrete, 5), 8);
		Piece(11, 8, Tile(concrete, 3), 4);
		Marker(markY, 5, 8);
		Marker(markY, 10, 8);
		DestroyAt(concrete, hut);
		Say(family, "high: body with 0x800", MarkerIs(markY, 5, 8, markY.Gone) && MarkerIs(markY, 10, 8, markY.Gone));

		// Looked for around the cell: north-east (three steps) before east
		// (one step). The start at (11, 2); no end before the map's edge:
		// only the start is hit.
		Clear();
		world.At(11, 5).Flags = head | owner;
		world.At(9, 8).Flags = head | owner;
		Piece(11, 2, Tile(concrete, 1), 12);
		Marker(markX, 11, 2);
		DestroyAt(concrete, hut);
		Say(family, "high: the directions in turn, three steps each", MarkerIs(markX, 11, 2, markX.Gone)
			&& world.Tactical.field_D7C);
		// Four steps away: not found.
		Clear();
		world.At(12, 4).Flags = head | owner;
		Piece(12, 2, Tile(concrete, 1), 12);
		Marker(markX, 12, 2);
		DestroyAt(concrete, hut);
		Say(family, "high: four steps away, nothing", MarkerIs(markX, 12, 2, markX.Section) && !world.Tactical.field_D7C);

		// An end whose tile number is -1 (a piece the theater does not
		// have): the walk stops there without a hit (a real end further on,
		// at (8, 15), is not reached).
		Clear();
		int const savedLeft2 = IsometricTileTypeClass::BridgeBottomLeft2;
		IsometricTileTypeClass::BridgeBottomLeft2 = -1;
		world.At(8, 8).Flags = head | owner;
		northSouth(8);
		Piece(8, 11, Tile(concrete, 0) - 1, 2);
		Piece(8, 15, Tile(concrete, 7), 2);
		Marker(markX, 8, 14);
		DestroyAt(concrete, hut);
		IsometricTileTypeClass::BridgeBottomLeft2 = savedLeft2;
		Say(family, "high: an end numbered -1, no hit", MarkerIs(markX, 8, 5, markX.Gone)
			&& MarkerIs(markX, 8, 10, markX.Section) && MarkerIs(markX, 8, 14, markX.Section));
	}
	railTiles = false;
	Library::Clear();
	Clear();
	map.MapCoordBounds = savedBounds;
}

} // namespace

int main()
{
	// As w10m_bridge_test: rules that outlive every type, never deleted.
	RulesClass::Instance = new RulesClass;
	static World theWorld;
	worldPointer = &theWorld;
	static Things theThings;
	thingsPointer = &theThings;
	for (int i = 0; i < OverlayCount; ++i) {
		things.Overlays[i].ArrayIndex = i;
		things.Overlays[i].Land = LandType::Clear;
		things.OverlayItems[i] = &things.Overlays[i];
	}
	for (int i = 0; i < TileCount; ++i) {
		things.Tiles[i].ArrayIndex = i;
		things.TileItems[i] = &things.Tiles[i];
		things.Tiles[i].Image = things.Plain.AsImage();
	}
	things.Boom.LoopCount = 1;
	things.Boom.End = 4;
	things.Boom.LoopEnd = 4;
	things.Boom.MiddleFrameIndex = 2;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, things.OverlayItems, OverlayCount);
	LentArray<IsometricTileTypeClass *> lentTiles(IsometricTileTypeClass::Array, things.TileItems, TileCount);
	int const savedDestroyed = DestroyedObjects.Count;
	// The animations go on the map (as w10l_cell_test).
	Game::IsActive = true;
	Unsorted::ScenarioInit = 1;

	TestDemolish();
	TestDemolishAt();
	TestDestroyLow();
	TestDestroyHigh();

	Game::IsActive = false;
	Unsorted::ScenarioInit = 0;
	DestroyedObjects.Count = savedDestroyed;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
