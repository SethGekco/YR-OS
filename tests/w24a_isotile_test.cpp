// Wave 24a (fork B): IsometricTileClass's own slots (the destructor
// 0x543B10, GetType 0x543AF0, Limbo 0x543A40, Unlimbo 0x543A10, DrawIt
// 0x543B00, Mark 0x543330) and the tile statics' initializers (0x543E50
// ISOx_PAL, 0x543E70 TileInserts, 0x543F10 the shadow caster table), on
// the wave 10a world. Expected values by hand from the disassembly.
//
// Mark is seen at the map's cells it writes. A tile whose type has a
// picture deletes itself when it is marked down, so every tile here is on
// the heap; the tile array's count shows the deletion. The shadow caster
// table is seen through its only reader, DrawCliffShadow (0x547230,
// verified in tests/w19l_tiledraw_test.cpp), with the spy of
// tests/w12u_shapespy.h.
// VERIFIES 0x543B10
// VERIFIES 0x543AF0
// VERIFIES 0x543A40
// VERIFIES 0x543A10
// VERIFIES 0x543B00
// VERIFIES 0x543330
// VERIFIES 0x543E50
// VERIFIES 0x543E70
// VERIFIES 0x543F10
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w12u_shapespy.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "convert/bytepalette.h"
#include "game/globals.h"
#include "isotile/isometrictileclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"
#include "object/pointerexpirednotification.h"
#include "overlaytype/overlaytypeclass.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

// The tile types of the test, listed at their indices 0 to 39; every one
// shares a file of four cells across (the cells' heights 2, 1, 3, 1; the
// second a ramp of kind 2).
constexpr int TypeCount = 40;
TileFile Shared(4);
IsometricTileTypeClass * Types[TypeCount] = {};

void Make_Types()
{
	Check("the type array starts empty", IsometricTileTypeClass::Array.Count == 0);
	Shared.Images[0].unknown_28 = 2;
	Shared.Images[1].unknown_28 = 1;
	Shared.Images[2].unknown_28 = 3;
	Shared.Images[3].unknown_28 = 1;
	Shared.Images[1].RampKind = 2;
	for (int i = 0; i < TypeCount; ++i) {
		std::string const name = "W24AT" + std::to_string(i);
		// Tile types live on, as the executable's do.
		Types[i] = new IsometricTileTypeClass(i, 0, 0, name.c_str(), false);
		Types[i]->Image = Shared.AsImage();
		Types[i]->CellsAcross = 2;
		Types[i]->CellsDown = 1;
	}
}

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

bool Listed(IsometricTileClass * tile)
{
	return IsometricTileClass::Array.FindItemIndex(tile) != -1;
}

void TestInitializers()
{
	DynamicVectorClass<IsometricTileTypeClass::TileInsertType *> const & inserts = IsometricTileTypeClass::TileInserts;
	Check("TileInserts: empty, initialized, not allocated, growth 10", inserts.Items == nullptr && inserts.Capacity == 0
		&& inserts.IsInitialized && !inserts.IsAllocated && inserts.Count == 0 && inserts.CapacityIncrement == 10);
	bool black = true;
	for (ColorStruct const & entry : FileSystem::ISOx_PAL.Entries) {
		black = black && entry.R == 0 && entry.G == 0 && entry.B == 0;
	}
	Check("ISOx_PAL: black", black);
}

