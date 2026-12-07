// The placement cursor of the display layer (wave 12b).
// VERIFIES 0x4A91B0 (DisplayClass::SetCursorPos)
// VERIFIES 0x4A9070 (DisplayClass::PassesShroudCheck)
//
// Expected values by hand from the disassembly. The world is the wave 10a
// 16 x 16 map (flat ground, level 0). The radar layer's cell lookup
// (RadarClass::CellAtPixel, 0x653760), TacticalClass's placement cell
// (0x6DA360), TacticalClass::CoordsToCell and
// DisplayClass::PassesProximityCheck are converted (separately verified):
// where the expected value depends on them, it is their own answer for the
// same arguments.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

void MapAll(bool mapped)
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			unsigned & flags = world.At(x, y).AltFlags;
			flags = mapped ? (flags | static_cast<unsigned>(AltCellFlag::Mapped))
				: (flags & ~static_cast<unsigned>(AltCellFlag::Mapped));
		}
	}
}

void Unmap(int x, int y)
{
	world.At(x, y).AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
}

bool Marked(int x, int y)
{
	return (world.At(x, y).AltFlags & static_cast<unsigned>(AltCellFlag::ContainsBuilding)) != 0;
}

void ClearMarks()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltFlags &= ~static_cast<unsigned>(AltCellFlag::ContainsBuilding);
		}
	}
}

void TestShroud(HouseClass & player)
{
	DisplayClass const & map = DisplayClass::Instance;
	BuildingTypeClass type;
	type.Shape = Foundation::_2x3; // 2 wide, 3 high
	CellStruct const foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	CellStruct const center{5, 5};

	MapAll(true);
	Check("shroud: all mapped: passes", map.PassesShroudCheck(&type, 0, foundation, &center));
	Unmap(6, 7);
	Check("shroud: the far corner shrouded: fails", !map.PassesShroudCheck(&type, 0, foundation, &center));
	int standIn = 0;
	type.ToTile = reinterpret_cast<IsometricTileTypeClass *>(&standIn); // only compared
	Check("shroud: a type that turns into a tile passes", map.PassesShroudCheck(&type, 0, foundation, &center));
	type.ToTile = nullptr;
	Check("shroud: another house passes", map.PassesShroudCheck(&type, 1, foundation, &center));
	Unsorted::ArmageddonMode = true;
	Check("shroud: Armageddon passes", map.PassesShroudCheck(&type, 0, foundation, &center));
	Unsorted::ArmageddonMode = false;
	Check("shroud: no foundation passes", map.PassesShroudCheck(&type, 0, nullptr, &center));
	CellStruct const zero{0, 0};
	Check("shroud: the zero cell passes", map.PassesShroudCheck(&type, 0, foundation, &zero));
	Check("shroud: no type passes", map.PassesShroudCheck(nullptr, 0, foundation, &center));
	InfantryTypeClass soldier;
	Check("shroud: not a building type passes", map.PassesShroudCheck(&soldier, 0, foundation, &center));
	if constexpr (Fixes::Enabled) {
		// No current player: the executable reads its ArrayIndex through
		// the null; FIX ShroudCheckNoPlayer passes.
		HouseClass::CurrentPlayer = nullptr;
		Check("shroud: no player passes (fixed)", map.PassesShroudCheck(&type, 0, foundation, &center));
		HouseClass::CurrentPlayer = &player;
	}

	MapAll(true);
	Unmap(7, 5);
	Check("shroud: right of the foundation: passes", map.PassesShroudCheck(&type, 0, foundation, &center));
	MapAll(true);
	Unmap(5, 8);
	Check("shroud: below the foundation: passes", map.PassesShroudCheck(&type, 0, foundation, &center));
	type.Bib = true;
	Check("shroud: the bib's row is not looked at", map.PassesShroudCheck(&type, 0, foundation, &center));
	type.Bib = false;
	MapAll(true);
	Unmap(5, 5);
	Check("shroud: the top-left cell", !map.PassesShroudCheck(&type, 0, foundation, &center));
	MapAll(false);
}

