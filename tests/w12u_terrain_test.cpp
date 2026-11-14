// A terrain object is made, marked and taken off the map (wave 12b, upper
// range).
// VERIFIES 0x71BB90
// VERIFIES 0x71BFB0
// VERIFIES 0x71C930
//
// Expected values by hand from the disassembly. The test object is
// Concrete<TerrainClass> (tests/fakes.h), whose Mark and Limbo record; the
// converted bodies are called by their qualified names, and the
// constructor runs TerrainClass's own (the object is a TerrainClass while
// it is built).
#include "w10a_world.h"

#include "display/displayclass.h"
#include "game/game.h"
#include "ground/groundtype.h"
#include "target/targetindex.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

using namespace W10a;

namespace {

World * theWorld = nullptr;

bool InArray(TerrainClass * object)
{
	return TerrainClass::Array.FindItemIndex(object) != -1;
}

void Forget(TerrainClass * object)
{
	int const index = TerrainClass::Array.FindItemIndex(object);
	if (index != -1) {
		TerrainClass::Array.RemoveItem(index);
	}
	TargetIndex.Remove_Index(object->Fetch_ID());
}

bool Contains(CellClass & cell, ObjectClass * object)
{
	for (ObjectClass * o = cell.FirstObject; o != nullptr; o = o->NextObject) {
		if (o == object) {
			return true;
		}
	}
	return false;
}

int Blocked(CellStruct const & center)
{
	int sum = 0;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			if (dx != 0 || dy != 0) {
				sum += theWorld->At(center.X + dx, center.Y + dy).BlockedNeighbours;
			}
		}
	}
	return sum;
}

void TestNowhere()
{
	theWorld->Reset();
	Unsorted::CurrentFrame = 300;
	TerrainTypeClass type;
	type.Strength = 150;
	int const count = TerrainClass::Array.Count;
	CellStruct const zero{0, 0};
	FakeTerrain tree(&type, zero);
	Check("nowhere: the type and its strength", tree.Type == &type && tree.Health == 150);
	Check("nowhere: the stage at 0, its timer from now", tree.Animation.Value == 0 && !tree.Animation.HasChanged
		&& tree.Animation.Timer.StartTime == 300 && tree.Animation.Timer.TimeLeft == 0 && tree.Animation.Rate == 0
		&& tree.Animation.Step == 1);
	Check("nowhere: not burning or crumbling, no rectangle", !tree.IsBurning && !tree.IsCrumbling
		&& tree.unknown_rect_D0.X == 0 && tree.unknown_rect_D0.Height == 0);
	Check("nowhere: in limbo, alive", tree.InLimbo && tree.IsAlive && tree.Limbos == 0);
	Check("nowhere: listed and indexed", TerrainClass::Array.Count == count + 1 && InArray(&tree)
		&& TargetIndex.Is_Present(tree.Fetch_ID()));
	FakeTerrain other(&type, zero);
	Check("nowhere: each its own id", other.Fetch_ID() != tree.Fetch_ID());
	Forget(&other);
	Forget(&tree);
}

void TestPlaced()
{
	theWorld->Reset();
	Unsorted::CurrentFrame = 400;
	Game::IsActive = true;
	TerrainTypeClass type;
	type.Strength = 80;
	type.AllowCellContent = true; // the cell contents take it
	static CellStruct oneCell[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	type.FoundationData = oneCell;
	CellStruct const where{5, 6};
	FakeTerrain tree(&type, where);
	CellClass & cell = theWorld->At(5, 6);
	Check("placed: out of limbo at the cell's centre", !tree.InLimbo && tree.IsOnMap && tree.Location.X == 5 * 256 + 128
		&& tree.Location.Y == 6 * 256 + 128);
	Check("placed: in the cell's contents (TerrainClass::Mark)", Contains(cell, &tree));
	Check("placed: the eight neighbours blocked", Blocked(where) == 8 && cell.BlockedNeighbours == 0);
	Check("placed: the timer from now, listed", tree.Animation.Timer.StartTime == 400 && InArray(&tree));

	// Mark: off the cell's contents, then on again.
	tree.unknown_rect_D0.Width = 0;
	tree.unknown_rect_D0.Height = 0;
	Check("mark up: done", tree.TerrainClass::Mark(MarkType::Up) && !tree.IsOnMap);
	Check("mark up: out of the contents", !Contains(cell, &tree));
	Check("mark up again: nothing to do", !tree.TerrainClass::Mark(MarkType::Up));
	Check("mark down: done, in the contents", tree.TerrainClass::Mark(MarkType::Down) && tree.IsOnMap
		&& Contains(cell, &tree));
	CoordStruct buffer;
	Point2D point{};
	TacticalClass::Instance->CoordsToClient(tree.GetRenderCoords(&buffer), &point);
	Check("mark down: where it is drawn noted", tree.unknown_rect_D0.Width == point.X + TacticalClass::Instance->TacticalPos.X
		&& tree.unknown_rect_D0.Height == point.Y + TacticalClass::Instance->TacticalPos.Y);
	Check("mark change: a redraw pending, nothing to do", !tree.TerrainClass::Mark(MarkType::Change));
	tree.NeedsRedraw = false;
	Check("mark change: done, the contents alone", tree.TerrainClass::Mark(MarkType::Change) && Contains(cell, &tree));

	// Limbo: the neighbours freed, the object bit cleared.
	theWorld->At(5, 6).OccupationFlags = 0x41;
	Check("limbo: ObjectClass's answer", tree.TerrainClass::Limbo() && tree.InLimbo);
	Check("limbo: the neighbours freed", Blocked(where) == 0);
	Check("limbo: the object bit cleared", theWorld->At(5, 6).OccupationFlags == 0x01);
	Check("limbo again: false, the neighbours left alone", !tree.TerrainClass::Limbo() && Blocked(where) == 0);

	// ObjectClass's Limbo went through the recorder's Mark: the contents
	// are the test's to clear.
	MapClass::Instance.RemoveContentAt(&where, &tree);
	DisplayClass::Instance.Remove(&tree);
	Game::IsActive = false;
	Forget(&tree);
}

void TestFailed()
{
	theWorld->Reset();
	TerrainTypeClass type;
	CellStruct const where{7, 7};
	// Outside a game Unlimbo refuses: the object is uninitialized at once.
	FakeTerrain tree(&type, where);
	Check("not placed: still in limbo, no longer alive", tree.InLimbo && !tree.IsAlive);
	Check("not placed: no neighbours blocked", Blocked(where) == 0);
	Check("not placed: still listed and indexed", InArray(&tree) && TargetIndex.Is_Present(tree.Fetch_ID()));
	Forget(&tree);
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	// TerrainClass::IsCellOccupied (slot 107, 0x71C4D0) is real since wave
	// 13b: ObjectClass::Unlimbo asks whether each foundation cell can hold
	// the tree as speed type 1 (Track), so clear ground takes it here.
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	TestNowhere();
	TestPlaced();
	TestFailed();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