void TestSmallSlots()
{
	IsometricTileClass * const tile = new IsometricTileClass(10, CellStruct{0, 0});
	Check("GetType: Type", tile->GetType() == Types[10] && tile->GetType() == tile->Type);
	Point2D const where{1, 2};
	RectangleStruct const bounds{0, 0, 10, 10};
	tile->DrawIt(&where, &bounds); // nothing to see
	Check("DrawIt: nothing changes", tile->InLimbo && !tile->IsOnMap);

	// Limbo outside a game: false, nothing done.
	tile->InLimbo = false;
	tile->IsOnMap = true;
	Game::IsActive = false;
	Check("Limbo outside a game: false", !tile->Limbo() && !tile->InLimbo && tile->IsOnMap);
	// In a game: deselected, gone, marked up (IsOnMap cleared by
	// ObjectClass::Mark), in limbo, no redraw pending; true.
	Game::IsActive = true;
	tile->NeedsRedraw = true;
	Check("Limbo: true", tile->Limbo());
	Check("Limbo: in limbo, off the map, no redraw", tile->InLimbo && !tile->IsOnMap && !tile->NeedsRedraw);
	Check("Limbo in limbo: false", !tile->Limbo());
	Game::IsActive = false;

	// The destructor outside a game: unlisted (no limbo steps).
	int const before = IsometricTileClass::Array.Count;
	Check("listed before", Listed(tile));
	delete tile;
	Check("destructor: unlisted", IsometricTileClass::Array.Count == before - 1);
}

void TestMarkDown(World & world)
{
	world.Reset();
	CellClass & first = world.At(5, 5);
	CellClass & second = world.At(6, 5);
	CellClass & third = world.At(7, 5);
	first.Level = 1;
	first.SmudgeTypeIndex = 3;
	first.SmudgeData = 2;
	first.OverlayTypeIndex = -1;
	second.OverlayTypeIndex = -1;
	third.Level = 5;
	third.SmudgeTypeIndex = 9;

	// Type 10, three cells across; the file's third cell is missing for
	// this test (the shared file's pointer nulled for the call).
	Types[10]->CellsAcross = 3;
	IsoTileCellImage * const savedThird = Shared.Cells[2];
	Shared.Cells[2] = nullptr;
	IsometricTileClass * const tile = new IsometricTileClass(10, CellStruct{0, 0});
	int const before = IsometricTileClass::Array.Count;
	Check("the tile listed, in limbo", Listed(tile) && tile->InLimbo);

	// Unlimbo: out of limbo, at (5, 5), marked down: the answer true, the
	// tile deleted (unlisted by its destructor).
	bool const placed = tile->Unlimbo(Centre(5, 5), DirType::North);
	Check("Unlimbo: Mark's answer, true", placed);
	Check("Mark(Down): the tile deleted", IsometricTileClass::Array.Count == before - 1);
	Check("(5, 5): type 10, cell 0", first.IsoTileTypeIndex == 10 && first.SubTileIndex == 0);
	Check("(5, 5): level 1 + 2, no smudge", first.Level == 3 && first.SmudgeTypeIndex == -1 && first.SmudgeData == 0);
	Check("(5, 5): no overlay", first.OverlayTypeIndex == -1 && first.OverlayData == 0);
	Check("(6, 5): type 10, cell 1, level 1, the ramp kind 2", second.IsoTileTypeIndex == 10
		&& second.SubTileIndex == 1 && second.Level == 1 && second.SlopeIndex == 2);
	Check("(7, 5): no cell in the file, untouched", third.IsoTileTypeIndex == 0xFFFF && third.Level == 5
		&& third.SmudgeTypeIndex == 9);
	// RecalcAttributes ran: the path finder's entry has the level.
	Check("(5, 5): the level in the path finder's entry", world.Entry(5, 5).CellLevel == 3);
	Shared.Cells[2] = savedThird;
	Types[10]->CellsAcross = 2;

	// Not legal on the map (x and y 4 apart): (8, 4) and (9, 4) are left.
	world.Reset();
	IsometricTileClass * const outside = new IsometricTileClass(10, CellStruct{0, 0});
	int const count = IsometricTileClass::Array.Count;
	Check("Unlimbo off the map's diamond: true", outside->Unlimbo(Centre(8, 4), DirType::North));
	Check("off the diamond: (8, 4) and (9, 4) untouched, the tile deleted",
		world.At(8, 4).IsoTileTypeIndex == 0xFFFF && world.At(9, 4).IsoTileTypeIndex == 0xFFFF
		&& IsometricTileClass::Array.Count == count - 1);

	// ChangeRedraw writes the cells too, and the tile goes.
	world.Reset();
	IsometricTileClass * const redraw = new IsometricTileClass(11, CellStruct{0, 0});
	redraw->InLimbo = false;
	redraw->SetLocation(Centre(5, 5));
	int const count2 = IsometricTileClass::Array.Count;
	Check("Mark(ChangeRedraw): true", redraw->Mark(MarkType::ChangeRedraw));
	Check("ChangeRedraw: (5, 5) type 11, the tile deleted", world.At(5, 5).IsoTileTypeIndex == 11
		&& IsometricTileClass::Array.Count == count2 - 1);

	// The clear tile: no tile type in the cells (0xFFFF, 0); the level
	// still goes up.
	world.Reset();
	IsometricTileTypeClass::ClearTile = 12;
	world.At(5, 5).IsoTileTypeIndex = 3;
	world.At(5, 5).SubTileIndex = 1;
	IsometricTileClass * const clear = new IsometricTileClass(12, CellStruct{0, 0});
	Check("clear tile: Unlimbo true", clear->Unlimbo(Centre(5, 5), DirType::North));
	Check("clear tile: (5, 5) has none, level 2", world.At(5, 5).IsoTileTypeIndex == 0xFFFF
		&& world.At(5, 5).SubTileIndex == 0 && world.At(5, 5).Level == 2);
	IsometricTileTypeClass::ClearTile = -1;
}

