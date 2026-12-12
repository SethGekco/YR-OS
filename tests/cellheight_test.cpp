// VERIFIES 0x47B3A0 (CellClass::GetFloorHeight), 0x486890 (GetCenterCoords),
// 0x47C5A0 (GetSomeObject), 0x485250 (ReplaceTag), 0x487D70
// (TryAssignJumpjet), 0x487E60 (WhatAmI). Expected heights from a Python
// model of the disassembly's slope table (LevelHeight 104: every product
// is exact, so the chop rounding cannot change a result).
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "trigger/tagclass.h"

#include <cstdio>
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

int Height(int level, int slope, int x, int y)
{
	CellClass cell;
	cell.Level = static_cast<char>(level);
	cell.SlopeIndex = static_cast<unsigned char>(slope);
	return cell.GetFloorHeight(Point2D{x, y});
}

} // namespace

int main()
{
	Unsorted::LevelHeight = 104;
	Unsorted::BridgeHeight = 416;

	// GetFloorHeight
	Check("flat level 0", Height(0, 0, 0, 0) == 0);
	Check("flat level 3", Height(3, 0, 5, 5) == 312);
	Check("quirk: a negative level truncates toward zero after the half", Height(-1, 0, 0, 0) == -103);
	Check("ramp 1 halfway along X", Height(0, 1, 128, 0) == 52);
	Check("ramp 1 at the far edge", Height(0, 1, 255, 77) == 103);
	Check("ramp 2 rises with Y", Height(0, 2, 10, 64) == 26);
	Check("ramp 3 is highest at X 0", Height(0, 3, 0, 9) == 104);
	Check("ramp 3 halfway", Height(0, 3, 128, 0) == 52);
	Check("corner 5 at the centre", Height(0, 5, 128, 128) == 0);
	Check("corner 5 at the far corner", Height(0, 5, 255, 255) == 103);
	Check("corner 5 clamps at zero", Height(0, 5, 0, 0) == 0);
	Check("corner 11 clamps at one level", Height(0, 11, 0, 0) == 104);
	Check("corner 11 at the far corner", Height(0, 11, 255, 255) == 0);
	Check("diagonal 13 reaches two levels", Height(0, 13, 255, 255) == 207);
	Check("diagonal 13 over level 1", Height(1, 13, 255, 255) == 311);
	Check("17 is flat at half a level", Height(0, 17, 3, 4) == 52);
	Check("18 is flat at half a level", Height(2, 18, 200, 9) == 260);
	Check("only the low byte of a coordinate counts", Height(0, 1, 384, 0) == 52);
	Check("a negative level under a ramp", Height(-2, 6, 0, 255) == -103);
	Check("deliberate change: a slope past the table answers the level", Height(0, 21, 100, 100) == 0);

	// GetCenterCoords: GetCoords (the centre of the cell, 128 leptons in for
	// the cell (0, 0)), raised on a bridge head.
	{
		CellClass cell;
		CoordStruct coords;
		cell.GetCenterCoords(&coords);
		Check("centre of a plain cell", coords.Z == 0);
		cell.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
		cell.GetCenterCoords(&coords);
		Check("a bridge head is raised by the bridge height", coords.Z == 416 && coords.X == 128);
		Check("WhatAmI", cell.WhatAmI() == AbstractType::Cell);
	}

	// GetSomeObject
	{
		Game::IsActive = true;
		CellClass cell;
		FakeTechno plane(AbstractType::Aircraft);
		FakeTechno tank(AbstractType::Unit);
		FakeTerrain tree;
		tank.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno); // the techno constructor's flag
		tank.Location = CoordStruct{0x1010, 0x1010, 0};
		cell.FirstObject = &tank;
		tank.NextObject = &tree;
		Check("the nearest techno when no aircraft stands here", cell.GetSomeObject(CoordStruct{5, 5, 0}, false) == &tank);
		tree.NextObject = &plane;
		Check("an aircraft wins", cell.GetSomeObject(CoordStruct{5, 5, 0}, false) == &plane);
		cell.FirstObject = &tree;
		tree.NextObject = nullptr;
		Check("terrain when nothing else", cell.GetSomeObject(CoordStruct{5, 5, 0}, false) == &tree);
		Game::IsActive = false;
		Check("outside a game only the techno search runs", cell.GetSomeObject(CoordStruct{5, 5, 0}, false) == nullptr);
		Game::IsActive = true;
		cell.FirstObject = nullptr;
		Check("an empty cell", cell.GetSomeObject(CoordStruct{5, 5, 0}, false) == nullptr);
	}

	// ReplaceTag
	{
		CellClass cell;
		cell.MapCoords = CellStruct{7, 8};
		TagClass old;
		old.InstanceCount = 3;
		TagClass fresh;
		cell.AttachedTag = &old;
		int const before = CellClass::TaggedCells.Count;
		cell.ReplaceTag(&fresh);
		Check("the old tag loses an instance", old.InstanceCount == 2);
		Check("the new one gains one", fresh.InstanceCount == 1 && cell.AttachedTag == &fresh);
		Check("the cell joins the tagged list", CellClass::TaggedCells.Count == before + 1
			&& CellClass::TaggedCells.Items[before] == CellStruct{7, 8});
		cell.ReplaceTag(nullptr);
		Check("null detaches without a list entry", fresh.InstanceCount == 0 && cell.AttachedTag == nullptr
			&& CellClass::TaggedCells.Count == before + 1);
		// The entry is taken back before the tags go: a dying tag has the
		// map look at every tagged cell, and no map exists here.
		CellClass::TaggedCells.Count = before;
	}

	// TryAssignJumpjet (the jumpjet's old cell is looked up on the map when
	// it changes cells, so a map exists; the cells themselves are missing).
	{
		std::vector<CellClass *> cells(0x40000, nullptr);
		MapClass::Instance.Cells.Items = cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(cells.size());
		CellClass cell;
		cell.MapCoords = CellStruct{20, 30};
		FakeFoot jet;
		jet.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Foot);
		jet.CurrentJumpjetMapCoords = CellStruct{0, 0};
		Check("a free slot is taken", cell.TryAssignJumpjet(&jet) && cell.Jumpjet == &jet);
		Check("the jumpjet learns its cell", jet.CurrentJumpjetMapCoords == CellStruct{20, 30});
		Check("the same jumpjet again", cell.TryAssignJumpjet(&jet));
		FakeFoot other;
		Check("another is refused", !cell.TryAssignJumpjet(&other) && cell.Jumpjet == &jet);
		// Freeing: the occupant is told the no-cell value.
		Check("null frees the slot", cell.TryAssignJumpjet(nullptr) && cell.Jumpjet == nullptr);
		Check("the occupant occupies no cell", jet.CurrentJumpjetMapCoords == CellStruct{0, 0});
		FakeFoot notFlaggedAsFoot;
		notFlaggedAsFoot.AbstractFlags = 0;
		notFlaggedAsFoot.CurrentJumpjetMapCoords = CellStruct{1, 1};
		Check("without the Foot flag it is recorded but not told", cell.TryAssignJumpjet(&notFlaggedAsFoot)
			&& cell.Jumpjet == &notFlaggedAsFoot && notFlaggedAsFoot.CurrentJumpjetMapCoords == CellStruct{1, 1});
		// (A foot's destructor, 0x4D3590, looks the cell it occupies up on
		// the map, which is gone by then: this one occupies none.)
		notFlaggedAsFoot.CurrentJumpjetMapCoords = CellStruct{0, 0};
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