void TestCursor(HouseClass & player)
{
	DisplayClass & map = DisplayClass::Instance;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{100, 50, 300, 200};
	TacticalClass & tactical = *TacticalClass::Instance;
	RectangleStruct const savedTactical = tactical.view_bound;
	// The view's projection: eight leptons a pixel, so a view position
	// lands on a cell of the map (its pixel over 32).
	Matrix3D const savedIso = tactical.IsoTransformMatrix;
	tactical.IsoTransformMatrix = Matrix3D{};
	tactical.IsoTransformMatrix.row[0][0] = 8.0f;
	tactical.IsoTransformMatrix.row[1][1] = 8.0f;
	tactical.IsoTransformMatrix.row[2][2] = 8.0f;
	auto const radar = [](int x, int y) {
		Point2D const pixel{x, y};
		CellStruct answer{};
		RadarClass::Instance.CellAtPixel(&answer, &pixel);
		return answer;
	};
	auto const tacticalCell = [&tactical](int x, int y) {
		Point2D const relative{x, y};
		CellStruct answer{};
		tactical.CoordsToCell(&answer, &relative);
		return answer;
	};
	auto const centreIs = [&map](CellStruct const & cell) {
		return map.CurrentFoundation_CenterCell.X == cell.X && map.CurrentFoundation_CenterCell.Y == cell.Y;
	};

	// No foundation being placed: the centre becomes the cell.
	map.CurrentFoundation_Data = nullptr;
	map.CurrentFoundation_CenterCell = CellStruct{2, 3};
	CellStruct result{-1, -1};
	CellStruct cell{7, 8};
	Check("cursor: answers the result", map.SetCursorPos(&result, &cell) == &result);
	Check("cursor: no foundation: the old centre back", result.X == 2 && result.Y == 3);
	Check("cursor: no foundation: the new centre", centreIs(CellStruct{7, 8}));

	// The zero cell: where the mouse is. Inside the view: the radar layer's
	// cell under it (RadarClass::CellAtPixel, 0x653760, converted: its own
	// answer for the same pixel; checked to be neither the zero cell nor
	// the outside branch's cell, so the branch taken shows).
	CellStruct const inside = radar(250, 200);
	Check("cursor: the radar's cell under (250, 200) is a cell", !(inside.X == 0 && inside.Y == 0)
		&& !(inside.X == tacticalCell(150, 150).X && inside.Y == tacticalCell(150, 150).Y));
	mouse.SetCoords(Point2D{250, 200});
	cell = CellStruct{0, 0};
	map.SetCursorPos(&result, &cell);
	Check("cursor: mouse inside: the radar layer's cell", centreIs(inside) && result.X == 7 && result.Y == 8);
	// Off the tactical view the radar layer finds nothing: the zero cell.
	tactical.view_bound.Width = 100;
	map.SetCursorPos(&result, &cell);
	Check("cursor: the radar layer finds nothing: the zero cell", centreIs(CellStruct{0, 0}));
	tactical.view_bound = savedTactical;
	// The edges: the right and bottom ones are outside.
	mouse.SetCoords(Point2D{100, 50});
	map.SetCursorPos(&result, &cell);
	Check("cursor: the top-left corner is inside", centreIs(radar(100, 50)));
	mouse.SetCoords(Point2D{399, 249});
	map.SetCursorPos(&result, &cell);
	Check("cursor: the last pixel is inside", centreIs(radar(399, 249)));

	// Outside the view: TacticalClass::CoordsToCell of the position less
	// the view's corner.
	mouse.SetCoords(Point2D{400, 150});
	CellStruct const outside = tacticalCell(300, 100);
	Check("cursor: the two branches differ there", !(outside.X == radar(400, 150).X && outside.Y == radar(400, 150).Y));
	map.SetCursorPos(&result, &cell);
	Check("cursor: mouse outside: CoordsToCell of the relative position", centreIs(outside));

	// A foundation being placed: two cells, the corner one cell left. The
	// tactical view's placement cell (TacticalClass::GetPlacementCell,
	// 0x6DA360, converted) is the corner itself, so the centre is the cell.
	CellStruct foundation[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	BuildingTypeClass type;
	map.CurrentFoundation_Data = foundation;
	map.CurrentFoundation_TopLeftOffset = CellStruct{-1, 0};
	map.CurrentFoundation_CenterCell = CellStruct{0, 0};
	map.CurrentBuildingType = &type;
	map.CurrentBuildingOwnerArrayIndex = 1; // not the player's: both checks pass
	map.PlacementNearBase = false;
	map.PlacementUnshrouded = false;
	ClearMarks();
	cell = CellStruct{6, 6};
	map.SetCursorPos(&result, &cell);
	Check("foundation: the placement cell less the corner offset", centreIs(CellStruct{6, 6}));
	Check("foundation: the old centre back", result.X == 0 && result.Y == 0);
	Check("foundation: marked from the corner", Marked(5, 6) && Marked(6, 6) && !Marked(7, 6) && !Marked(4, 6));
	Check("foundation: both checks", map.PlacementNearBase && map.PlacementUnshrouded);

	// The same place again: the cell itself, nothing redone.
	map.PlacementNearBase = false;
	map.SetCursorPos(&result, &cell);
	Check("foundation: unchanged: the cell back", result.X == 6 && result.Y == 6);
	Check("foundation: unchanged: no checks", !map.PlacementNearBase);

	// Armageddon: no placement cell asked; the old foundation unmarked.
	Unsorted::ArmageddonMode = true;
	cell = CellStruct{5, 5};
	map.SetCursorPos(&result, &cell);
	Check("armageddon: the cell", centreIs(CellStruct{5, 5}) && result.X == 6 && result.Y == 6);
	Check("armageddon: moved marks", !Marked(5, 6) && !Marked(6, 6) && Marked(4, 5) && Marked(5, 5));
	Check("armageddon: both checks pass", map.PlacementNearBase && map.PlacementUnshrouded);
	Unsorted::ArmageddonMode = false;

	// The player's own building on shroud.
	map.CurrentBuildingOwnerArrayIndex = player.ArrayIndex;
	MapAll(false);
	cell = CellStruct{8, 6}; // corner (7, 6), the centre (8, 6)
	map.SetCursorPos(&result, &cell);
	CellStruct const corner{7, 6};
	Check("player: the checks for the corner",
		map.PlacementNearBase == map.PassesProximityCheck(&type, player.ArrayIndex, foundation, &corner)
		&& !map.PlacementUnshrouded);
	MapAll(true);
	cell = CellStruct{8, 6};
	map.CurrentFoundation_CenterCell = CellStruct{0, 0};
	map.SetCursorPos(&result, &cell);
	Check("player: mapped: unshrouded", map.PlacementUnshrouded);
	Check("player: the new foundation marked, the old one not", Marked(7, 6) && Marked(8, 6) && !Marked(4, 5)
		&& !Marked(5, 5));
	MapAll(false);

	// A move to the zero cell with no adjustment unmarks only (the mouse
	// off the tactical view: the radar layer's zero cell).
	Unsorted::ArmageddonMode = true;
	tactical.view_bound.Width = 100;
	mouse.SetCoords(Point2D{250, 200});
	ClearMarks();
	map.CurrentFoundation_CenterCell = CellStruct{9, 8};
	CellStruct const marked{8, 8};
	map.MarkFoundation(&marked, true);
	cell = CellStruct{0, 0};
	map.SetCursorPos(&result, &cell);
	Check("zero: unmarked, nothing marked", !Marked(8, 8) && !Marked(9, 8) && centreIs(CellStruct{0, 0})
		&& result.X == 9 && result.Y == 8);
	Unsorted::ArmageddonMode = false;
	tactical.view_bound = savedTactical;
	tactical.IsoTransformMatrix = savedIso;

	ClearMarks();
	map.CurrentFoundation_Data = nullptr;
	map.CurrentFoundation_TopLeftOffset = CellStruct{0, 0};
	map.CurrentFoundation_CenterCell = CellStruct{0, 0};
	map.CurrentBuildingType = nullptr;
	map.CurrentBuildingOwnerArrayIndex = 0;
	DSurface::ViewBounds = savedView;
	WWMouseClass::Instance = savedMouse;
}

} // namespace

int main()
{
	RulesToTheEnd();
	World w;
	worldPointer = &w;
	HouseClass player;
	player.ArrayIndex = 0;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;

	TestShroud(player);
	TestCursor(player);

	HouseClass::CurrentPlayer = savedPlayer;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