void TestMarkRefused(World & world)
{
	world.Reset();
	// No picture: false at once, before ObjectClass::Mark (IsOnMap stays).
	Types[13]->Image = nullptr;
	IsometricTileClass * const tile = new IsometricTileClass(13, CellStruct{0, 0});
	Check("no picture: Unlimbo false", !tile->Unlimbo(Centre(5, 5), DirType::North));
	Check("no picture: out of limbo, not on the map, listed", !tile->InLimbo && !tile->IsOnMap && Listed(tile));
	Check("no picture: (5, 5) untouched", world.At(5, 5).IsoTileTypeIndex == 0xFFFF);
	Types[13]->Image = Shared.AsImage();
	// ObjectClass::Mark refuses (already on the map): false, kept.
	tile->IsOnMap = true;
	Check("on the map already: Mark(Down) false", !tile->Mark(MarkType::Down) && Listed(tile));
	Check("on the map already: (5, 5) untouched", world.At(5, 5).IsoTileTypeIndex == 0xFFFF);
	// In limbo: false.
	tile->InLimbo = true;
	Check("in limbo: Mark(Up) false", !tile->Mark(MarkType::Up));
	tile->InLimbo = false;
	tile->IsOnMap = false;
	delete tile;
}

void TestMarkUp(World & world)
{
	world.Reset();
	// Type 14's two cells shown at (5, 5) and (6, 5); (6, 5) shows cell 0
	// (another cell number) and keeps it.
	CellClass & first = world.At(5, 5);
	CellClass & second = world.At(6, 5);
	first.IsoTileTypeIndex = 14;
	first.SubTileIndex = 0;
	first.Level = 4;
	first.SmudgeTypeIndex = 6;
	second.IsoTileTypeIndex = 14;
	second.SubTileIndex = 0;
	second.Level = 4;
	IsometricTileClass * const tile = new IsometricTileClass(14, CellStruct{0, 0});
	tile->InLimbo = false;
	tile->IsOnMap = true;
	tile->SetLocation(Centre(5, 5));
	Check("Mark(Up): true", tile->Mark(MarkType::Up));
	Check("Mark(Up): off the map, kept", !tile->IsOnMap && Listed(tile));
	Check("Up: (5, 5) loses the tile, level 4 - 2, the smudge stays", first.IsoTileTypeIndex == 0xFFFF
		&& first.SubTileIndex == 0 && first.Level == 2 && first.SmudgeTypeIndex == 6);
	Check("Up: (6, 5) another cell, kept", second.IsoTileTypeIndex == 14 && second.SubTileIndex == 0 && second.Level == 4);
	// Change (2): ObjectClass's redraw only; the cells are recalculated
	// but not written.
	tile->IsOnMap = true;
	tile->NeedsRedraw = false;
	Check("Mark(Change): true, kept", tile->Mark(MarkType::Change) && Listed(tile) && tile->NeedsRedraw);
	Check("Change: (6, 5) kept", second.IsoTileTypeIndex == 14 && second.Level == 4);
	tile->IsOnMap = false;
	delete tile;
}

void TestSlopeSets(World & world)
{
	// The second slope set (from 20; ramps from MMRampBase 32): piece 5
	// (type 25) at its cells 0 and 3 becomes cell 0 of 33; piece 8 (type
	// 28) at its cells 0 to 3 becomes cell 0 of 32.
	world.Reset();
	IsometricTileTypeClass::SlopeSetPieces2 = 20;
	IsometricTileTypeClass::MMRampBase = 32;
	Types[25]->CellsAcross = 4;
	Types[28]->CellsAcross = 4;
	IsometricTileClass * const five = new IsometricTileClass(25, CellStruct{0, 0});
	Check("piece 5: placed", five->Unlimbo(Centre(5, 5), DirType::North));
	Check("piece 5, cell 0: 33, 0", world.At(5, 5).IsoTileTypeIndex == 33 && world.At(5, 5).SubTileIndex == 0);
	Check("piece 5, cells 1, 2: kept", world.At(6, 5).IsoTileTypeIndex == 25 && world.At(6, 5).SubTileIndex == 1
		&& world.At(7, 5).IsoTileTypeIndex == 25 && world.At(7, 5).SubTileIndex == 2);
	Check("piece 5, cell 3: 33, 0", world.At(8, 5).IsoTileTypeIndex == 33 && world.At(8, 5).SubTileIndex == 0);
	world.Reset();
	IsometricTileClass * const eight = new IsometricTileClass(28, CellStruct{0, 0});
	Check("piece 8: placed", eight->Unlimbo(Centre(5, 5), DirType::North));
	Check("piece 8, cells 0 to 3: 32, 0", world.At(5, 5).IsoTileTypeIndex == 32 && world.At(6, 5).IsoTileTypeIndex == 32
		&& world.At(7, 5).IsoTileTypeIndex == 32 && world.At(8, 5).IsoTileTypeIndex == 32
		&& world.At(8, 5).SubTileIndex == 0);
	IsometricTileTypeClass::SlopeSetPieces2 = -1;
	IsometricTileTypeClass::MMRampBase = -1;

	// The first set (from 20; RampBase 30): piece 5's cell 0 becomes 31,
	// cell 0; CellClass::SetupLAT then takes a flat cell of the ramps'
	// range to the tile before RampBase (its quirk): 29.
	world.Reset();
	IsometricTileTypeClass::SlopeSetPieces = 20;
	IsometricTileTypeClass::RampBase = 30;
	IsometricTileClass * const ramp = new IsometricTileClass(25, CellStruct{0, 0});
	Check("first set: placed", ramp->Unlimbo(Centre(5, 5), DirType::North));
	Check("first set, piece 5, cell 0: 31 then SetupLAT's 29", world.At(5, 5).IsoTileTypeIndex == 29
		&& world.At(5, 5).SubTileIndex == 0);
	Check("first set, piece 5, cell 1: kept", world.At(6, 5).IsoTileTypeIndex == 25 && world.At(6, 5).SubTileIndex == 1);
	IsometricTileTypeClass::SlopeSetPieces = -1;
	IsometricTileTypeClass::RampBase = -1;
	Types[25]->CellsAcross = 2;
	Types[28]->CellsAcross = 2;
}

void TestOverlayAnim(World & world)
{
	world.Reset();
	// The overlays 0x1B to 0x25 have a cell animation: the first of its
	// type at the cell's centre + (0x180, 0x180) goes.
	static AnimTypeClass & cellAnim = *new AnimTypeClass;
	static AnimTypeClass & otherAnim = *new AnimTypeClass;
	OverlayTypeClass & overlay = *new OverlayTypeClass;
	overlay.CellAnim = &cellAnim;
	std::vector<OverlayTypeClass *> overlays(0x26, &overlay);
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays.data(), 0x26);

	CoordStruct const at{5 * 256 + 128 + 0x180, 5 * 256 + 128 + 0x180, 0};
	AnimClass * const wrongType = new AnimClass(&otherAnim, at, 0, 1, 0x600u, 0, false);
	AnimClass * const wrongPlace = new AnimClass(&cellAnim, at, 0, 1, 0x600u, 0, false);
	AnimClass * const match = new AnimClass(&cellAnim, at, 0, 1, 0x600u, 0, false);
	AnimClass * const second = new AnimClass(&cellAnim, at, 0, 1, 0x600u, 0, false);
	wrongType->Location = at;
	wrongPlace->Location = CoordStruct{at.X, at.Y, 8};
	match->Location = at;
	second->Location = at;
	auto const alive = [](AnimClass * anim) { return AnimClass::Array.FindItemIndex(anim) != -1; };

	CellClass & cell = world.At(5, 5);
	cell.OverlayTypeIndex = 0x1B;
	cell.OverlayData = 4;
	cell.Flags = 0x20001;
	IsometricTileClass * const tile = new IsometricTileClass(15, CellStruct{0, 0});
	Check("overlay: placed", tile->Unlimbo(Centre(5, 5), DirType::North));
	Check("overlay: gone, flag 0x20000 cleared", cell.OverlayTypeIndex == -1 && cell.OverlayData == 0
		&& (cell.Flags & 0x20000) == 0 && (cell.Flags & 1) != 0);
	Check("overlay: the first matching animation deleted", !alive(match));
	Check("overlay: the others kept", alive(wrongType) && alive(wrongPlace) && alive(second));

	// Overlay 0x26: outside the range, no animation goes.
	world.Reset();
	std::vector<OverlayTypeClass *> more(0x27, &overlay);
	LentArray<OverlayTypeClass *> lentMore(OverlayTypeClass::Array, more.data(), 0x27);
	cell.OverlayTypeIndex = 0x26;
	cell.Flags = 0x20000;
	IsometricTileClass * const beyond = new IsometricTileClass(15, CellStruct{0, 0});
	Check("overlay 0x26: placed", beyond->Unlimbo(Centre(5, 5), DirType::North));
	Check("overlay 0x26: gone, the flag kept, the animations kept", cell.OverlayTypeIndex == -1
		&& (cell.Flags & 0x20000) != 0 && alive(second));

	delete wrongType;
	delete wrongPlace;
	delete second;
}

void TestDestructorInGame(World & world)
{
	world.Reset();
	// In a running game a tile out of limbo is marked up by its
	// destructor: its cells lose the tile (Limbo's steps). It leaves the
	// invalid-type list ObjectClass's constructor put it on.
	CellClass & cell = world.At(5, 5);
	cell.IsoTileTypeIndex = 16;
	cell.SubTileIndex = 0;
	cell.Level = 2;
	IsometricTileClass * const tile = new IsometricTileClass(16, CellStruct{0, 0});
	tile->InLimbo = false;
	tile->IsOnMap = true;
	tile->SetLocation(Centre(5, 5));
	int const listeners = PointerExpiredNotification::NotifyInvalidType.Array.Count;
	Check("the tile is a listener", PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(tile) != -1);
	int const before = IsometricTileClass::Array.Count;
	Game::IsActive = true;
	delete tile;
	Game::IsActive = false;
	Check("destructor in a game: (5, 5) loses the tile, level 0", cell.IsoTileTypeIndex == 0xFFFF && cell.Level == 0);
	CheckIs("destructor: unlisted", IsometricTileClass::Array.Count, before - 1);
	CheckIs("destructor: off the invalid-type list", PointerExpiredNotification::NotifyInvalidType.Array.Count, listeners - 1);
}

void TestCasterShadows()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite shadow(4, 2, 15);
	spy.Watch(shadow);
	LightConvertClass * lights[1] = {palette.Get()};
	LentArray<LightConvertClass *> lentLights(LightConvertClass::Array, lights, 1);
	SHPStruct * const savedShape = IsometricTileTypeClass::ShadowShape;
	IsometricTileTypeClass::ShadowShape = shadow.Get();
	int const savedSet = IsometricTileTypeClass::ShadowCasterSets[0];
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{0, 0, ShapeSpy::Spy::Width, ShapeSpy::Spy::Height};
	RectangleStruct const clip{10, 20, 600, 500};

	// A shadow caster set from tile 0: tile 20 is its entry 20 (frame 1,
	// cell 0, at (30, 30)): frame 0 at (100 + 30 + 30 - 10, 185 + 30 + 15
	// - 20) on the clip.
	IsometricTileTypeClass caster;
	caster.ShadowCaster = true;
	IsometricTileTypeClass::ShadowCasterSets[0] = 0;
	caster.ArrayIndex = 20;
	spy.Clear();
	caster.DrawCliffShadow(0, DSurface::Temp, 100, 185, clip, 43);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws(Point2D{clip.X, clip.Y});
	Check("entry 20: one shadow, frame 0 at (150, 210)", draws.size() == 1 && draws[0].Frame == 0
		&& draws[0].Where.X == 150 && draws[0].Where.Y == 210);
	// Its cell 1: nothing.
	spy.Clear();
	caster.DrawCliffShadow(1, DSurface::Temp, 100, 185, clip, 43);
	Check("entry 20, cell 1: nothing", spy.Count() == 0);
	// Entry 30 (frame 10, cell 1, at (0, -15)): frame 9 at (100 + 30 - 10,
	// 185 - 15 + 15 - 20).
	caster.ArrayIndex = 30;
	spy.Clear();
	caster.DrawCliffShadow(1, DSurface::Temp, 100, 185, clip, 43);
	draws = spy.Draws(Point2D{clip.X, clip.Y});
	Check("entry 30: frame 9 at (120, 165)", draws.size() == 1 && draws[0].Frame == 9 && draws[0].Where.X == 120
		&& draws[0].Where.Y == 165);
	// Entry 25 (frame 5, cell 0, at (90, 30)) and entry 17 (frame 0: none).
	caster.ArrayIndex = 25;
	spy.Clear();
	caster.DrawCliffShadow(0, DSurface::Temp, 100, 185, clip, 43);
	draws = spy.Draws(Point2D{clip.X, clip.Y});
	Check("entry 25: frame 4 at (210, 210)", draws.size() == 1 && draws[0].Frame == 4 && draws[0].Where.X == 210
		&& draws[0].Where.Y == 210);
	caster.ArrayIndex = 17;
	spy.Clear();
	caster.DrawCliffShadow(0, DSurface::Temp, 100, 185, clip, 43);
	Check("entry 17: frame 0, nothing", spy.Count() == 0);
	// Entries 0 to 16 and 33 to 39 are empty.
	int drawn = 0;
	for (int entry : {0, 2, 3, 10, 16, 33, 39}) {
		caster.ArrayIndex = entry;
		spy.Clear();
		caster.DrawCliffShadow(0, DSurface::Temp, 100, 185, clip, 43);
		drawn += static_cast<int>(spy.Count());
	}
	Check("entries 0 to 16 and 33 to 39: nothing", drawn == 0);

	DSurface::ViewBounds = savedView;
	IsometricTileTypeClass::ShadowCasterSets[0] = savedSet;
	IsometricTileTypeClass::ShadowShape = savedShape;
}

} // namespace

int main()
{
	TestInitializers();
	RulesToTheEnd(); // type destructors announce themselves (wave 20a)
	World world;
	Make_Types();
	TestSmallSlots();
	TestMarkDown(world);
	TestMarkRefused(world);
	TestMarkUp(world);
	TestSlopeSets(world);
	TestOverlayAnim(world);
	TestDestructorInGame(world);
	TestCasterShadows();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24a_isotile: all passed\n");
	return 0;
}
